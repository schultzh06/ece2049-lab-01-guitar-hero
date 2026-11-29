/**
 * @file guitar_io.c
 * @author Hayden Schultz, Frank Santen
 * @brief Hardware layer for Guitar Hero game.
 * @date 2026-11-04
 * 
 * Configures GPIO pins through register writes, provides LED control 
 * and button reading for game logic
 * 
 * LED mappings
 *   LED1 (green): PC5; CN10-6
 *   LED2 (red): PB12; CN10-16
 *   LED3 (blue): PB13; CN10-30
 *   LED4 (yellow): PB8; CN10-36
 *
 * Button mappings
 *   BTN1 (green): PC11; CN7-2
 *   BTN2 (red): PC12; CN7-3
 *   BTN3 (blue): PC2; CN7-35
 *   BTN4 (yellow): PB0; CN7-34
 */

#include "guitar_io.h"
#include "Adafruit_TFTShield18_Macros.h"
#include "main.h"
#include "stm32h5xx_hal.h"
#include <stdint.h>
#include <stdio.h>
#include "Adafruit_TFTShield18_API.h"
#include "game_timer.h"

#define BTN_DEBOUNCE_MS 10

typedef struct { GPIO_TypeDef *port; uint16_t pin; } Pin;

static const Pin leds[] = {
    {GPIOC, GPIO_PIN_5}, {GPIOB, GPIO_PIN_12}, {GPIOB, GPIO_PIN_13}, {GPIOB, GPIO_PIN_8}
}, btns[] = {
    {GPIOC, GPIO_PIN_11}, {GPIOC, GPIO_PIN_12}, {GPIOC, GPIO_PIN_2}, {GPIOB, GPIO_PIN_0}
};

static uint8_t stable = 0; // debounced current state
static uint8_t candidate = 0;
static uint8_t same_count = 0;
static uint8_t same_select = 0;
static volatile uint8_t press_edges = 0; // New presses, shared with main/game logic

void guitar_io_init(void) {

    // Enable GPIO port clocks
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOBEN | RCC_AHB2ENR_GPIOCEN;
    (void)RCC->AHB2ENR;

    // ---- Init registers for LEDs ----

    // MODER: 0b01 = Output mode
    GPIOC->MODER &= ~GPIO_MODER_MODE5; // Clear both bits
    GPIOC->MODER |= GPIO_MODER_MODE5_0; // Set bit 0
    GPIOB->MODER &= ~(GPIO_MODER_MODE12 | GPIO_MODER_MODE13 | GPIO_MODER_MODE8);
    GPIOB->MODER |= (GPIO_MODER_MODE12_0 | GPIO_MODER_MODE13_0 | GPIO_MODER_MODE8_0);

    // OTYPER: 0b0 = Push-pull
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT5;
    GPIOB->OTYPER &= ~(GPIO_OTYPER_OT12 | GPIO_OTYPER_OT13 | GPIO_OTYPER_OT8);

    // OSPEEDR: 0b00 = low speed
    GPIOC->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED5;
    GPIOB->OSPEEDR &= ~(GPIO_OSPEEDR_OSPEED12 | GPIO_OSPEEDR_OSPEED13 | GPIO_OSPEEDR_OSPEED8);

    // PUPDR: 0b00 = no pull up or down
    GPIOC->PUPDR &= ~GPIO_PUPDR_PUPD5;
    GPIOB->PUPDR &= ~(GPIO_PUPDR_PUPD12 | GPIO_PUPDR_PUPD13 | GPIO_PUPDR_PUPD8);

    // ---- Init registers for Buttons ----

    // MODER: 0b00 = Input
    GPIOC->MODER &= ~(GPIO_MODER_MODE11 | GPIO_MODER_MODE12 | GPIO_MODER_MODE2);
    GPIOB->MODER &= ~GPIO_MODER_MODE0;

    // PUPDR: 0b01 = pull up
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPD11 | GPIO_PUPDR_PUPD12 | GPIO_PUPDR_PUPD2); // Clear
    GPIOC->PUPDR |= (GPIO_PUPDR_PUPD11_0 | GPIO_PUPDR_PUPD12_0 | GPIO_PUPDR_PUPD2_0); // Set bit 0
    GPIOB->PUPDR &= ~GPIO_PUPDR_PUPD0;
    GPIOB->PUPDR |= GPIO_PUPDR_PUPD0_0; 

}

void led_set(uint8_t i, bool on) {
    if (on) leds[i].port->BSRR = leds[i].pin; // Set low bit -> on
    else leds[i].port->BSRR = leds[i].pin << 16; // Set high bit -> off
}

void leds_all_off(void) {
    for (int i = 0; i < NUM_COLORS; i++) {
        led_set(i, false);
    }
}

uint8_t buttons_read(void) {
    uint8_t state = 0;
    for (uint8_t i = 0; i < NUM_COLORS; i++) {
        // Pressed pulls the pin low, so invert
        if (!(btns[i].port->IDR & btns[i].pin)) {
            state |= (1U << i);
        }
    }
    return state;
}

uint8_t buttons_held(void) {
    return stable;
}

uint8_t buttons_take_presses(void) {
    uint8_t p = press_edges;
    press_edges = 0;
    return p;
}

void buttons_sample(void) {
    uint8_t raw = buttons_read();

    if (raw == candidate) {
        if (same_count < BTN_DEBOUNCE_MS) same_count++;
    } else {
        candidate = raw;
        same_count = 0;
    }

    // Called every 1 ms from ISR, count as pressed only after BTN_DEBOUNCE_MS ms.
    if (same_count == BTN_DEBOUNCE_MS && candidate != stable) {
        press_edges |= candidate & ~stable; // set newly pressed bits only
        stable = candidate;
    }
}

bool select_pressed(void) {
    static bool     stable    = false;
    static bool     candidate = false;
    static uint32_t changed_at = 0;

    bool raw = !(TFTShield18_readButtons() & TFTSHIELD_BUTTON_IN);

    if (raw != candidate) {
        candidate  = raw;
        changed_at = timer_ms();
        return false;
    }

    if (candidate != stable && timer_ms() - changed_at >= BTN_DEBOUNCE_MS) {
        stable = candidate;
        return stable;
    }
    return false;
}