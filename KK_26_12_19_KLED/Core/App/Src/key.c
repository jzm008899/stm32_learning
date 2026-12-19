#include "key.h"
#include "main.h"
#include "motor_config.h"

static void keyStop(void)
{
    motorConfig_setTarget(0u, motor_getTargetDirection(), motorSourceKey);
}

static void keySlow(void)
{
    motorConfig_setTarget(MOTOR_SLOW_RP10S, motor_getTargetDirection(), motorSourceKey);
}

static void keyFast(void)
{
    motorConfig_setTarget(MOTOR_FAST_RP10S, motor_getTargetDirection(), motorSourceKey);
}

static void keyForward(void)
{
    motorConfig_setTarget(motor_getTargetSpeed(), motorForward, motorSourceKey);
}

static void keyReverse(void)
{
    motorConfig_setTarget(motor_getTargetSpeed(), motorReverse, motorSourceKey);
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

void keyFindRunMap(uint16_t gpioPin)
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
