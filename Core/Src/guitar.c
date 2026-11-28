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
#include "song.h"
#include "stm32h5xx_hal.h"
#include "stm32h5xx_hal_def.h"
#include "stm32h5xx_hal_rng.h"
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "Adafruit_ST7735_API.h"
#include "Adafruit_ST7735_Macros.h"
#include <string.h>

static const Song *current = &SONG_ODE;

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

/** ----- Screen Drawing ----- */

static void draw_centered(const char *str, int16_t y, uint8_t size, uint16_t color) {
    int16_t x1, y1;
    uint16_t w, h;

    Display_setTextWrap(false);
    Display_setTextSize(size, size);
    Display_getTextBounds(str, 0, y, &x1, &y1, &w, &h);

    Display_setTextColor(color);
    Display_setCursor((Display_width() - (int16_t)w) / 2 - x1, y);
    Display_print(str);
}

static void draw_start(void) {
    Display_fillScreen(ST77XX_BLACK);
    draw_centered("GUITAR HERO", 30, 2, ST77XX_YELLOW);
    draw_centered("Press the joystick", 80, 1, ST77XX_WHITE);
    draw_centered("to begin", 92, 1, ST77XX_WHITE);
}

static void draw_frame(void) {
    switch(state) {
        case STATE_START: break;
        case STATE_COUNTDOWN: break;
        case STATE_PLAY_SONG: break;
        case STATE_GAME_OVER: break;
    }
}

void guitar_init(void) {

}

static void set_state(GuitarState next) {
    state = next;
    state_changed = true;
}

static void enter_state(GuitarState next) {
    switch(next) {
        case STATE_START: draw_start();
        case STATE_COUNTDOWN: break;
        case STATE_PLAY_SONG: break;
        case STATE_GAME_OVER: break;
    }
}

void guitar_update(void) {
    if (state_changed) {
        state_changed = false;
        enter_state(state);
    }
    if (select_pressed()) {
        if (state == STATE_START) set_state(STATE_COUNTDOWN);
        else set_state(STATE_START);
    }
    if (timer_frame_due()) draw_frame();
}

void guitar_tick(void) {
    switch(state) {
        case STATE_START: break;
        case STATE_COUNTDOWN: break;
        case STATE_PLAY_SONG: break;
        case STATE_GAME_OVER: break;
    }
}