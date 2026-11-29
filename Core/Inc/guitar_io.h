/**
 * @file guitar_io.h
 * @author Hayden Schultz
 * @brief Hardware layer for the Guitar Hero game logic.
 * @date 2026-11-04
 * 
 * Exposes functions to initialize the GPIO pins through register writes,
 * LED control, and button reading.
 * 
 */

#ifndef GUITAR_IO_H
#define GUITAR_IO_H

#include <stdint.h>
#include <stdbool.h>

#define NUM_COLORS 4

/**
 * @brief Configure all LED and button GPIO pins.
 * 
 * Enables the GPIOB/C clocks, sets LEDs as push-pull outputs
 * and buttons as inputs with pull-ups. Call once on start.
 */
void guitar_io_init(void);

/**
 * @brief Read raw button state.
 * 
 * GPIO Reads only, so safe to call from ISR.
 * 
 * @return uint8_t: bit i = button i pressed.
 */
uint8_t buttons_read(void);

uint8_t buttons_held(void);

/**
 * @brief Call once per timer tick from the ISR.
 * 
 * Debounces buttons_read().
 */
void buttons_sample(void);

/**
 * @brief Bits for buttons that went from released to pressed since the last call.
 * 
 * @return uint8_t: bit i = button i pressed.
 */
uint8_t buttons_take_presses(void);

/**
 * @brief Select on the shield joystick.
 * 
 * Use in main loop only.
 * 
 * @return true: SELECT pressed
 * @return false: SELECT not pressed
 */
bool select_pressed(void);

/**
 * @brief Turn one LED on or off.
 * 
 * @param i LED index, 0 to NUM_COLORS - 1
 * @param on State to set the LED to
 */
void led_set(uint8_t i, bool on);

/**
 * @brief Turn all LEDs off.
 */
void leds_all_off(void);

#endif