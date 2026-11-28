/**
 * @file song.h
 * @author Hayden Schultz, Frank Santen
 * @brief Extensible structure for storing songs made up of buzzer notes for Guitar Hero name.
 * @date 2026-11-28
 */

#ifndef SONG_H
#define SONG_H

#include <stdint.h>
#include "buzzer.h"

typedef struct {
    Note pitch;
    int8_t octave;
    uint8_t beats;
} SongNote;

typedef struct {
    const char *title;
    const SongNote *notes;
    uint16_t length;
    uint16_t eighth_ms; // tempo: ms per eight note
} Song;

extern const Song SONG_ODE;

#endif