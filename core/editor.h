#ifndef EDITOR_H
#define EDITOR_H
#include "tracker.h"

enum Field { NOTE, VELOCITY, GATE, ARP_X, ARP_Y, FIELDS };
enum Action { GRID, DETAIL, WRITE, BANK, CUT, PASTE, CLEAR, UNDO, FOLLOW, INSERT_OFF };
enum { SLOTS = 8 };
enum Job { NONE, SAVE_SLOT, LOAD_SLOT, SAVE_NOW };
enum Result { READY, SAVED, LOADED, EMPTY, CORRUPT, IO_ERROR, FULL, RECOVERED };
enum Trigger { FREE_RUN, KEY_GATE, KEY_HOLD, TRIGGERS };

typedef struct {
    Byte row, col, field, step, detail, write, follow, bank;
    Byte length; /* active rows, 1..ROWS */
} Cursor;

typedef struct {
    /* KeyHandler edits one aligned word at a time. OP_Main replaces the
     * pattern only while a load blocks editing and playback. */
    volatile unsigned cells[ROWS][COLS];
    volatile Cursor cursor;
    volatile int play; /* -1 stopped */
    volatile enum Trigger trigger;
    volatile unsigned revision, saved;
    volatile enum Result result, autosave;
    volatile enum Job confirm, job;
    volatile Byte slot, replacing;
    volatile Byte checked_slot, occupied;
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
