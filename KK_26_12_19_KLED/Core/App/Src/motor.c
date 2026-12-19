#include "motor.h"
#include "main.h"
#include "tim.h"

#define MOTOR_CH                  TIM_CHANNEL_2
#define MOTOR_ARR                 3599u
#define MOTOR_RAMP_STEP_RP10S     1u

typedef struct
{
    motorDirection direction;
    motorSource source;
    uint16_t speedRp10s;
    uint16_t appliedDuty;
    uint16_t targetSpeedRp10s;
    motorDirection targetDirection;
} motorState;

static volatile motorState motor;

static uint16_t motor_dutyForSpeed(uint16_t speedRp10s)
{
    uint32_t duty;

    duty = ((uint32_t)speedRp10s * 6000u + ((uint32_t)MOTOR_RPM_FULL / 2u)) / (uint32_t)MOTOR_RPM_FULL;

    if (duty > MOTOR_DUTY_MAX)
    {
        duty = MOTOR_DUTY_MAX;
    }

    return (uint16_t)duty;
}

static void motor_setDuty(uint16_t duty)
{
    uint32_t ccr;

    if (duty > MOTOR_DUTY_MAX)
    {
        duty = MOTOR_DUTY_MAX;
    }

    if (duty == motor.appliedDuty)
    {
        return;
    }

    ccr = ((uint32_t)duty * (MOTOR_ARR + 1u)) / MOTOR_DUTY_MAX;

    if (ccr > MOTOR_ARR)
    {
        ccr = MOTOR_ARR;
    }

    __HAL_TIM_SET_COMPARE(&htim3, MOTOR_CH, ccr);
    motor.appliedDuty = duty;
}

static void motor_setDirection(motorDirection direction)
{
    switch (direction)
    {
        case motorForward:
            HAL_GPIO_WritePin(MOTOR_AIN1_GPIO_Port, MOTOR_AIN1_Pin, GPIO_PIN_SET);
            HAL_GPIO_WritePin(MOTOR_AIN2_GPIO_Port, MOTOR_AIN2_Pin, GPIO_PIN_RESET);
            break;
        case motorReverse:
            HAL_GPIO_WritePin(MOTOR_AIN1_GPIO_Port, MOTOR_AIN1_Pin, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(MOTOR_AIN2_GPIO_Port, MOTOR_AIN2_Pin, GPIO_PIN_SET);
            break;
        case motorStop:
            HAL_GPIO_WritePin(MOTOR_AIN1_GPIO_Port, MOTOR_AIN1_Pin, GPIO_PIN_SET);
            HAL_GPIO_WritePin(MOTOR_AIN2_GPIO_Port, MOTOR_AIN2_Pin, GPIO_PIN_SET);
            break;
    }

    motor.direction = direction;
}

static void motor_setOutput(uint16_t speedRp10s, motorDirection direction)
{
    if (speedRp10s == 0u)
    {
        motor_setDuty(0u);
        motor_setDirection(motorStop);
        motor.speedRp10s = 0u;
        return;
    }

    if (speedRp10s > MOTOR_FAST_RP10S)
    {
        return;
    }

    motor_setDirection(direction);
    motor_setDuty(motor_dutyForSpeed(speedRp10s));
    motor.speedRp10s = speedRp10s;
}

void motor_init(void)
{
    motor.direction = motorStop;
    motor.speedRp10s = 0u;
    motor.appliedDuty = 0u;
    motor.targetSpeedRp10s = 0u;
    motor.targetDirection = motorForward;

    __HAL_TIM_SET_COMPARE(&htim3, MOTOR_CH, 0u);
    HAL_TIM_PWM_Start(&htim3, MOTOR_CH);
    motor_stop();
}

void motor_setTarget(uint16_t speedRp10s, motorDirection direction)
{
    if ((direction != motorForward) && (direction != motorReverse))
    {
        return;
    }

    if ((speedRp10s != 0u) &&
        ((speedRp10s < MOTOR_SLOW_RP10S) || (speedRp10s > MOTOR_FAST_RP10S)))
    {
        return;
    }

    motor.targetSpeedRp10s = speedRp10s;
    motor.targetDirection = direction;
}

void motor_task(void)
{
    if (motor.speedRp10s == 0u)
    {
        if (motor.targetSpeedRp10s == 0u)
        {
            return;
        }

        motor.speedRp10s = MOTOR_RAMP_STEP_RP10S;
        motor_setOutput(motor.speedRp10s, motor.targetDirection);
        return;
    }

    if (motor.direction != motor.targetDirection)
    {
        motor.speedRp10s -= MOTOR_RAMP_STEP_RP10S;
        motor_setOutput(motor.speedRp10s, motor.direction);
        return;
    }

    if (motor.speedRp10s < motor.targetSpeedRp10s)
    {
        motor.speedRp10s += MOTOR_RAMP_STEP_RP10S;
    }
    else if (motor.speedRp10s > motor.targetSpeedRp10s)
    {
        motor.speedRp10s -= MOTOR_RAMP_STEP_RP10S;
    }

    motor_setOutput(motor.speedRp10s, motor.direction);
}

void motor_stop(void)
{
    motor.targetSpeedRp10s = 0u;
    motor.speedRp10s = 0u;
    motor_setDuty(0u);
    motor_setDirection(motorStop);
}

void motor_setSource(motorSource source)
{
    motor.source = source;
}

uint16_t motor_getSpeed(void)
{
    return motor.speedRp10s;
}

uint16_t motor_getTargetSpeed(void)
{
    return motor.targetSpeedRp10s;
}

motorDirection motor_getDirection(void)
{
    return motor.direction;
}

motorDirection motor_getTargetDirection(void)
{
    return motor.targetDirection;
}

motorSource motor_getSource(void)
{
    return motor.source;
}
