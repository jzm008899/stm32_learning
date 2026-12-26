#include "motor_ctrl.h"
#include "main.h"
#include "tim.h"
#include "led.h"
#include "light.h"
#include "history.h"

#define MOTOR_CH                  TIM_CHANNEL_2
#define MOTOR_ARR                 3599u
#define MOTOR_SPEED_RAMP_STEP     1u

static volatile motorState motor;


static ledColor getSpeedColor(uint16_t speedLevel)
{
    if (speedLevel == 0u)
    {
        return ledRed;
    }
    if (speedLevel < MOTOR_SPEED_FAST)
    {
        return ledYellow;
    }
    return ledGreen;
}

static uint16_t motor_dutyForSpeed(uint16_t speedLevel)
{
    uint32_t duty;

    duty = ((uint32_t)speedLevel * 6000u + ((uint32_t)MOTOR_RPM_FULL / 2u)) / (uint32_t)MOTOR_RPM_FULL;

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

static void motor_setOutput(uint16_t speedLevel, motorDirection direction)
{
    if (speedLevel == 0u)
    {
        motor_setDuty(0u);
        motor_setDirection(motorStop);
        motor.speedLevel = 0u;
        return;
    }

    if (speedLevel > MOTOR_SPEED_FAST)
    {
        return;
    }

    motor_setDirection(direction);
    motor_setDuty(motor_dutyForSpeed(speedLevel));
    motor.speedLevel = speedLevel;
}

static void motor_ramp(void)
{
    if (motor.speedLevel == 0u)
    {
        if (motor.targetSpeedLevel == 0u)
        {
            return;
        }

        motor.speedLevel = MOTOR_SPEED_RAMP_STEP;
        motor_setOutput(motor.speedLevel, motor.targetDirection);
        return;
    }

    if (motor.direction != motor.targetDirection)
    {
        motor.speedLevel -= MOTOR_SPEED_RAMP_STEP;
        motor_setOutput(motor.speedLevel, motor.direction);
        return;
    }

    if (motor.speedLevel < motor.targetSpeedLevel)
    {
        motor.speedLevel += MOTOR_SPEED_RAMP_STEP;
    }
    else if (motor.speedLevel > motor.targetSpeedLevel)
    {
        motor.speedLevel -= MOTOR_SPEED_RAMP_STEP;
    }

    motor_setOutput(motor.speedLevel, motor.direction);
}

void motor_init(void)
{
    motor.speedLevel = 0u;
    motor.appliedDuty = 0u;
    motor.direction = motorStop;
    motor.targetSpeedLevel = 0u;
    motor.targetDirection = motorForward;
    motor.stoppedByLight = (light_isObstacle() == lightDark) ? byLight : noByLight;
    motor.controlSource = motorControlSourceKey;
    led_setColor(ledRed);

    __HAL_TIM_SET_COMPARE(&htim3, MOTOR_CH, 0u);

    HAL_TIM_PWM_Start(&htim3, MOTOR_CH);
    motor_setOutput(0u, motorStop);
}

void motor_setTarget(uint16_t speedLevel, motorDirection direction, motorControlSource controlSource)
{
    if (motor.stoppedByLight == byLight)
    {
        return;
    }
    if(speedLevel != 0u && (speedLevel < MOTOR_SPEED_SLOW || speedLevel > MOTOR_SPEED_FAST))
    {
        return;
    }
    if ((direction != motorForward) && (direction != motorReverse))
    {
        return;
    }
    if ((controlSource != motorControlSourceKey) && (controlSource != motorControlSourceUart))
    {
        return;
    }
    motor.targetSpeedLevel = speedLevel;
    motor.targetDirection = direction;
    motor.controlSource = controlSource;
    led_setColor(getSpeedColor(speedLevel));
    history_append((uint8_t)speedLevel,(speedLevel == 0u) ? motorStop : direction,controlSource);
}

void motor_task(void)
{
    if (light_isObstacle() != lightBright)
    {
        if (motor.stoppedByLight == noByLight)
        {
            motor.stoppedByLight = byLight;
            motor_setOutput(0u, motorStop);
            led_setColor(ledRed);
            history_append(0u, motorStop, motorControlSourceLightStop);
        }
        return;
    }

    if (motor.stoppedByLight != noByLight)
    {
        motor.stoppedByLight = noByLight;
        led_setColor(getSpeedColor(motor.targetSpeedLevel));
        history_append((uint8_t)motor.targetSpeedLevel,
                       (motor.targetSpeedLevel == 0u) ? motorStop : motor.targetDirection,
                       motor.controlSource);
    }

    motor_ramp();
}

motorLightStop motor_isBlocked(void)
{
    return motor.stoppedByLight;
}

uint16_t motor_getSpeed(void)
{
    return motor.speedLevel;
}

uint16_t motor_getTargetSpeed(void)
{
    return motor.targetSpeedLevel;
}

motorDirection motor_getDirection(void)
{
    return motor.direction;
}

motorDirection motor_getTargetDirection(void)
{
    return motor.targetDirection;
}

motorControlSource motor_getControlSource(void)
{
    return motor.controlSource;
}

void motor_getState(motorState *state)
{
    state->direction = motor.direction;
    state->speedLevel = motor.speedLevel;
    state->appliedDuty = motor.appliedDuty;
    state->targetSpeedLevel = motor.targetSpeedLevel;
    state->targetDirection = motor.targetDirection;
    state->stoppedByLight = motor.stoppedByLight;
    state->controlSource = motor.controlSource;
}
