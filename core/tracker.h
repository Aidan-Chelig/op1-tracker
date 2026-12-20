#ifndef TRACKER_H
#define TRACKER_H

/* Zero-filled cells are rests. Pitch is MIDI + 1 so MIDI zero is playable. */
enum { ROWS = 64, COLS = 4, OFF = 129, TICKS_PER_ROW = 96 / 4 };
typedef unsigned char Byte;
typedef struct { Byte pitch, velocity, gate; } Cell;
typedef struct { Cell cells[ROWS][COLS]; } Pattern;
typedef struct {
    Byte row, phase;
    Byte held[COLS], remaining[COLS];
} Player;

/* Velocity zero releases a note. The sink must complete synchronously. */
typedef void (*Output)(void *context, int column, int midi, int velocity);
void tick(Player *p, const Pattern *pattern, Output send, void *context);
void stop(Player *p, Output send, void *context);

#endif
