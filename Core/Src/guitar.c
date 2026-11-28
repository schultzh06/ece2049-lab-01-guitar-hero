/**
 * @file simon.c
 * @author Hayden Schultz, Frank Santen
 * @brief Game logic and TFT display for Simon Says.
 * @date 2026-11-12
 * 
 * Runs simon as a non blocking state machine. simon_update() is called every pass of the main loop.
 * reads one button press, and dispatches to the handler for the current state. Timing uses HAL_GetTick()
 * so the loop does not block.
 * 
 * States
 *   START: Menu, idle LED animation, SELECT starts a 3-2-1 countdown
 *   SHOW_SEQUENCE: Plays sequence on LEDs, buzzer, and on screen display
 *   WAIT_INPUT: Records and checks each button press
 *   GAME_OVER: Shows high scores, waits for SELECT (or 10s)
 *   CORRECT: Flashes all lights to show the player was corect
 */
 
#include "guitar.h"
#include "Adafruit_ST77xx_Macros.h"
#include "main.h"
#include "buzzer.h"
#include "guitar_io.h"
#include "stm32h5xx_hal.h"
#include "stm32h5xx_hal_def.h"
#include "stm32h5xx_hal_rng.h"
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "Adafruit_ST7735_API.h"
#include "Adafruit_ST7735_Macros.h"
#include <string.h>

/** Game timing and sequence limit */
#define MAX_SEQUENCE 100
#define FLASH_ON_MS 500
#define FLASH_OFF_MS 200
#define PRESS_FLASH_MS 300

/** History: HIST_MAX circles centered at the bottom of the screen */
#define HIST_R 7
#define HIST_SP 18
#define HIST_Y 119
#define HIST_MAX 5

/** Status bar along top of screen */
#define BAR_H (Display_height() / 5)
#define BAR_PAD 4

extern Buzzer buzzer1;
extern RNG_HandleTypeDef hrng;

/** Game states, see file header */
typedef enum {
    STATE_START,
    STATE_SHOW_SEQUENCE,
    STATE_WAIT_INPUT,
    STATE_GAME_OVER,
    STATE_CORRECT
} SimonState;

void guitar_init(void) {

}

void guitar_update(void) {

}