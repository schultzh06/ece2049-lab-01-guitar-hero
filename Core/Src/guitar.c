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
#include "stm32h533xx.h"
#include "stm32h5xx_hal.h"
#include "stm32h5xx_hal_def.h"
#include "stm32h5xx_hal_rng.h"
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "Adafruit_ST7735_API.h"
#include "Adafruit_ST7735_Macros.h"
#include <string.h>

#define LEAD_MS 2000 // Time a note is visible before it's due
#define HIT_Y (Display_height() - 16) // Hit line

#define FALLING_NOTE_PAD 5

#define MAX_SONG_NOTES 128
#define NOT_DRAWN INT16_MIN

static const Song *current = &SONG_ODE;
static volatile uint32_t song_ms = 0;
static volatile uint16_t note_idx = 0;
static volatile uint32_t note_start_ms = 0;
static int16_t drawn_y[MAX_SONG_NOTES];

typedef struct {
    uint8_t col;
    int16_t y, h; // top edge and height on screen
    uint16_t color;
} FallingNote;

typedef struct {
    Note pitch;
    int8_t octave;
    uint8_t col;
    uint16_t color;
} NoteStyle;

static const NoteStyle NOTE_STYLES[] = {
    { NOTE_G, 0, 0, ST77XX_MAGENTA },
    { NOTE_C, 1, 0, ST77XX_GREEN },
    { NOTE_D, 1, 1, ST77XX_RED },
    { NOTE_E, 1, 2, ST77XX_YELLOW },
    { NOTE_F, 1, 3, ST77XX_BLUE },
    { NOTE_G, 1, 3, ST77XX_CYAN },
};

#define NUM_STYLES (sizeof(NOTE_STYLES) / sizeof(NOTE_STYLES[0]))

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

static volatile uint16_t countdown_ms = 0;
static volatile uint8_t countdown_digit = 3;
static uint8_t countdown_drawn = 0; // Last countdown digit drawn

/** ----- Note Helpers ----- */

static const NoteStyle *note_style(const SongNote *n) {
    for (uint8_t i = 0; i < NUM_STYLES; i++) {
        if (NOTE_STYLES[i].pitch == n->pitch && NOTE_STYLES[i].octave == n->octave) 
            return &NOTE_STYLES[i];
    }
    return &NOTE_STYLES[0]; // Fallback
}

static FallingNote make_falling(const SongNote *n, uint32_t start, uint32_t dur, uint32_t song_ms) {
    const NoteStyle *s = note_style(n);

    int16_t bottom = HIT_Y - (int32_t)(start - song_ms) * HIT_Y / LEAD_MS;
    int16_t h = dur * HIT_Y / LEAD_MS;

    return (FallingNote){
        .col = s->col,
        .y = bottom - h,
        .h = h,
        .color = s -> color,
    };
}

/** ----- Screen Drawing ----- */

/**
 * @brief Prints a string of text at a given y value, with a given size and color.
 * 
 * @param str The string to print
 * @param y The y value to print at
 * @param size The desired text size
 * @param color The desired text color
 */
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

static void draw_countdown(void) {
    uint8_t d = countdown_digit;
    if (d == countdown_drawn) return;
    countdown_drawn = d;

    Display_fillScreen(ST77XX_BLACK);

    char buf[2] = { '0' + d, '\0'};
    draw_centered(buf, Display_height() / 2 - 15, 5, ST77XX_WHITE);
}

static void col_x_w(uint8_t col, int16_t *x, int16_t *w) {
    int16_t cw = Display_width() / NUM_COLORS;
    *x = cw * col + FALLING_NOTE_PAD;
    *w = cw - 2 * FALLING_NOTE_PAD;
}

/** Clip a block to the play field (above HIT_Y). Returns false if nothing is visible. */
static bool clip_to_field(int16_t *y, int16_t *h) {
    if (*y + *h > HIT_Y) *h = HIT_Y - *y;
    return *h > 0;
}

static void draw_note_columns(void) {
    Display_fillScreen(ST77XX_BLACK);

    for (uint8_t i = 0; i < NUM_COLORS - 1; i++) {
        int16_t x = (Display_width() / (NUM_COLORS)) * (i + 1);
        Display_drawLine(x, 0, x, Display_height(), ST77XX_WHITE);
    }

    Display_fillRect(0, HIT_Y, Display_width(), Display_height() - HIT_Y, ST77XX_BLACK);
    Display_drawLine(0, HIT_Y, Display_width(), HIT_Y, ST77XX_RED);
    
}

static void draw_falling(uint16_t i, FallingNote *fn) {
    int16_t x, w;
    col_x_w(fn->col, &x, &w);

    // Clear previous note
    int16_t y = fn->y, h = fn->h;
    int16_t old_y = drawn_y[i];
    if (old_y != NOT_DRAWN && old_y < fn->y) {
        // Erase just the strip the top edge moved off of
        int16_t ey = old_y, eh = y - old_y;
        if (clip_to_field(&ey, &eh)) Display_fillRect(x, ey, w, eh, ST77XX_BLACK);
    }

    if (clip_to_field(&y, &h)) {
        Display_fillRect(x, y, w, h, fn->color);
        Display_drawRect(x, y, w, h, ST77XX_BLACK);
    }
    
    drawn_y[i] = fn->y;
}

static void erase_note(uint16_t i) {
    if (drawn_y[i] == NOT_DRAWN) return;

    int16_t y = drawn_y[i];

    const NoteStyle *s = note_style(&current->notes[i]);
    int16_t x, w;
    col_x_w(s->col, &x, &w);

    int16_t h = current->notes[i].beats * current->eighth_ms * HIT_Y / LEAD_MS;
    if (clip_to_field(&y, &h)) Display_fillRect(x, y, w, h, ST77XX_BLACK);
    drawn_y[i] = NOT_DRAWN;
}

static void draw_notes(uint16_t idx, uint32_t song_ms, uint32_t idx_start_ms) {
    // clear anything that has finished since last frame
    for (uint16_t i = 0; i < idx; i++) erase_note(i);

    uint32_t start = idx_start_ms;

    for (uint16_t i = idx; i < current->length; i++) {
        uint32_t dur = current->notes[i].beats * current->eighth_ms;

        if (start > song_ms + LEAD_MS) break; // Not on screen yet

        FallingNote fn = make_falling(&current->notes[i], start, dur, song_ms);
        draw_falling(i, &fn);

        start += dur;
    }

}

static void draw_frame(void) {
    switch(state) {
        case STATE_START: break;
        case STATE_COUNTDOWN: draw_countdown(); break;
        case STATE_PLAY_SONG: {
            // Critical section: disable IRQ, take snapshot
            NVIC_DisableIRQ(TIM2_IRQn);
            uint16_t idx = note_idx;
            uint32_t start = note_start_ms;
            uint32_t now = song_ms;
            NVIC_EnableIRQ(TIM2_IRQn);

            draw_notes(idx, now, start);
            break;
        }
        case STATE_GAME_OVER: break;
    }
}

/** ----- State Transition Helpers ----- */

static void set_state(GuitarState next) {
    if (next == STATE_COUNTDOWN) {
        countdown_ms = 0;
        countdown_digit = 3;
    }
    else if (next == STATE_PLAY_SONG) {
        song_ms = 0;
        note_idx = 0;
        note_start_ms = 0;
    }
    state = next;
    state_changed = true;
}

static void enter_state(GuitarState next) {
    switch(next) {
        case STATE_START: {
            draw_start(); 
            break;
        }
        case STATE_COUNTDOWN: {
            countdown_drawn = 0; 
            break;
        }
        case STATE_PLAY_SONG: {
            for (uint16_t i = 0; i < MAX_SONG_NOTES; i++) drawn_y[i] = NOT_DRAWN;
            draw_note_columns(); 
            break;
        }
        case STATE_GAME_OVER: {
            break;
        }
    }
}

/** ----- State Tick Functions ----- */

static void tick_countdown(void) {
    countdown_ms++;

    if (countdown_ms >= 3000) {
        set_state(STATE_PLAY_SONG);
        return;
    }

    countdown_digit = 3 - (countdown_ms / 1000);
}

static void tick_play_song(void) {
    song_ms++;

    uint32_t dur = current->notes[note_idx].beats * current->eighth_ms;

    if (song_ms - note_start_ms >= dur) {
        note_start_ms += dur;
        note_idx++;

        if (note_idx >= current->length) {
            set_state(STATE_GAME_OVER);
            return;
        }
    }
}

/** Main Loop: CPU driven, called from while loop in main.c. */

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

/** Tick Loop: ISR driven, called once every ms. */

void guitar_tick(void) {
    switch(state) {
        case STATE_START: break;
        case STATE_COUNTDOWN: tick_countdown(); break;
        case STATE_PLAY_SONG: tick_play_song(); break;
        case STATE_GAME_OVER: break;
    }
}

void guitar_init(void) {

}