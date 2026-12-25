#include "uart.h"
#include "oled.h"
#include "main.h"
#include "i2c.h"
#include "oled_font.h"
#include "motor_ctrl.h"
#include <string.h>
#include <stdio.h>

#define OLED_ADDRESS_PRIMARY 0x78u
#define OLED_CONTROL_COMMAND 0x00u
#define OLED_TIMEOUT_MS 10u
#define OLED_WIDTH      128u
#define OLED_PAGE_COUNT 8u
#define OLED_CONTROL_DATA 0x40u
#define OLED_RETRY_MS 1000u
#define OLED_TEXT_ROWS 4u
#define OLED_TEXT_COLUMNS 16u

static uint8_t oledReady = 0u;
static uint8_t oledNextPage = 0u;
static uint32_t oledRetryMs = 0u;
static uint8_t oledBuffer[OLED_PAGE_COUNT][OLED_WIDTH];
static uint8_t oledPagesLeft = 0u;
static uint8_t oledRefreshPending = 0u;

static HAL_StatusTypeDef oled_writeCommands(const uint8_t *commands, uint16_t size)
{
    return HAL_I2C_Mem_Write(&hi2c1, OLED_ADDRESS_PRIMARY, OLED_CONTROL_COMMAND,I2C_MEMADD_SIZE_8BIT, (uint8_t *)commands, size, OLED_TIMEOUT_MS);
}

static HAL_StatusTypeDef oled_writeData(const uint8_t *data, uint16_t size)
{
    return HAL_I2C_Mem_Write(&hi2c1, OLED_ADDRESS_PRIMARY, OLED_CONTROL_DATA, I2C_MEMADD_SIZE_8BIT, (uint8_t *)data, size, OLED_TIMEOUT_MS);
}

static HAL_StatusTypeDef oled_writePage(uint8_t page)
{
    uint8_t commands[3];

    commands[0] = (uint8_t)(0xB0u | page);
    commands[1] = 0x00u;
    commands[2] = 0x10u;

    if (oled_writeCommands(commands, 3u) != HAL_OK)
    {
        return HAL_ERROR;
    }

    return oled_writeData(oledBuffer[page], OLED_WIDTH);
}


void oled_init(void)
{
    static const uint8_t commands[] =
    {
        0xAEu,
        0x20u, 0x02u,
        0xB0u,
        0xC8u,
        0x00u, 0x10u,
        0x40u,
        0x81u, 0xCFu,
        0xA1u,
        0xA6u,
        0xA8u, 0x3Fu,
        0xD3u, 0x00u,
        0xD5u, 0x80u,
        0xD9u, 0xF1u,
        0xDAu, 0x12u,
        0xDBu, 0x40u,
        0x8Du, 0x14u,
        0xA4u
    };
    static const uint8_t displayOnCommand[] = {0xAFu};
    uint8_t page;

    oledReady = 0u;
    oled_clear();

    if (oled_writeCommands(commands, (uint16_t)sizeof(commands)) == HAL_OK)
    {
        for (page = 0u; page < OLED_PAGE_COUNT; page++)
        {
            if (oled_writePage(page) != HAL_OK)
            {
                break;
            }
        }

        if ((page == OLED_PAGE_COUNT) &&
            (oled_writeCommands(displayOnCommand, 1u) == HAL_OK))
        {
            oledReady = 1u;
            oledNextPage = 0u;
            oledPagesLeft = 0u;
            oledRefreshPending = 0u;
        }
    }

    oledRetryMs = HAL_GetTick();

    return;
}

void oled_clear(void)
{
    memset(oledBuffer, 0, sizeof(oledBuffer));
}

void oled_showChar(uint8_t row, uint8_t column, char character)
{
    uint8_t page;
    uint8_t code;
    uint8_t x;
    const uint8_t *glyph;

    if (row >= OLED_TEXT_ROWS || column >= OLED_TEXT_COLUMNS)
    {
        return;
    }

    code = (uint8_t)character;

    if (code >= 'a' && code <= 'z')
    {
        code = (uint8_t)(code - ('a' - 'A'));
    }

    if (code < OLED_FONT_FIRST || code > OLED_FONT_LAST)
    {
        code = '?';
    }

    page = (uint8_t)(row * 2u);
    glyph = oledFont[code - OLED_FONT_FIRST];

    for (x = 0u; x < 8u; x++)
    {
        oledBuffer[page][column * 8u + x] = glyph[x];
        oledBuffer[page + 1u][column * 8u + x] = glyph[x + 8u];
    }
}

void oled_showString(uint8_t row, uint8_t column, const char *text)
{
    while (*text != '\0' && column < OLED_TEXT_COLUMNS)
    {
        oled_showChar(row, column, *text);
        column++;
        text++;
    }
    return;
}

uint8_t oled_isReady(void)
{
    return oledReady;
}

void oled_refresh(void)
{
    if (oledReady == 0u)
    {
        return;
    }

    if (oledPagesLeft != 0u)
    {
        oledRefreshPending = 1u;
        return;
    }

    oledNextPage = 0u;
    oledPagesLeft = OLED_PAGE_COUNT;
}

void oled_task(void)
{
    if(oledReady == 0u)
    {
        if(HAL_GetTick() - oledRetryMs >= OLED_RETRY_MS)
        {
            oled_init();
        }
        return;
    }
    if (oledPagesLeft == 0u)
    {
        return;
    }

    if (oled_writePage(oledNextPage) != HAL_OK)
    {
        oledReady = 0u;
        oledPagesLeft = 0u;
        oledRefreshPending = 0u;
        oledRetryMs = HAL_GetTick();
        return;
    }

    oledNextPage++;
    oledPagesLeft--;

    if ((oledPagesLeft == 0u) && (oledRefreshPending != 0u))
    {
        oledNextPage = 0u;
        oledPagesLeft = OLED_PAGE_COUNT;
        oledRefreshPending = 0u;
    }
}

static motorState displayedMotor;
static uint8_t displayedMotorValid = 0u;

static const char *motor_directionText(motorDirection direction)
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

static const char *motor_sourceText(motorControlSource source)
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

void motor_display_task(void)
{
    motorState current;
    char line[17];

    if (oled_isReady() == 0u)
    {
        displayedMotorValid = 0u;
        return;
    }

    motor_getState(&current);

    if ((displayedMotorValid != 0u) &&
        (current.direction == displayedMotor.direction) &&
        (current.speedLevel == displayedMotor.speedLevel) &&
        (current.appliedDuty == displayedMotor.appliedDuty) &&
        (current.targetSpeedLevel == displayedMotor.targetSpeedLevel) &&
        (current.targetDirection == displayedMotor.targetDirection) &&
        (current.stoppedByLight == displayedMotor.stoppedByLight) &&
        (current.controlSource == displayedMotor.controlSource))
    {
        return;
    }

    displayedMotor = current;
    displayedMotorValid = 1u;

    oled_clear();
    oled_showString(0u, 0u, "MOTOR STATUS");
    snprintf(line, sizeof(line), "ACT  S%02u %s",
             (unsigned int)current.speedLevel, motor_directionText(current.direction));
    oled_showString(1u, 0u, line);
    snprintf(line, sizeof(line), "TGT  S%02u %s",
             (unsigned int)current.targetSpeedLevel, motor_directionText(current.targetDirection));
    oled_showString(2u, 0u, line);
    snprintf(line, sizeof(line), "STOP:%c REQ:%s",
             (current.stoppedByLight == byLight) ? 'Y' : 'N',
             motor_sourceText(current.controlSource));
    oled_showString(3u, 0u, line);
    oled_refresh();
}
