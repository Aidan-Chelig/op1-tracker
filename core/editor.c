#include "editor.h"

_Static_assert(sizeof(unsigned) == 4, "cell publication requires 32 bits");
static unsigned pack(Cell c)
{
    return c.pitch | (unsigned)c.velocity << 8 | (unsigned)c.gate << 16 | (unsigned)c.arp << 24;
}

Cell read_cell(const Editor *e, int row, int col)
{
    unsigned n = e->cells[row][col];
    return (Cell){n, n >> 8, n >> 16, n >> 24};
}

void editor_init(Editor *e, const Pattern *seed, int drum)
{
    e->play = -1;
    e->drum = drum;
    e->slot = 1;
    e->cursor.step = 1;
    e->cursor.length = ROWS;
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
            e->cells[r][c] = pack(seed->cells[r][c]);
}

static void anchor(Editor *e)
{
    int play = e->play;
    if (e->cursor.follow && play >= 0) e->cursor.row = play < e->cursor.length ? play : 0;
    e->cursor.follow = 0;
}

static void change(Editor *e, unsigned value)
{
    int r = e->cursor.row, c = e->cursor.col;
    if (e->cells[r][c] == value) return;
    e->previous = e->cells[r][c];
    e->undo_row = r;
    e->undo_col = c;
    e->has_undo = 1;
    e->cells[r][c] = value;
    ++e->revision;
}

static int clamp(int n, int low, int high)
{
    return n < low ? low : n > high ? high : n;
}

void enter_note(Editor *e, int midi)
{
    volatile Cursor *s = &e->cursor;
    if (!s->write || s->bank || midi < 0 || midi > 127) return;
    anchor(e);
    Cell cell = read_cell(e, s->row, s->col);
    cell.pitch = midi + 1;
    change(e, pack(cell));
    s->row = (s->row + s->step) % s->length;
}

void turn(Editor *e, int encoder, int delta, int shift)
{
    volatile Cursor *s = &e->cursor;
    if (!delta || s->bank) return;
    delta = clamp(delta, -255, 255);
    if (encoder == 3) {
        int step = clamp(s->step + delta, 0, 16);
        if (step == s->step) return;
        s->step = step;
        ++e->revision;
        return;
    }
    if (encoder == 0 && shift) {
        int length = clamp(s->length + delta, 1, ROWS);
        if (length == s->length) return;
        if (s->row >= length) s->row = length - 1;
        s->length = length;
        ++e->revision;
        return;
    }
    anchor(e);
    if (encoder == 0) {
        if (e->erasing && s->length > 1) {
            int direction = delta > 0 ? 1 : -1;
            while (delta) {
                change(e, 0);
                s->row = (s->row + direction + s->length) % s->length;
                delta -= direction;
            }
            return;
        }
        int row = (s->row + delta) % s->length;
        s->row = row < 0 ? row + s->length : row;
    } else if (encoder == 1) {
        if (s->detail && !shift) s->field = clamp(s->field + delta, 0, FIELDS - 1);
        else {
            int col = clamp(s->col + delta, 0, COLS - 1);
            if (e->erasing && col != s->col) change(e, 0);
            s->col = col;
        }
    } else if (encoder == 2) {
        Cell c = read_cell(e, s->row, s->col);
        if (!c.pitch || c.pitch == OFF) {
            c.pitch = e->drum ? 54 : 61;
            if (!s->detail || s->field == NOTE) delta = 0;
        }
        switch (s->detail ? s->field : NOTE) {
        case NOTE:
            c.pitch = clamp(c.pitch + delta * (shift ? 12 : 1), e->drum ? 54 : 1, e->drum ? 77 : 128);
            break;
        case VELOCITY:
            c.velocity = clamp((c.velocity ? c.velocity : 100) + delta * (shift ? 8 : 1), 1, 127);
            break;
        case GATE:
            c.gate = clamp((c.gate ? c.gate : 24) + delta * (shift ? 6 : 1), 1, 255);
            break;
        case ARP_X: c.arp = (clamp((c.arp >> 4) + delta, 0, 15) << 4) | (c.arp & 15); break;
        case ARP_Y: c.arp = (c.arp & 240) | clamp((c.arp & 15) + delta, 0, 15); break;
        }
        change(e, pack(c));
    }
}

void action(Editor *e, enum Action key)
{
    volatile Cursor *s = &e->cursor;
    if (key == BANK) {
        s->bank = !s->bank;
        e->erasing = 0;
        e->confirm = NONE;
        e->result = READY;
        return;
    }
    if (s->bank) return;
    if (key == GRID || key == DETAIL) {
        s->detail = key == DETAIL;
        return;
    }
    if (key == FOLLOW && !s->follow) { s->follow = 1; return; }
    anchor(e);
    switch (key) {
    case WRITE: s->write = !s->write; break;
    case CLEAR: change(e, 0); break;
    case INSERT_OFF: change(e, OFF); break;
    case CUT: {
        unsigned cell = e->cells[s->row][s->col];
        if (!cell) break;
        e->clip = cell;
        e->has_clip = 1;
        change(e, 0);
        break;
    }
    case PASTE: if (e->has_clip) change(e, e->clip); break;
    case UNDO:
        if (e->has_undo && e->undo_row < s->length) {
            s->row = e->undo_row;
            s->col = e->undo_col;
            change(e, e->previous); /* swap: repeat to redo */
        }
        break;
    default: break;
    }
}
