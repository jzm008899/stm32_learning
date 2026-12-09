/* ============================================================================
 * cmd.c —— 串口命令解析（电机版协议 v2）
 *
 * 职责：把 uart 层交来的一行拆成"命令 + 参数"，执行后回一行应答。
 *       不直接碰寄存器，只调 motor / motor_mode 的接口。
 *
 * 谁调我：主循环 → App_MainLoop() → Cmd_Task()
 *
 * 解析全部手写：不用 sscanf（会拖进几 KB），数字解析只认十进制。
 *
 * 与舵机版的差别（方案 §4）：
 *   MOVETO 删除（电机没有绝对位置）
 *   MOVE   从 <±> <转数> <stepUs> <tickEvery> 改成 <0.1圈/秒> <秒数>
 *   GET    回 RPS/TIME/LEFT，不再是 POS/TARGET
 * ==========================================================================*/

#include "cmd.h"
#include "uart.h"
#include "motor.h"
#include "motor_mode.h"

/* ---- 常量 -------------------------------------------------------------- */
#define CMD_FW_VERSION  "KK_26_12_9_3.0"
#define CMD_TOKEN_MAX   12u     /* 命令字/参数最长 6 个字符，留余量 */
#define CMD_REPLY_MAX   80u     /* 最长应答 ~45 字节，留余量 */

/* ---- 模块状态 ---------------------------------------------------------- */
static char s_line[UART_LINE_MAX + 1u];   /* 当前命令行 */
static char s_reply[CMD_REPLY_MAX];       /* 应答拼装缓冲 */

/* ---- 内部函数 ---------------------------------------------------------- */

/* 从 p 里取下一个以空格分隔的 token，返回下一个 token 的起点 */
static const char *Cmd_NextToken(const char *p, char *token, uint16_t capacity)
{
    uint16_t n = 0u;

    while (*p == ' ')
    {
        p++;
    }

    while ((*p != '\0') && (*p != ' '))
    {
        if (n + 1u < capacity)
        {
            token[n] = *p;
            n++;
        }
        p++;
    }

    token[n] = '\0';

    return p;
}

/* 判断 token 是否等于 text（手写比较，不依赖 strcmp）*/
static bool Cmd_IsToken(const char *token, const char *text)
{
    while ((*token != '\0') && (*text != '\0'))
    {
        if (*token != *text)
        {
            return false;
        }
        token++;
        text++;
    }

    return (*token == '\0') && (*text == '\0');
}

/* 参数已经取完之后，剩下的只能是空白或可选的 *XX 校验（v1 不校验，只容忍）*/
static bool Cmd_TailOk(const char *rest)
{
    while (*rest == ' ')
    {
        rest++;
    }

    return (*rest == '\0') || (*rest == '*');
}

/* 十进制解析：只接受纯数字，超 65535 视为非法 */
static bool Cmd_ParseU16(const char *token, uint16_t *out)
{
    uint32_t value = 0u;

    if (*token == '\0')
    {
        return false;
    }

    while (*token != '\0')
    {
        if ((*token < '0') || (*token > '9'))
        {
            return false;
        }

        value = value * 10u + (uint32_t)(*token - '0');

        if (value > 65535u)
        {
            return false;
        }

        token++;
    }

    *out = (uint16_t)value;

    return true;
}

/* 追加字符串，返回新的写入位置 */
static uint16_t Cmd_AppendText(char *buf, uint16_t pos, const char *text)
{
    while (*text != '\0')
    {
        buf[pos] = *text;
        pos++;
        text++;
    }

    return pos;
}

/* 追加十进制数字，返回新的写入位置 */
static uint16_t Cmd_AppendU32(char *buf, uint16_t pos, uint32_t value)
{
    char     digits[10];
    uint16_t n = 0u;

    do
    {
        digits[n] = (char)('0' + (value % 10u));
        n++;
        value = value / 10u;
    } while (value != 0u);

    while (n > 0u)
    {
        n--;
        buf[pos] = digits[n];
        pos++;
    }

    return pos;
}

/* 追加"一位小数"，返回新的写入位置。
   入参是放大 10 倍的整数：传 25 得到 "2.5"，传 5 得到 "0.5"。
   用整数拆分而不是浮点格式化——F1 没有 FPU，printf 也会拖进几 KB Flash */
static uint16_t Cmd_AppendDec1(char *buf, uint16_t pos, uint16_t value)
{
    pos = Cmd_AppendU32(buf, pos, (uint32_t)(value / 10u));

    buf[pos] = '.';
    pos++;

    buf[pos] = (char)('0' + (value % 10u));
    pos++;

    return pos;
}

/* 运动类命令的前置检查：故障 > 挡光。被拒时已经把错误码回出去 */
static bool Cmd_CheckMotionAllowed(void)
{
    switch (MotorMode_GetStatus())
    {
        case MOTOR_MODE_ERROR:
            (void)Uart_Reply("ERR SENSOR");
            return false;

        case MOTOR_MODE_BLOCKED:
            (void)Uart_Reply("ERR BLOCKED");
            return false;

        default:
            return true;
    }
}

/* MOVE <0.1圈/秒> <秒数>      秒数 0 = 常态转，直到 STOP / 挡光 / 故障 */
static void Cmd_HandleMove(const char *rest)
{
    char     token[CMD_TOKEN_MAX];
    uint16_t speedDs;
    uint16_t seconds;
    uint16_t n;

    rest = Cmd_NextToken(rest, token, sizeof(token));
    if (!Cmd_ParseU16(token, &speedDs))
    {
        (void)Uart_Reply("ERR SYNTAX");
        return;
    }

    rest = Cmd_NextToken(rest, token, sizeof(token));
    if (!Cmd_ParseU16(token, &seconds))
    {
        (void)Uart_Reply("ERR SYNTAX");
        return;
    }

    if (!Cmd_TailOk(rest))
    {
        (void)Uart_Reply("ERR SYNTAX");     /* 多余参数 */
        return;
    }

    /* 转速下限来自死区（低于它电机只嗡嗡不转），上限来自满速标定 */
    if (!Motor_IsValidSpeed(speedDs) || (seconds > MOTOR_SEC_MAX))
    {
        (void)Uart_Reply("ERR RANGE");
        return;
    }

    if (!Cmd_CheckMotionAllowed())   /* 故障 / 挡光：拒绝运动 */
    {
        return;
    }

    Motor_Run(speedDs, seconds);

    n = 0u;
    n = Cmd_AppendText(s_reply, n, "OK MOVE RPS ");
    n = Cmd_AppendDec1(s_reply, n, speedDs);
    n = Cmd_AppendText(s_reply, n, " TIME ");
    n = Cmd_AppendU32(s_reply, n, seconds);

    if (seconds == 0u)
    {
        n = Cmd_AppendText(s_reply, n, " CONTINUOUS");
    }

    s_reply[n] = '\0';

    (void)Uart_Reply(s_reply);
}

/* ---- 命令处理函数 ------------------------------------------------------ */

static void Cmd_HandleVer(const char *rest)
{
    if (!Cmd_TailOk(rest))
    {
        (void)Uart_Reply("ERR SYNTAX");
        return;
    }

    (void)Uart_Reply("VER " CMD_FW_VERSION " MOTOR TB6612 UART3 115200");
}

static void Cmd_HandleGet(const char *rest)
{
    const char *state;
    uint16_t    n;

    if (!Cmd_TailOk(rest))
    {
        (void)Uart_Reply("ERR SYNTAX");
        return;
    }

    /* STATE：故障 > 挡光 > 转/停。
       用 Motor_IsRunning() 而不是 Motor_IsCommandActive()——档位在转也算 RUNNING */
    switch (MotorMode_GetStatus())
    {
        case MOTOR_MODE_ERROR:   state = "ERROR";   break;
        case MOTOR_MODE_BLOCKED: state = "BLOCKED"; break;
        default: state = Motor_IsRunning() ? "RUNNING" : "IDLE"; break;
    }

    n = 0u;
    n = Cmd_AppendText(s_reply, n, "RPS ");
    n = Cmd_AppendDec1(s_reply, n, Motor_GetSpeedDs());     /* 25 → "2.5" */
    n = Cmd_AppendText(s_reply, n, " TIME ");
    n = Cmd_AppendU32(s_reply, n, Motor_GetTotalSec());      /* 0 = 常态转 */
    n = Cmd_AppendText(s_reply, n, " LEFT ");
    n = Cmd_AppendU32(s_reply, n, Motor_GetRemainSec());
    n = Cmd_AppendText(s_reply, n, " STATE ");
    n = Cmd_AppendText(s_reply, n, state);
    s_reply[n] = '\0';

    (void)Uart_Reply(s_reply);
}

static void Cmd_HandleStop(const char *rest)
{
    if (!Cmd_TailOk(rest))
    {
        (void)Uart_Reply("ERR SYNTAX");
        return;
    }

    Motor_Stop();                   /* 短接制动并保持，不回档位 */

    (void)Uart_Reply("OK STOP");
}

/* ---- 命令表：加命令只加一行 ------------------------------------------- */
typedef struct
{
    const char *name;
    void      (*handler)(const char *rest);
} CmdEntry;

static const CmdEntry k_commands[] =
{
    { "VER",  Cmd_HandleVer  },
    { "GET",  Cmd_HandleGet  },
    { "STOP", Cmd_HandleStop },
    { "MOVE", Cmd_HandleMove },
};

#define CMD_COUNT  (sizeof(k_commands) / sizeof(k_commands[0]))

/* 处理一整行命令：查表分发 */
static void Cmd_Handle(const char *line)
{
    char        cmd[CMD_TOKEN_MAX];
    const char *rest;

    rest = Cmd_NextToken(line, cmd, sizeof(cmd));

    if (cmd[0] == '\0')
    {
        return;                     /* 空行（只按了回车）：不回话 */
    }

    for (uint32_t i = 0u; i < CMD_COUNT; i++)
    {
        if (Cmd_IsToken(cmd, k_commands[i].name))
        {
            k_commands[i].handler(rest);
            return;
        }
    }

    (void)Uart_Reply("ERR SYNTAX");
}

/* ---- 对外接口 ---------------------------------------------------------- */

void Cmd_Task(void)
{
    switch (Uart_TryReadLine(s_line, sizeof(s_line)))
    {
        case UART_LINE_READY:
            Cmd_Handle(s_line);
            break;

        case UART_LINE_TOO_LONG:
            (void)Uart_Reply("ERR LENGTH");
            break;

        default:
            break;                  /* 没有完整行 */
    }
}
