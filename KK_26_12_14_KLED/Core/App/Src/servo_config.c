#include "servo_config.h"
#include "led.h"
#include "servo.h"
#include "light.h"

#define BLINK_FAST_MS   100u
#define BLINK_SLOW_MS   500u

static servoSwingState currentMode;
static volatile servoSwingState lastMode;
static volatile uint8_t stoppedByLight;
static uint8_t lastLight;


static ledColor getModeColor(servoSwingState mode)
{
    switch (mode)
    {
        case servoStopMid:
            return ledRed;
        case servoSwingSlow:
            return ledYellow;
        case servoSwingFast:
            return ledGreen;
        default:
            return ledRed;
    }
}

static void applyMode(servoSwingState mode)
{
    currentMode = mode;
    servo_setState(mode);
    led_setColor(getModeColor(mode));
}

void keyChangeMode(servoSwingState mode)
{
    if (stoppedByLight)
    {
        return;
    }

    lastMode = mode;
    applyMode(mode);
}   

void servoConfig_setAngle(uint8_t angle)
{
    if (stoppedByLight)
    {
        return;
    }

    servo_setAngle(angle);
}

void servoConfig_Faster(void)
{
    led_setSpeed(BLINK_FAST_MS);
}

void servoConfig_Slower(void)
{
    led_setSpeed(BLINK_SLOW_MS);
}

void servoConfig_task()
{
    uint8_t nowLight = light_isObstacle();

    if(nowLight == lastLight)
    {
        return;
    }

    lastLight = nowLight;

    if(nowLight)
    {
        stoppedByLight = 1u;
        applyMode(servoStopMid);
    }
    else
    {
        stoppedByLight = 0u;
        applyMode(lastMode);
    }
}

void servoConfig_init(void)
{
    lastLight = light_isObstacle();
    lastMode = servoStopMid;

    if (lastLight)
    {
        stoppedByLight = 1u;
    }
    else
    {
        stoppedByLight = 0u;
    }

    applyMode(servoStopMid);
}
