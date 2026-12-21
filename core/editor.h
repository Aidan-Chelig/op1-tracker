#ifndef EDITOR_H
#define EDITOR_H
#include "tracker.h"

enum Field { NOTE, VELOCITY, GATE, ARP_X, ARP_Y, FIELDS };
enum Action { GRID, DETAIL, WRITE, HELP, CUT, PASTE, CLEAR, UNDO, FOLLOW, INSERT_OFF };
enum Trigger { FREE_RUN, KEY_GATE, KEY_HOLD, TRIGGERS };

typedef struct {
    Byte row, col, field, step, detail, write, follow, help;
    Byte length; /* active rows, 1..ROWS */
} Cursor;

typedef struct {
    /* KeyHandler is the only writer. The single-core BF524 can publish a
     * complete cell with one aligned 32-bit store. Readers never wait. */
    volatile unsigned cells[ROWS][COLS];
    volatile Cursor cursor;
    volatile int play; /* -1 stopped */
    volatile enum Trigger trigger;
    unsigned clip, previous;
    Byte has_clip, has_undo, undo_row, undo_col, drum, erasing;
} Editor;

void editor_init(Editor *e, const Pattern *seed, int drum);
Cell read_cell(const Editor *e, int row, int col);
void enter_note(Editor *e, int midi);
void turn(Editor *e, int encoder, int delta, int shift);
void action(Editor *e, enum Action key);
void draw_editor(const Editor *e, unsigned short *frame, int width, unsigned bpm);
#endif
