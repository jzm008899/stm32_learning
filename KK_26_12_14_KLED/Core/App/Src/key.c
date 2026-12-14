#include "key.h"
#include "main.h"
#include "servo_config.h"

static void keyStop(void)
{
    keyChangeMode(servoStopMid);
}

static void keySlow(void)
{
    keyChangeMode(servoSwingSlow);
}

static void keyFast(void)
{
    keyChangeMode(servoSwingFast);
}

typedef struct
{
    uint16_t pin;
    void   (*handler)(void);
} Key;

static const Key keyMap[] =
{
    { Key1_Pin,  keyStop  },
    { Key2_Pin,  keySlow  },
    { Key3_Pin,  keyFast  },
    { KEY_A_Pin, servoConfig_Faster },
    { KEY_B_Pin, servoConfig_Slower },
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