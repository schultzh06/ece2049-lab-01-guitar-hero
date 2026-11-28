/**
 * @file guitar.c
 * @author Hayden Schultz, Frank Santen
 * @brief Game logic and TFT display for Guitar Hero.
 * @date 2026-11-28
 */
 
#include "guitar.h"
#include "Adafruit_ST77xx_Macros.h"
#include "game_timer.h"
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

/** Game states, see file header */
typedef enum {
    STATE_START,
    STATE_COUNTDOWN,
    STATE_PLAY_SONG,
    STATE_GAME_OVER
} GuitarState;

static volatile GuitarState state = STATE_START;
static volatile bool state_changed = true;

static void set_state(GuitarState next) {
    state = next;
    state_changed = true;
}

static void enter_state(GuitarState next) {
    switch(next) {
        case STATE_START: break;
        case STATE_COUNTDOWN: break;
        case STATE_PLAY_SONG: break;
        case STATE_GAME_OVER: break;
    }
}

static void draw_frame(void) {

}

void guitar_init(void) {

}

void guitar_tick(void) {
    if (state_changed) {
        state_changed = false;
        enter_state(state);
    }
    if (select_pressed() && state != STATE_START) set_state(STATE_START);
    if (timer_frame_due()) draw_frame();
}