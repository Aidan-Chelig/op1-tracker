#include "tracker.h"

static void release(Player *p, int col, Output send, void *ctx)
{
    if (p->held[col]) {
        send(ctx, col, p->held[col] - 1, 0);
        p->held[col] = p->remaining[col] = 0;
    }
}

void stop(Player *p, Output send, void *ctx)
{
    for (int col = 0; col < COLS; ++col)
        release(p, col, send, ctx);
    p->row = p->phase = 0;
}

void tick(Player *p, const Pattern *pattern, Output send, void *ctx)
{
    const Cell *row = pattern->cells[p->row];
    /* Release before any attacks, including moves between columns. */
    for (int col = 0; col < COLS; ++col) {
        if ((p->remaining[col] && --p->remaining[col] == 0) ||
            (!p->phase && row[col].pitch))
            release(p, col, send, ctx);
    }
    if (!p->phase) {
        for (int col = 0; col < COLS; ++col) {
            const Cell *c = &row[col];
            if (!c->pitch || c->pitch >= OFF || c->velocity > 127) continue;
            /* VoiceCtl releases by pitch, not column. First owner wins. */
            int owner = 0;
            while (owner < COLS && p->held[owner] != c->pitch) ++owner;
            if (owner != COLS) continue;
            p->held[col] = c->pitch;
            p->remaining[col] = c->gate ? c->gate : TICKS_PER_ROW;
            send(ctx, col, c->pitch - 1, c->velocity ? c->velocity : 100);
        }
    }
    if (++p->phase == TICKS_PER_ROW) {
        p->phase = 0;
        if (++p->row == ROWS) p->row = 0;
    }
}
