/* ============================================================================
 * key.c —— 按键分发
 *
 * 职责：把"哪个引脚触发了 EXTI"翻译成"执行哪个动作"。
 *       不含业务逻辑，只查表转发。
 *
 * 谁调我：main.c 的 HAL_GPIO_EXTI_Callback()
 *
 * 按键不消抖：所有动作都是写绝对值（设为某档、设为某个闪烁周期），
 *             抖动导致重复执行十次，结果和一次相同。
 * ==========================================================================*/

#include "key.h"
#include "main.h"
#include "motor_mode.h"

/* ---- 三个模式键的转接：把"选档位"包装成无参动作 ---------------------- */
static void Key_SelectIdle(void) { MotorMode_TrySelect(MOTOR_IDLE); }
static void Key_SelectSlow(void) { MotorMode_TrySelect(MOTOR_SLOW); }
static void Key_SelectFast(void) { MotorMode_TrySelect(MOTOR_FAST); }

/* ---- 按键表：加按键只需加一行 ----------------------------------------- */
const KeyEntry k_keys[] =
{
    { Key1_Pin,  Key_SelectIdle        },  /* PA2 停止 */
    { Key2_Pin,  Key_SelectSlow        },  /* PA4 慢速 */
    { Key3_Pin,  Key_SelectFast        },  /* PA6 快速 */
    { KEY_A_Pin, MotorMode_BlinkFaster },  /* PB1 闪快 */
    { KEY_B_Pin, MotorMode_BlinkSlower },  /* PB5 闪慢 */
};

#define KEY_COUNT  (sizeof(k_keys) / sizeof(k_keys[0]))

/* ---- 对外接口 ---------------------------------------------------------- */

void Key_Dispatch(uint16_t gpioPin)
{
    for (uint32_t i = 0u; i < KEY_COUNT; i++)
    {
        if (k_keys[i].pin != gpioPin)
        {
            continue;
        }

        k_keys[i].action();
        return;
    }

    /* 没匹配到：不是本表里的按键，静默返回 */
}
