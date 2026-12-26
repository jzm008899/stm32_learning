#ifndef __OLED_H
#define __OLED_H

#include "main.h"

void oledInit(void);
void oledClear(void);
void oledShowChar(uint8_t line, uint8_t column, char character);
void oledShowString(uint8_t line, uint8_t column, const char *text);
void oledShowNum(uint8_t line, uint8_t column, uint32_t number, uint8_t length);
void oledShowSignedNum(uint8_t line, uint8_t column, int32_t number, uint8_t length);
void oledShowHexNum(uint8_t line, uint8_t column, uint32_t number, uint8_t length);
void oledShowBinNum(uint8_t line, uint8_t column, uint32_t number, uint8_t length);
void oledTask(void);

#endif
