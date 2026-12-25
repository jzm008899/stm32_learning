#ifndef __OLED_H
#define __OLED_H

#include "main.h"

void oled_init(void);
void oled_task(void);
void oled_clear(void);
void oled_showChar(uint8_t row, uint8_t column, char character);
void oled_showString(uint8_t row, uint8_t column, const char *text);
uint8_t oled_isReady(void);
void oled_refresh(void);
void motor_display_task(void);

#endif /* __OLED_H */
