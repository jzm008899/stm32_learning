#include "app_servo.h"
#include "tim.h"

#define SERVO_MIN_US    500U
#define SERVO_MID_US   1500U
#define SERVO_MAX_US   2500U

#define SERVO_STEP_SLOW   10U     /* 慢档每步 µs */
#define SERVO_STEP_FAST   40U     /* 快档每步 µs */

static ServoMode s_mode;
static uint16_t  s_us;           /* 当前脉宽，单位 µs */
static int8_t    s_dir;          /* +1 往 2500 走，-1 往 500 走 */

static void pulse_write(uint16_t us)
{
    if (us < SERVO_MIN_US) us = SERVO_MIN_US;   /* 夹紧，防止舵机打到限位乱甩 */
    if (us > SERVO_MAX_US) us = SERVO_MAX_US;
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, us);
}

void Servo_Init(void)
{
    s_mode = SERVO_HOLD;
    s_us   = SERVO_MID_US;
    s_dir  = 1;

    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2);
    pulse_write(s_us);
}

void Servo_SetMode(ServoMode m)
{
    s_mode = m;
}

void Servo_Tick(void)
{
    uint16_t step = (s_mode == SERVO_FAST) ? SERVO_STEP_FAST : SERVO_STEP_SLOW;

    if (s_mode == SERVO_HOLD)
    {
        /* 回中位：差多少走多少，不足一步就直接落到 1500 */
        if (s_us > SERVO_MID_US)
        {
            s_us = ((s_us - SERVO_MID_US) <= step) ? SERVO_MID_US : (uint16_t)(s_us - step);
        }
        else if (s_us < SERVO_MID_US)
        {
            s_us = ((SERVO_MID_US - s_us) <= step) ? SERVO_MID_US : (uint16_t)(s_us + step);
        }
    }
    else
    {
        if (s_dir > 0)
        {
            s_us = (uint16_t)(s_us + step);
            if (s_us >= SERVO_MAX_US) { s_us = SERVO_MAX_US; s_dir = -1; }
        }
        else
        {
            s_us = (uint16_t)(s_us - step);
            if (s_us <= SERVO_MIN_US) { s_us = SERVO_MIN_US; s_dir = 1; }
        }
    }

    pulse_write(s_us);
}
