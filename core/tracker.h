#ifndef TRACKER_H
#define TRACKER_H

#define HXCMOD_MAXCHANNELS 4
#define HXCMOD_MOD_FILE_IN_ROM
#include "hxcmod.h"

/* Zero-filled cells are rests. Pitch is MIDI + 1 so MIDI zero is playable. */
enum { ROWS = 64, COLS = NUMMAXCHANNELS, OFF = 129, TICKS_PER_ROW = 96 / 4 };
typedef unsigned char Byte;
typedef struct { Byte pitch, velocity, gate, arp; } Cell;
typedef struct { Cell cells[ROWS][COLS]; } Pattern;
typedef struct {
    Byte row, phase;
    Byte held[COLS], remaining[COLS];
    int transpose; /* semitones applied before voice ownership checks */
    modcontext mod;
} Player;

/* Velocity zero releases a note. The sink must complete synchronously. */
typedef void (*Output)(void *context, int column, int midi, int velocity);
void tick_row(Player *p, const Cell row[COLS], Output send, void *context);
void tick(Player *p, const Pattern *pattern, Output send, void *context);
void stop(Player *p, Output send, void *context);

#endif
