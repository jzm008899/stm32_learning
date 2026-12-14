#include "servo.h"
#include "tim.h"

#define SERVO_MIN_US         500u
#define SERVO_MID_US         1500u
#define SERVO_MAX_US         2500u
#define SERVO_STEP_SLOW_US   10u
#define SERVO_STEP_FAST_US   40u
#define SERVO_ANGLE_MAX      180u

typedef struct {
    servoSwingState swState;
    uint16_t positionUs;
    servoDirection direction;
} servoState;

static volatile servoState servo;
static void servo_setPwmCCR()
{
    if(servo.positionUs < SERVO_MIN_US)
    {
        servo.positionUs = SERVO_MIN_US;
    }
    else if(servo.positionUs > SERVO_MAX_US)
    {
        servo.positionUs = SERVO_MAX_US;
    }
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, servo.positionUs);
}

void servo_init()
{
    servo.swState = servoStopMid;
    servo.positionUs = SERVO_MID_US;
    servo.direction = servoLeft;

    servo_setPwmCCR();
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2);
}



void servo_setState(servoSwingState state)
{
    servo.swState = state;
}

void servo_setAngle(uint8_t angle)
{
    if (angle > SERVO_ANGLE_MAX)
    {
        angle = SERVO_ANGLE_MAX;
    }

    servo.swState = servoHold;
    servo.positionUs = (uint16_t)(SERVO_MIN_US + ((uint32_t)angle * (SERVO_MAX_US - SERVO_MIN_US)) / SERVO_ANGLE_MAX);

    servo_setPwmCCR();
}

void servo_task()
{
    uint16_t step = 0u;

    if (servo.swState == servoHold)
    {
        return;
    }

    switch(servo.swState)
    {
        case servoSwingFast:
            step = SERVO_STEP_FAST_US;
            break;
        case servoSwingSlow:
            step = SERVO_STEP_SLOW_US;
            break;
        case servoStopMid:
            step = SERVO_STEP_SLOW_US;
            break;
        case servoHold:
            break;
    }

    switch (servo.swState)
    {
        case servoStopMid:
            if (servo.positionUs > SERVO_MID_US)
            {
                if ((servo.positionUs - SERVO_MID_US) <= step)
                {
                    servo.positionUs = SERVO_MID_US;
                }
                else
                {
                    servo.positionUs -= step;
                }
            }
            else if (servo.positionUs < SERVO_MID_US)
            {
                if ((SERVO_MID_US - servo.positionUs) <= step)
                {
                    servo.positionUs = SERVO_MID_US;
                }
                else
                {
                    servo.positionUs += step;
                }
            }
            break;
        case servoSwingSlow:
        case servoSwingFast:
            if (servo.direction == servoRight)
            {
                servo.positionUs += step;
            }
            else
            {
                servo.positionUs -= step;
            }
            if (servo.positionUs > SERVO_MAX_US)
            {
                servo.positionUs = SERVO_MAX_US;
                servo.direction = servoLeft;
            }
            else if (servo.positionUs < SERVO_MIN_US)
            {
                servo.positionUs = SERVO_MIN_US;
                servo.direction = servoRight;
            }
            break;
        default:
            break;
    }

    servo_setPwmCCR();
}
