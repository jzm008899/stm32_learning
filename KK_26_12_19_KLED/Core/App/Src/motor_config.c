#include "motor_config.h"
#include "led.h"
#include "light.h"
#include "history.h"

typedef struct
{
    uint16_t lastSpeedRp10s;
    motorDirection lastDirection;
    motorSource lastSource;
    uint8_t stoppedByLight;
    uint8_t lastLight;
} motorConfigState;

static volatile motorConfigState motorConfig;

static ledColor getSpeedColor(uint16_t speedRp10s)
{
    if (speedRp10s == 0u)
    {
        return ledRed;
    }
    if (speedRp10s < MOTOR_FAST_RP10S)
    {
        return ledYellow;
    }
    return ledGreen;
}

void motorConfig_setTarget(uint16_t speedRp10s,
                           motorDirection direction,
                           motorSource source)
{
    if (motorConfig.stoppedByLight != 0u)
    {
        return;
    }

    if ((speedRp10s != 0u) &&
        ((speedRp10s < MOTOR_SLOW_RP10S) || (speedRp10s > MOTOR_FAST_RP10S)))
    {
        return;
    }

    motorConfig.lastSpeedRp10s = speedRp10s;
    motorConfig.lastDirection = direction;
    motorConfig.lastSource = source;

    motor_setTarget(speedRp10s, direction);
    motor_setSource(source);
    led_setColor(getSpeedColor(speedRp10s));

    history_append((uint8_t)speedRp10s,
                   (speedRp10s == 0u) ? motorStop : direction,
                   source);
}

void motorConfig_task(void)
{
    uint8_t nowLight = light_isObstacle();

    if (nowLight == motorConfig.lastLight)
    {
        return;
    }

    motorConfig.lastLight = nowLight;

    if (nowLight != 0u)
    {
        motorConfig.stoppedByLight = 1u;
        motor_stop();
        motor_setSource(motorSourceLightStop);
        led_setColor(ledRed);
        history_append(0u, motorStop, motorSourceLightStop);
    }
    else
    {
        motorConfig.stoppedByLight = 0u;
        motor_setTarget(motorConfig.lastSpeedRp10s, motorConfig.lastDirection);
        motor_setSource(motorConfig.lastSource);
        led_setColor(getSpeedColor(motorConfig.lastSpeedRp10s));
        history_append((uint8_t)motorConfig.lastSpeedRp10s,
                       (motorConfig.lastSpeedRp10s == 0u) ? motorStop : motorConfig.lastDirection,
                       motorConfig.lastSource);
    }
}

void motorConfig_init(void)
{
    motorConfig.lastLight = light_isObstacle();
    motorConfig.lastSpeedRp10s = 0u;
    motorConfig.lastDirection = motorForward;
    motorConfig.lastSource = motorSourceKey;
    motorConfig.stoppedByLight = (motorConfig.lastLight != 0u) ? 1u : 0u;

    motor_stop();
    motor_setSource((motorConfig.lastLight != 0u) ? motorSourceLightStop : motorSourceKey);
    led_setColor(ledRed);
}

uint8_t motorConfig_isBlocked(void)
{
    return motorConfig.stoppedByLight;
}
