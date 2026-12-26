#include "oled.h"
#include "i2c.h"
#include "oled_font.h"
#include "motor_ctrl.h"
#include <stdio.h>

#define OLED_ADDRESS 0x78u
#define OLED_CONTROL_COMMAND 0x00u
#define OLED_CONTROL_DATA 0x40u
#define OLED_TIMEOUT_MS 10u

static motorState displayedMotor;
static uint8_t displayedMotorValid = 0u;
    
static void oledWriteCommand(uint8_t command)
{
    (void)HAL_I2C_Mem_Write(&hi2c1, OLED_ADDRESS, OLED_CONTROL_COMMAND, I2C_MEMADD_SIZE_8BIT, &command, 1u, OLED_TIMEOUT_MS);
}

static void oledWriteData(uint8_t data)
{
    (void)HAL_I2C_Mem_Write(&hi2c1, OLED_ADDRESS, OLED_CONTROL_DATA, I2C_MEMADD_SIZE_8BIT, &data, 1u, OLED_TIMEOUT_MS);
}

static void oledSetCursor(uint8_t y, uint8_t x)
{
    oledWriteCommand((uint8_t)(0xB0u | y));
    oledWriteCommand((uint8_t)(0x10u | ((x & 0xF0u) >> 4)));
    oledWriteCommand((uint8_t)(0x00u | (x & 0x0Fu)));
}

void oledClear(void)
{
    uint8_t page;
    uint8_t column;

    for (page = 0u; page < 8u; page++)
    {
        oledSetCursor(page, 0u);
        for (column = 0u; column < 128u; column++)
        {
            oledWriteData(0x00u);
        }
    }
    displayedMotorValid = 0u;
}

void oledShowChar(uint8_t line, uint8_t column, char character)
{
    uint8_t i;
    uint8_t code;
    uint8_t x;
    uint8_t y;

    code = (uint8_t)(character - ' ');
    x = (uint8_t)((column - 1u) * 8u);
    y = (uint8_t)((line - 1u) * 2u);

    oledSetCursor(y, x);
    for (i = 0u; i < 8u; i++)
    {
        oledWriteData(oledFont[code][i]);
    }

    oledSetCursor((uint8_t)(y + 1u), x);
    for (i = 0u; i < 8u; i++)
    {
        oledWriteData(oledFont[code][i + 8u]);
    }
}

void oledShowString(uint8_t line, uint8_t column, const char *text)
{
    uint8_t i;

    for (i = 0u; text[i] != '\0'; i++)
    {
        oledShowChar(line, (uint8_t)(column + i), text[i]);
    }
}

static uint32_t oledPow(uint32_t x, uint32_t y)
{
    uint32_t result = 1u;

    while (y--)
    {
        result *= x;
    }

    return result;
}

void oledShowNum(uint8_t line, uint8_t column, uint32_t number, uint8_t length)
{
    uint8_t i;

    for (i = 0u; i < length; i++)
    {
        oledShowChar(line, (uint8_t)(column + i), (char)(number / oledPow(10u, (uint32_t)(length - i - 1u)) % 10u + '0'));
    }
}

void oledShowSignedNum(uint8_t line, uint8_t column, int32_t number, uint8_t length)
{
    uint8_t i;
    uint32_t number1;

    if (number >= 0)
    {
        oledShowChar(line, column, '+');
        number1 = (uint32_t)number;
    }
    else
    {
        oledShowChar(line, column, '-');
        number1 = (uint32_t)(-number);
    }

    for (i = 0u; i < length; i++)
    {
        oledShowChar(line, (uint8_t)(column + i + 1u), (char)(number1 / oledPow(10u, (uint32_t)(length - i - 1u)) % 10u + '0'));
    }
}

void oledShowHexNum(uint8_t line, uint8_t column, uint32_t number, uint8_t length)
{
    uint8_t i;
    uint8_t singleNumber;

    for (i = 0u; i < length; i++)
    {
        singleNumber = (uint8_t)(number / oledPow(16u, (uint32_t)(length - i - 1u)) % 16u);
        if (singleNumber < 10u)
        {
            oledShowChar(line, (uint8_t)(column + i), (char)(singleNumber + '0'));
        }
        else
        {
            oledShowChar(line, (uint8_t)(column + i), (char)(singleNumber - 10u + 'A'));
        }
    }
}

void oledShowBinNum(uint8_t line, uint8_t column, uint32_t number, uint8_t length)
{
    uint8_t i;

    for (i = 0u; i < length; i++)
    {
        oledShowChar(line, (uint8_t)(column + i), (char)(number / oledPow(2u, (uint32_t)(length - i - 1u)) % 2u + '0'));
    }
}

void oledInit(void)
{
    HAL_Delay(100u);
    oledWriteCommand(0xAEu);
    oledWriteCommand(0xD5u);
    oledWriteCommand(0x80u);
    oledWriteCommand(0xA8u);
    oledWriteCommand(0x3Fu);
    oledWriteCommand(0xD3u);
    oledWriteCommand(0x00u);
    oledWriteCommand(0x40u);
    oledWriteCommand(0xA1u);
    oledWriteCommand(0xC8u);
    oledWriteCommand(0xDAu);
    oledWriteCommand(0x12u);
    oledWriteCommand(0x81u);
    oledWriteCommand(0xCFu);
    oledWriteCommand(0xD9u);
    oledWriteCommand(0xF1u);
    oledWriteCommand(0xDBu);
    oledWriteCommand(0x30u);
    oledWriteCommand(0xA4u);
    oledWriteCommand(0xA6u);
    oledWriteCommand(0x8Du);
    oledWriteCommand(0x14u);
    oledWriteCommand(0xAFu);
    oledClear();
    displayedMotorValid = 0u;
    oledTask();
}

static const char *motorDirectionText(motorDirection direction)
{
    switch (direction)
    {
        case motorForward:
            return "FWD";
        case motorReverse:
            return "REV";
        case motorStop:
            return "STP";
        default:
            return "?";
    }
}

static const char *motorSourceText(motorControlSource source)
{
    switch (source)
    {
        case motorControlSourceKey:
            return "KEY";
        case motorControlSourceUart:
            return "UART";
        case motorControlSourceLightStop:
            return "LIGHT";
        default:
            return "?";
    }
}

void oledTask(void)
{
    motorState current;
    char line[24];

    motor_getState(&current);

    if (displayedMotorValid == 0u)
    {
        oledShowString(1u, 1u, "MOTOR STATUS");
        oledShowString(2u, 1u, "ACT  S");
        oledShowString(3u, 1u, "TGT  S");
        oledShowString(4u, 1u, "STOP:  REQ:");
    }

    if ((displayedMotorValid == 0u) ||
        (current.speedLevel != displayedMotor.speedLevel))
    {
        snprintf(line, sizeof(line), "%02u", (unsigned int)current.speedLevel);
        oledShowString(2u, 7u, line);
    }

    if ((displayedMotorValid == 0u) ||
        (current.direction != displayedMotor.direction))
    {
        snprintf(line, sizeof(line), "%-3s", motorDirectionText(current.direction));
        oledShowString(2u, 10u, line);
    }

    if ((displayedMotorValid == 0u) ||
        (current.targetSpeedLevel != displayedMotor.targetSpeedLevel))
    {
        snprintf(line, sizeof(line), "%02u", (unsigned int)current.targetSpeedLevel);
        oledShowString(3u, 7u, line);
    }

    if ((displayedMotorValid == 0u) ||
        (current.targetDirection != displayedMotor.targetDirection))
    {
        snprintf(line, sizeof(line), "%-3s", motorDirectionText(current.targetDirection));
        oledShowString(3u, 10u, line);
    }

    if ((displayedMotorValid == 0u) ||
        (current.stoppedByLight != displayedMotor.stoppedByLight))
    {
        oledShowString(4u, 6u, (current.stoppedByLight == byLight) ? "Y" : "N");
    }

    if ((displayedMotorValid == 0u) ||
        (current.controlSource != displayedMotor.controlSource))
    {
        snprintf(line, sizeof(line), "%-5s", motorSourceText(current.controlSource));
        oledShowString(4u, 12u, line);
    }

    displayedMotor = current;
    displayedMotorValid = 1u;
}
