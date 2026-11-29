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
#include "stm32h5xx_hal_tim.h"
#include <string.h>

#define LEAD_MS 2000 // Time a note is visible before it's due
#define HIT_Y (Display_height() - 16) // Hit line

#define FALLING_NOTE_PAD 5
#define STATS_PAD 5

#define MAX_SONG_NOTES 128
#define NOT_DRAWN INT16_MIN

#define GAP_MS 30 // Silence at the end of each note so repeats are audible

#define EARLY_MS 150
#define LATE_MS 150
#define HIT_POINTS 100
#define HOLD_POINTS 100 // Bonus for holding entire note
#define MISS_PENALTY 50
#define WRONG_PENALTY 25

static volatile int32_t score = 0;
static volatile uint16_t hits = 0;
static volatile uint16_t misses = 0;

static uint16_t judge_idx = 0; // Next unjudged note
static uint32_t judge_start_ms = 0; // start time of notes[judge_idx]

static int16_t held_idx = -1; // Note currently being held, -1 if none
static uint32_t held_ms = 0;
static uint32_t judge_hold_start = 0;

static volatile uint8_t last_result = 0; // Feedback: 1 hit, 2 miss, 3 wrong
static volatile bool stats_changed = true;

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

/** ----- Buzzer ----- */

static void buzz_mute(bool mute) {
    if (mute) buzzerDisable(&buzzer1);
    else buzzerEnable(&buzzer1);
}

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

static void draw_game_over(void) {
    uint16_t bg_color = score > 0 ? ST77XX_GREEN : ST77XX_RED;
    uint16_t text_color = score > 0 ? ST77XX_BLACK : ST77XX_WHITE;
    char* msg = score > 0 ? "GOOD JOB!" : "YOU STINK!";

    // Critical section: disable IRQ
    NVIC_DisableIRQ(TIM2_IRQn);
    int32_t s = score;
    uint16_t h = hits, m = misses;
    NVIC_EnableIRQ(TIM2_IRQn);

    Display_fillScreen(bg_color);

    char buf_score[24];
    snprintf(buf_score, sizeof buf_score, "Your Score: %5ld", (long)s);

    char buf_hm[24];
    snprintf(buf_hm, sizeof(buf_hm), "%3u Hits, %3u Misses", h, m);

    draw_centered(msg, 30, 2, text_color);
    draw_centered(buf_score, 80, 1, text_color);
    draw_centered(buf_hm, 92, 1, text_color);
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

static void draw_stats(void) {
    // Critical section: disable IRQ
    NVIC_DisableIRQ(TIM2_IRQn);
    int32_t s = score;
    uint16_t h = hits, m = misses;
    uint8_t r = last_result;
    bool chg = stats_changed;
    stats_changed = false;
    NVIC_EnableIRQ(TIM2_IRQn);

    if (chg) {
        char buf[24];
        snprintf(buf, sizeof buf, "%5ld  H%3u M%3u", (long)s, h, m);

        Display_setTextSize(1, 1);
        Display_setTextColorWithBg(ST77XX_WHITE, ST77XX_BLACK);
        Display_setCursor(STATS_PAD, HIT_Y + 1 + (Display_height() - HIT_Y - 1 - 8) / 2);
        Display_print(buf);

        static const char    *RESULT_TEXT[]  = { "READY", "  HIT", " MISS", "WRONG" };
        static const uint16_t RESULT_COLOR[] = { ST77XX_WHITE, ST77XX_GREEN, ST77XX_RED, ST77XX_YELLOW };

        if (r > 3) r = 0;

        const char *txt = RESULT_TEXT[r];
        int16_t w = (int16_t)strlen(txt) * 6;

        Display_setTextSize(1, 1);
        Display_setTextColorWithBg(RESULT_COLOR[r], ST77XX_BLACK);
        Display_setCursor(Display_width() - STATS_PAD - w, HIT_Y + 1 + (Display_height() - HIT_Y - 1 - 8) / 2);
        Display_print(txt);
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
            draw_stats();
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
        note_start_ms = LEAD_MS;
        score = 0;
        hits = 0;
        misses = 0;
        judge_idx = 0;
        judge_start_ms = LEAD_MS;
        judge_hold_start = 0;
        held_idx = -1;
        held_ms = 0;
        last_result = 0;
        stats_changed = true;
        (void)buttons_take_presses(); // Throw away stale presses
    }
    state = next;
    state_changed = true;
}

static void enter_state(GuitarState next) {
    switch(next) {
        case STATE_START: {
            buzzerDisable(&buzzer1);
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
            buzzerDisable(&buzzer1);
            draw_game_over();
            break;
        }
    }
}

/** ----- Guitar Hero Logic Helpers ----- */

static uint32_t note_dur(uint16_t i) {
    return current->notes[i].beats * current->eighth_ms;
}

static uint8_t note_bit(uint16_t i) {
    return 1U << note_style(&current->notes[i])->col;
}

static void finish_hold(void) {
    if (held_idx < 0) return;
    score += (int32_t)HOLD_POINTS * held_ms / note_dur(held_idx);
    held_idx = -1;
    stats_changed = true;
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
    uint8_t presses = buttons_take_presses();
    uint8_t held = buttons_held();

    /** ----- Playback: advance note, set pitch ----- */

    if (song_ms == LEAD_MS) { // Note 0 reaches line
        const SongNote *n = &current->notes[0];
        buzzerSetNote(&buzzer1, n->pitch, n->octave);
        buzzerEnable(&buzzer1);
    } else if (song_ms > LEAD_MS) {
        uint32_t dur = note_dur(note_idx);
        uint32_t into = song_ms - note_start_ms;

        if (into >= dur) {
            note_start_ms += dur;
            note_idx++;

            if (note_idx >= current->length) {
                finish_hold();
                set_state(STATE_GAME_OVER);
                return;
            }
            const SongNote *n = &current->notes[note_idx];
            buzzerSetNote(&buzzer1, n->pitch, n->octave);
            buzz_mute(false);
        } else if (into == dur - GAP_MS) {
            buzz_mute(true);
        }
    }

    /** ----- Hold scoring ----- */

    if (held_idx >= 0) {
        uint32_t h_start = judge_hold_start;
        uint32_t h_end = h_start + note_dur(held_idx);

        if ((held & note_bit(held_idx)) && song_ms < h_end) {
            held_ms ++;
        } else {
            finish_hold(); // Released or note ended
        }
    }

    /** ----- Judge presses against the next note's window ----- */

    if (presses && judge_idx < current-> length) {
        uint8_t want = note_bit(judge_idx);
        int32_t dt = (int32_t)(song_ms - judge_start_ms); // <0 early, >0 late
        bool in_window = dt >= -EARLY_MS && dt <= LATE_MS;

        if (in_window && (presses & want)) {
            finish_hold(); // New hits end old holds
            hits++;
            score += HIT_POINTS;
            held_idx = judge_idx;
            held_ms = 0;
            judge_hold_start = judge_start_ms;
            last_result = 1;

            judge_start_ms += note_dur(judge_idx);
            judge_idx++;
            presses &= ~want; // Anything left over is wrong
        }

        if (presses) {
            score -= WRONG_PENALTY;
            last_result = 3;
        }

        stats_changed = true;
    }

    /** ----- Miss: window closed, no hit ----- */

    if (judge_idx < current->length && (int32_t)(song_ms - judge_start_ms) > LATE_MS) {
        misses++;
        score -= MISS_PENALTY;
        last_result = 2;
        stats_changed = true;

        judge_start_ms += note_dur(judge_idx);
        judge_idx++;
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