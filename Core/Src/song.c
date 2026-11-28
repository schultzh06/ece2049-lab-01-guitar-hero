#include "song.h"

// 62 notes, 6 pitches
static const SongNote ode_notes[] = {
    {NOTE_E, 1, 2}, {NOTE_E, 1, 2}, {NOTE_F, 1, 2}, {NOTE_G, 1, 2}, // E E F G
    {NOTE_G, 1, 2}, {NOTE_F, 1, 2}, {NOTE_E, 1, 2}, {NOTE_D, 1, 2}, // G F E D
    {NOTE_C, 1, 2}, {NOTE_C, 1, 2}, {NOTE_D, 1, 2}, {NOTE_E, 1, 2}, // C C D E
    {NOTE_E, 1, 3}, {NOTE_D, 1, 1}, {NOTE_D, 1, 4}, // E. D D--

    {NOTE_E, 1, 2}, {NOTE_E, 1, 2}, {NOTE_F, 1, 2}, {NOTE_G, 1, 2}, // E E F G
    {NOTE_G, 1, 2}, {NOTE_F, 1, 2}, {NOTE_E, 1, 2}, {NOTE_D, 1, 2}, // G F E D
    {NOTE_C, 1, 2}, {NOTE_C, 1, 2}, {NOTE_D, 1, 2}, {NOTE_E, 1, 2}, // C C D E
    {NOTE_D, 1, 3}, {NOTE_C, 1, 1}, {NOTE_C, 1, 4}, // D. C C--

    {NOTE_D, 1, 2}, {NOTE_D, 1, 2}, {NOTE_E, 1, 2}, {NOTE_C, 1, 2}, // D D E C
    {NOTE_D, 1, 2}, {NOTE_E, 1, 1}, {NOTE_F, 1, 1},
        {NOTE_E, 1, 2}, {NOTE_C, 1, 2}, // D E-F E C
    {NOTE_D, 1, 2}, {NOTE_E, 1, 1}, {NOTE_F, 1, 1},
        {NOTE_E, 1, 2}, {NOTE_D, 1, 2}, // D E-F E D
    {NOTE_C, 1, 2}, {NOTE_D, 1, 2}, {NOTE_G, 0, 4}, // C D G(low)--

    {NOTE_E, 1, 2}, {NOTE_E, 1, 2}, {NOTE_F, 1, 2}, {NOTE_G, 1, 2}, // E E F G
    {NOTE_G, 1, 2}, {NOTE_F, 1, 2}, {NOTE_E, 1, 2}, {NOTE_D, 1, 2}, // G F E D
    {NOTE_C, 1, 2}, {NOTE_C, 1, 2}, {NOTE_D, 1, 2}, {NOTE_E, 1, 2}, // C C D E
    {NOTE_D, 1, 3}, {NOTE_C, 1, 1}, {NOTE_C, 1, 4}, // D. C C--
};

const Song SONG_ODE = {
    .title = "Ode to Joy",
    .notes = ode_notes,
    .length = sizeof(ode_notes) / sizeof(ode_notes[0]),
    .eighth_ms = 250,
};