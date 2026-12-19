#include "led.h"
#include "main.h"

#define LED_RED_PIN LED3_Pin
#define LED_YELLOW_PIN LED2_Pin
#define LED_GREEN_PIN LED1_Pin
#define LED_OUT       GPIOA
#define LED_ALL_PINS   (LED_RED_PIN | LED_YELLOW_PIN | LED_GREEN_PIN)
#define LED_SPEED_MS_INIT  500U


static volatile ledState led;

void led_init()
{
    HAL_GPIO_WritePin(LED_OUT, LED_ALL_PINS, GPIO_PIN_RESET);
    led.color = ledRed;
    led.isBlinking = ledBlinking;
    led.isFlashing = 1u;
    led_setSpeed(LED_SPEED_MS_INIT);
    led.lastToggleMs = HAL_GetTick();
}

void led_setColor(ledColor color)
{
    led.color = color;
    led_blink();
}

void led_task(void)
{
    uint32_t now = HAL_GetTick();

    if ((uint32_t)(now - led.lastToggleMs) >= led.speedMs)
    {
        led.lastToggleMs = now;
        led.isFlashing = (uint8_t)((led.isFlashing + 1u) % 2u);
        led_blink();
    }
}

void led_setSpeed(uint16_t speedMs)
{
    led.speedMs = speedMs;
}

void led_blink(void)
{
    uint8_t on = 0u;

    switch (led.isBlinking)
    {
        case ledOn:
            on = 1u;
            break;
        case ledBlinking:
            on = led.isFlashing;
            break;
        case ledOff:
            on = 0u;
            break;
    }

    HAL_GPIO_WritePin(LED_OUT, LED_ALL_PINS, GPIO_PIN_RESET);

    if (on == 0U)
    {
        return;
    }

    switch (led.color)
    {
        case ledRed:
            HAL_GPIO_WritePin(LED_OUT, LED_RED_PIN, GPIO_PIN_SET);
            break;
        case ledYellow:
            HAL_GPIO_WritePin(LED_OUT, LED_YELLOW_PIN, GPIO_PIN_SET);
            break;
        case ledGreen:
            HAL_GPIO_WritePin(LED_OUT, LED_GREEN_PIN, GPIO_PIN_SET);
            break;
    }
}
