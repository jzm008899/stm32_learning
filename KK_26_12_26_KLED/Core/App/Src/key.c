#include "key.h"
#include "main.h"
#include "motor_ctrl.h"

static void keyStop(void)
{
    motor_setTarget(0u, motor_getTargetDirection(), motorControlSourceKey);
}

static void keySlow(void)
{
    motor_setTarget(MOTOR_SPEED_SLOW, motor_getTargetDirection(), motorControlSourceKey);
}

static void keyFast(void)
{
    motor_setTarget(MOTOR_SPEED_FAST, motor_getTargetDirection(), motorControlSourceKey);
}

static void keyForward(void)
{
    motor_setTarget(motor_getTargetSpeed(), motorForward, motorControlSourceKey);
}

static void keyReverse(void)
{
    motor_setTarget(motor_getTargetSpeed(), motorReverse, motorControlSourceKey);
}

typedef struct
{
    uint16_t pin;
    void   (*handler)(void);
} Key;

static const Key keyMap[] =
{
    { Key1_Pin,  keyStop    },
    { Key2_Pin,  keySlow    },
    { Key3_Pin,  keyFast    },
    { KEY_A_Pin, keyForward },
    { KEY_B_Pin, keyReverse },
};

void keyHandlePin(uint16_t gpioPin)
{
    uint32_t i;

    for (i = 0u; i < (sizeof(keyMap) / sizeof(keyMap[0])); i++)
    {
        if (keyMap[i].pin == gpioPin)
        {
            keyMap[i].handler();
            return;
        }
    }
}
