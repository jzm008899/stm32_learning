#ifndef LED_H
#define LED_H

#include <stdint.h>


typedef enum {
    ledRed = 0,
    ledYellow,
    ledGreen,
} ledColor;

typedef enum {
    ledOff = 0,
    ledBlinking,
    ledOn
} ledFlashState;

typedef struct {
    ledColor color;
    ledFlashState isBlinking;
    uint8_t isFlashing;
    uint16_t speedMs;
} ledState;

void led_init();
void led_blink();
void led_timChangeLedLevel();
void led_setColor(ledColor color);
void led_setSpeed(uint16_t speedMs);

#endif