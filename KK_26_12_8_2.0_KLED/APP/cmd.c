/* ============================================================================
 * cmd.c —— 串口命令解析（阶段 3：VER / GET / MOVETO）
 *
 * 职责：把 uart 层交来的一行拆成"命令 + 参数"，执行后回一行应答。
 *       不直接碰寄存器，只调 servo / servo_mode 的接口。
 *
 * 谁调我：主循环 → App_MainLoop() → Cmd_Task()
 *
 * 解析全部手写：不用 sscanf（会拖进几 KB），数字解析只认十进制。
 * ==========================================================================*/

#include "cmd.h"
#include "uart.h"
#include "servo.h"
#include "servo_mode.h"

/* ---- 常量 -------------------------------------------------------------- */
#define CMD_FW_VERSION  "KK_26_12_8_2.0"
#define CMD_TOKEN_MAX   12u     /* 命令字/参数最长 6 个字符，留余量 */
#define CMD_REPLY_MAX   80u     /* 最长应答 ~56 字节，留余量 */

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

/* 运动类命令的前置检查：故障 > 挡光。被拒时已经把错误码回出去 */
static bool Cmd_CheckMotionAllowed(void)
{
    switch (ServoMode_GetStatus())
    {
        case SERVO_MODE_ERROR:
            (void)Uart_Reply("ERR SENSOR");
            return false;

        case SERVO_MODE_BLOCKED:
            (void)Uart_Reply("ERR BLOCKED");
            return false;

        default:
            return true;
    }
}

/* MOVETO <targetUs> <stepUs> <tickEvery> */
static void Cmd_HandleMoveTo(const char *rest)
{
    char     token[CMD_TOKEN_MAX];
    uint16_t targetUs;
    uint16_t stepUs;
    uint16_t tickEvery;
    uint16_t fromPos;
    uint16_t delta;
    uint16_t steps;
    uint32_t timeMs;
    uint16_t n;

    rest = Cmd_NextToken(rest, token, sizeof(token));
    if (!Cmd_ParseU16(token, &targetUs))
    {
        (void)Uart_Reply("ERR SYNTAX");
        return;
    }

    rest = Cmd_NextToken(rest, token, sizeof(token));
    if (!Cmd_ParseU16(token, &stepUs))
    {
        (void)Uart_Reply("ERR SYNTAX");
        return;
    }

    rest = Cmd_NextToken(rest, token, sizeof(token));
    if (!Cmd_ParseU16(token, &tickEvery))
    {
        (void)Uart_Reply("ERR SYNTAX");
        return;
    }

    if (!Cmd_TailOk(rest))
    {
        (void)Uart_Reply("ERR SYNTAX");     /* 多余参数 */
        return;
    }

    if (!Servo_IsValidTarget(targetUs) ||
        (stepUs == 0u) || (tickEvery == 0u) || (tickEvery > 255u))
    {
        (void)Uart_Reply("ERR RANGE");
        return;
    }

    if (!Cmd_CheckMotionAllowed())   /* 故障 / 挡光：拒绝运动 */
    {
        return;
    }

    fromPos = Servo_GetPosition();
    Servo_MoveTo(targetUs, stepUs, (uint8_t)tickEvery);

    delta  = (targetUs > fromPos) ? (uint16_t)(targetUs - fromPos)
                                  : (uint16_t)(fromPos - targetUs);
    steps  = (uint16_t)((delta + stepUs - 1u) / stepUs);
    timeMs = (uint32_t)steps * (uint32_t)tickEvery * 20u;

    n = 0u;
    n = Cmd_AppendText(s_reply, n, "OK MOVETO FROM ");
    n = Cmd_AppendU32(s_reply, n, fromPos);
    n = Cmd_AppendText(s_reply, n, " TO ");
    n = Cmd_AppendU32(s_reply, n, targetUs);
    n = Cmd_AppendText(s_reply, n, " STEPS ");
    n = Cmd_AppendU32(s_reply, n, steps);
    n = Cmd_AppendText(s_reply, n, " TIME ");
    n = Cmd_AppendU32(s_reply, n, timeMs);
    n = Cmd_AppendText(s_reply, n, "ms");
    s_reply[n] = '\0';

    (void)Uart_Reply(s_reply);
}

/* MOVE <+|-> <steps> <stepUs> <tickEvery> */
static void Cmd_HandleMove(const char *rest)
{
    char     token[CMD_TOKEN_MAX];
    bool     positive;
    uint16_t steps;
    uint16_t stepUs;
    uint16_t tickEvery;
    uint32_t deltaUs;
    uint16_t fromPos;
    uint16_t targetPos;
    uint16_t moved;
    uint16_t actualSteps;
    int16_t  moveUs;
    uint16_t n;

    /* 方向 */
    rest = Cmd_NextToken(rest, token, sizeof(token));
    if (Cmd_IsToken(token, "+"))
    {
        positive = true;
    }
    else if (Cmd_IsToken(token, "-"))
    {
        positive = false;
    }
    else
    {
        (void)Uart_Reply("ERR SYNTAX");
        return;
    }

    rest = Cmd_NextToken(rest, token, sizeof(token));
    if (!Cmd_ParseU16(token, &steps))
    {
        (void)Uart_Reply("ERR SYNTAX");
        return;
    }

    rest = Cmd_NextToken(rest, token, sizeof(token));
    if (!Cmd_ParseU16(token, &stepUs))
    {
        (void)Uart_Reply("ERR SYNTAX");
        return;
    }

    rest = Cmd_NextToken(rest, token, sizeof(token));
    if (!Cmd_ParseU16(token, &tickEvery))
    {
        (void)Uart_Reply("ERR SYNTAX");
        return;
    }

    if (!Cmd_TailOk(rest))
    {
        (void)Uart_Reply("ERR SYNTAX");     /* 多余参数 */
        return;
    }

    if ((steps == 0u) || (stepUs == 0u) || (tickEvery == 0u) || (tickEvery > 255u))
    {
        (void)Uart_Reply("ERR RANGE");
        return;
    }

    if (!Cmd_CheckMotionAllowed())   /* 故障 / 挡光：拒绝运动 */
    {
        return;
    }

    /* 总位移：steps × stepUs，超过满行程就夹到满行程（不会溢出）*/
    deltaUs = (uint32_t)steps * (uint32_t)stepUs;
    if (deltaUs > (uint32_t)Servo_GetTravelUs())
    {
        deltaUs = (uint32_t)Servo_GetTravelUs();
    }

    moveUs = (int16_t)deltaUs;

    fromPos = Servo_GetPosition();
    Servo_MoveBy(positive ? moveUs : (int16_t)(-moveUs), stepUs, (uint8_t)tickEvery);
    targetPos = Servo_GetTarget();

    moved       = (targetPos > fromPos) ? (uint16_t)(targetPos - fromPos)
                                        : (uint16_t)(fromPos - targetPos);
    actualSteps = (uint16_t)((moved + stepUs - 1u) / stepUs);

    n = 0u;
    n = Cmd_AppendText(s_reply, n, "OK MOVE FROM ");
    n = Cmd_AppendU32(s_reply, n, fromPos);
    n = Cmd_AppendText(s_reply, n, " TO ");
    n = Cmd_AppendU32(s_reply, n, targetPos);
    n = Cmd_AppendText(s_reply, n, " STEPS ");
    n = Cmd_AppendU32(s_reply, n, actualSteps);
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

    (void)Uart_Reply("VER " CMD_FW_VERSION " UART3 115200");
}

static void Cmd_HandleGet(const char *rest)
{
    uint16_t    pos;
    uint16_t    target;
    const char *state;
    uint16_t    n;

    if (!Cmd_TailOk(rest))
    {
        (void)Uart_Reply("ERR SYNTAX");
        return;
    }

    pos    = Servo_GetPosition();
    target = Servo_GetTarget();

    switch (ServoMode_GetStatus())
    {
        case SERVO_MODE_ERROR:   state = "ERROR";   break;
        case SERVO_MODE_BLOCKED: state = "BLOCKED"; break;
        default: state = Servo_IsMoving() ? "MOVING" : "IDLE"; break;
    }

    n = 0u;
    n = Cmd_AppendText(s_reply, n, "POS ");
    n = Cmd_AppendU32(s_reply, n, pos);
    n = Cmd_AppendText(s_reply, n, " TARGET ");
    n = Cmd_AppendU32(s_reply, n, target);
    n = Cmd_AppendText(s_reply, n, " STATE ");
    n = Cmd_AppendText(s_reply, n, state);
    s_reply[n] = '\0';

    (void)Uart_Reply(s_reply);
}

static void Cmd_HandleStop(const char *rest)
{
    uint16_t n;

    if (!Cmd_TailOk(rest))
    {
        (void)Uart_Reply("ERR SYNTAX");
        return;
    }

    Servo_StopMotion();             /* 停在当前位置并保持，不回中位 */

    n = 0u;
    n = Cmd_AppendText(s_reply, n, "OK STOP AT ");
    n = Cmd_AppendU32(s_reply, n, Servo_GetPosition());
    s_reply[n] = '\0';

    (void)Uart_Reply(s_reply);
}

/* ---- 命令表：加命令只加一行 ------------------------------------------- */
typedef struct
{
    const char *name;
    void      (*handler)(const char *rest);
} CmdEntry;

static const CmdEntry k_commands[] =
{
    { "VER",    Cmd_HandleVer    },
    { "GET",    Cmd_HandleGet    },
    { "STOP",   Cmd_HandleStop   },
    { "MOVETO", Cmd_HandleMoveTo },
    { "MOVE",   Cmd_HandleMove   },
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
