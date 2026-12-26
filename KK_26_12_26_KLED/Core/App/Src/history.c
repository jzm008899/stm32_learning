#include "history.h"
#include "main.h"

#define HISTORY_FLASH_ADDR    0x0800FC00u
#define HISTORY_RECORD_BYTES  2u
#define HISTORY_CAPACITY      (FLASH_PAGE_SIZE / HISTORY_RECORD_BYTES)

static uint16_t historyCount;

void history_init(void)
{
    const volatile uint16_t *base = (const volatile uint16_t *)HISTORY_FLASH_ADDR;
    uint16_t i;

    for (i = 0u; i < HISTORY_CAPACITY; i++)
    {
        if (base[i] == 0xFFFFu)
        {
            break;
        }
    }
    historyCount = i;
}

void history_append(uint8_t speedLevel, motorDirection direction, motorControlSource controlSource)
{
    FLASH_EraseInitTypeDef erase = { 0 };
    uint32_t pageError = 0u;
    uint8_t packed;
    uint16_t raw;
    HAL_StatusTypeDef status;

    HAL_FLASH_Unlock();

    if (historyCount >= HISTORY_CAPACITY)
    {
        erase.TypeErase = FLASH_TYPEERASE_PAGES;
        erase.PageAddress = HISTORY_FLASH_ADDR;
        erase.NbPages = 1u;

        if (HAL_FLASHEx_Erase(&erase, &pageError) != HAL_OK)
        {
            HAL_FLASH_Lock();
            return;
        }
        historyCount = 0u;
    }

    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_PGERR);

    packed = (uint8_t)((speedLevel & 0x0Fu) |
                       (((uint8_t)direction & 0x03u) << 4) |
                       (((uint8_t)controlSource & 0x03u) << 6));
    raw = (uint16_t)(0xFF00u | packed);

    status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD,
                               HISTORY_FLASH_ADDR + ((uint32_t)historyCount * HISTORY_RECORD_BYTES),
                               (uint64_t)raw);

    HAL_FLASH_Lock();

    if (status == HAL_OK)
    {
        historyCount++;
    }
}

uint8_t history_readRecent(historyRecord *records, uint8_t maxCount)
{
    const volatile uint16_t *base = (const volatile uint16_t *)HISTORY_FLASH_ADDR;
    uint16_t start;
    uint16_t index;
    uint8_t n = 0u;
    uint8_t value;

    if ((records == 0) || (maxCount == 0u) || (historyCount == 0u))
    {
        return 0u;
    }

    start = (historyCount > maxCount) ? (uint16_t)(historyCount - maxCount) : 0u;

    for (index = start; (index < historyCount) && (n < maxCount); index++)
    {
        value = (uint8_t)(base[index] & 0xFFu);

        records[n].speedLevel = (uint8_t)(value & 0x0Fu);
        records[n].direction = (motorDirection)((value >> 4) & 0x03u);
        records[n].controlSource = (motorControlSource)((value >> 6) & 0x03u);

        n++;
    }

    return n;
}
