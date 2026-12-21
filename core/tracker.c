#include "tracker.h"
#include "hxcmod.inc"

/* Use one precise Amiga octave and restore the MIDI octave after processing.
 * No samples or PCM clock: the OP-1 owns the voices and the 96 PPQN clock. */
static int mod_pitch(Player *p, int col, const Cell *cell)
{
    channel *ch = &p->mod.channels[col];
    int midi = cell->pitch - 1;
    int index = 60 + midi % 12;
    if (!p->phase) {
        unsigned period = periodtable_finetune_ptr[0][index];
        note n = {period >> 8, period & 255, 0x10, cell->arp};
        worknote(&n, ch, col + 1, &p->mod);
    } else {
        workeffect(&p->mod, 0, ch);
    }
    int shifted = getnote(&p->mod, ch->period - ch->decalperiod, 0);
    int pitch = midi + shifted - index + p->transpose;
    return pitch >= 0 && pitch <= 127 ? pitch + 1 : 0;
}

static void release(Player *p, int col, Output send, void *ctx)
{
    if (p->held[col]) {
        send(ctx, col, p->held[col] - 1, 0);
        p->held[col] = 0;
    }
    p->remaining[col] = 0;
}

void stop(Player *p, Output send, void *ctx)
{
    for (int col = 0; col < COLS; ++col)
        release(p, col, send, ctx);
    p->row = p->phase = 0;
}

void tick(Player *p, const Pattern *pattern, Output send, void *ctx)
{
    tick_row(p, pattern->cells[p->row], send, ctx);
}

void tick_row(Player *p, const Cell row[COLS], Output send, void *ctx)
{
    Byte next[COLS] = {0};
    for (int col = 0; col < COLS; ++col) {
        const Cell *c = &row[col];
        if (p->remaining[col] && --p->remaining[col] == 0)
            release(p, col, send, ctx);
        if (!c->pitch) continue;
        if (!p->phase) {
            release(p, col, send, ctx);
            if (c->pitch >= OFF || c->velocity > 127) continue;
            p->remaining[col] = c->gate ? c->gate : TICKS_PER_ROW;
        } else if (!p->remaining[col] || !c->arp || p->phase % 4) {
            continue;
        }
        /* Six ProTracker ticks per row. Preserve the original gate across
         * pitch changes, including a temporarily unavailable unison. */
        next[col] = mod_pitch(p, col, c);
        if (next[col] == p->held[col]) next[col] = 0;
        else if (p->held[col]) {
            send(ctx, col, p->held[col] - 1, 0);
            p->held[col] = 0;
        }
    }
    /* Finish every release before any attacks. VoiceCtl releases by pitch. */
    for (int col = 0; col < COLS; ++col) {
        if (!next[col]) continue;
        int owner = 0;
        while (owner < COLS && p->held[owner] != next[col]) ++owner;
        if (owner != COLS) continue;
        p->held[col] = next[col];
        send(ctx, col, next[col] - 1, row[col].velocity ? row[col].velocity : 100);
    }
    if (++p->phase == TICKS_PER_ROW) {
        p->phase = 0;
        if (++p->row == ROWS) p->row = 0;
    }
}
