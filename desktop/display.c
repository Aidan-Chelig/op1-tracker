#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "editor.h"
#include "opus_plugin.h"
#include "op1fw.h"

static struct opus_page page;
static unsigned short frame[400 * 256];
static int width, shift;

int opus_art_text(struct opl_self *self, const char *name, const char *svg, unsigned len)
{
    (void)self;
    assert(name && len == strlen(svg) && !strncmp(svg, "<svg", 4));
    return 0;
}
void fw_screen_draw(void *screen) { (void)screen; }
int fw_shift_held(void) { return shift; }
void cycle_trigger(const struct opus_sequencer *seq, int mode)
{
    struct opus_page pg = {.where = mode};
    assert(!shift);
    assert(seq->page_key(&pg, 0x09, 1));
    assert(seq->page_key(&pg, 0x09, 0));
    assert(seq->turn(mode, 3, 4)); /* One mode per turn, even with a large delta. */
    assert(seq->page_key(&pg, 0x09, 1));
    assert(seq->page_key(&pg, 0x09, 0));
}
int fw_key_to_index(int key) { assert(key == 0x0d); return 0; }
static int page_known;
int opus_page_now(struct opus_page *out) { *out = page; return page_known; }
void opus_tempo(struct opus_tempo *t) { t->mbpm = 120000; }
static void (*begin)(void);
static void (*finish)(unsigned short *);
void opus_on_frame_begin(struct opl_self *self, void (*fn)(void)) { (void)self; begin = fn; }
void opus_on_frame(struct opl_self *self, void (*fn)(unsigned short *)) { (void)self; finish = fn; }
int opus_panel_size(int *cols) { if (cols) *cols = width / 2; return width; }

static void snapshot(const struct opus_sequencer *seq, const char *name, int size)
{
    width = size;
    memset(frame, 0, sizeof frame);
    begin();
    seq->screen_draw(NULL, 0);
    finish(frame);
    unsigned lit = 0;
    for (int i = 0; i < 400 * 256; ++i) {
        if (!frame[i]) continue;
        assert(i / 256 < width && i % 256 >= 2 && i % 256 < width / 2);
        ++lit;
    }
    assert(lit > 1000);
    if (!name || !getenv("TRACKER_RENDER")) return;
    FILE *out = fopen(name, "wb");
    assert(out);
    fprintf(out, "P6\n%d %d\n255\n", width, width / 2);
    for (int y = 0; y < width / 2; ++y) {
        for (int x = 0; x < width; ++x) {
            unsigned rgb = frame[256 * (width - 1 - x) + y];
            fputc((rgb >> 11) * 255 / 31, out);
            fputc(((rgb >> 5) & 63) * 255 / 63, out);
            fputc((rgb & 31) * 255 / 31, out);
        }
    }
    assert(!fclose(out));
}

static void test_edits(void)
{
    Editor e = {0};
    editor_init(&e, &(Pattern){0}, 0);
    turn(&e, 0, -1, 0);
    turn(&e, 1, 10, 0);
    enter_note(&e, 0);
    assert(!read_cell(&e, 63, 3).pitch);
    action(&e, WRITE);
    enter_note(&e, 0);
    assert(!e.cursor.row && read_cell(&e, 63, 3).pitch == 1);
    action(&e, FOLLOW);
    e.play = 63;
    action(&e, CUT);
    assert(!read_cell(&e, 63, 3).pitch);
    action(&e, CUT); /* Empty cell: keep the clipboard and undo target. */
    action(&e, UNDO);
    assert(read_cell(&e, 63, 3).pitch == 1);
    assert(!e.cursor.follow && e.cursor.row == 63);
    turn(&e, 0, -57, 1);
    assert(e.cursor.length == 7 && e.cursor.row == 6);
    action(&e, UNDO);
    assert(e.cursor.row == 6);
    enter_note(&e, 60);
    assert(e.cursor.row == 0);
    turn(&e, 0, -8, 0);
    assert(e.cursor.row == 6);
    turn(&e, 0, -100, 1);
    assert(e.cursor.length == 1 && !e.cursor.row);
    turn(&e, 0, 100, 1);
    assert(e.cursor.length == 64 && read_cell(&e, 63, 3).pitch == 1);
    turn(&e, 0, 3, 0);
    action(&e, PASTE);
    assert(read_cell(&e, 3, 3).pitch == 1);
    action(&e, INSERT_OFF);
    assert(read_cell(&e, 3, 3).pitch == OFF);
    action(&e, UNDO);
    assert(read_cell(&e, 3, 3).pitch == 1);
    action(&e, UNDO);
    assert(read_cell(&e, 3, 3).pitch == OFF);
    action(&e, DETAIL);
    for (int f = NOTE; f < FIELDS; ++f) {
        turn(&e, 2, 255, 1);
        turn(&e, 2, 255, 1);
        turn(&e, 1, 1, 0);
    }
    Cell c = read_cell(&e, 3, 3);
    assert(c.pitch == 128 && c.velocity == 127 && c.gate == 255 && c.arp == 255);
    assert(e.cursor.field == ARP_Y);
    turn(&e, 3, 100, 0);
    assert(e.cursor.step == 16);
    turn(&e, 3, -100, 0);
    enter_note(&e, 60);
    assert(e.cursor.row == 3);
    action(&e, BANK);
    turn(&e, 0, 1, 0);
    enter_note(&e, 61);
    assert(e.cursor.row == 3 && read_cell(&e, 3, 3).pitch == 61);
}

static void tap(const struct opus_sequencer *seq, int key)
{
    assert(seq->page_key(&page, key, 1));
    assert(seq->page_key(&page, key, 0));
}

static void test_dials(const struct opus_sequencer *seq)
{
    unsigned short initial[sizeof frame / sizeof *frame];
    snapshot(seq, NULL, 320);
    memcpy(initial, frame, sizeof frame);
    for (int knob = 1; knob <= 3; ++knob) {
        assert(seq->turn(page.where, knob, 1024));
        snapshot(seq, NULL, 320);
        assert(memcmp(initial, frame, sizeof frame) != 0);
        assert(seq->turn(page.where, knob, -1));
        snapshot(seq, NULL, 320);
        assert(memcmp(initial, frame, sizeof frame) == 0);
        assert(seq->turn(page.where, knob, 1));
        assert(seq->turn(page.where, knob, -1024));
        snapshot(seq, NULL, 320);
        assert(memcmp(initial, frame, sizeof frame) == 0);
    }
}

static void clockwise(const struct opus_sequencer *seq, int knob, int count)
{
    for (int i = 0; i < count; ++i) assert(seq->turn(page.where, knob, 1));
}

static void test_sweep(void)
{
    Editor e = {0};
    editor_init(&e, &(Pattern){0}, 0);
    e.cursor.length = 3;
    e.erasing = 1;
    e.cells[0][0] = e.cells[1][0] = e.cells[2][0] = 61;
    turn(&e, 0, -2, 0);
    assert(!e.cells[0][0] && !e.cells[2][0] && e.cells[1][0]);
    turn(&e, 1, -1, 0); /* Blocked at column 1. */
    action(&e, DETAIL);
    turn(&e, 1, 1, 0); /* Change field, not cell. */
    turn(&e, 0, 1, 1); /* Resize, not navigation. */
    assert(e.cells[1][0]);
    turn(&e, 1, 1, 1);
    assert(!e.cells[1][0] && e.cursor.col == 1);
}
void test_display(const struct opus_sequencer *seq)
{
    test_edits();
    test_sweep();
    seq->screen_init(NULL);
    assert(begin && finish);
    page.kind = OPUS_PAGE_SEQ;
    page.module = seq;
    /* test_probe erased row 10 (hex) in both instruments. */
    assert(seq->turn(page.where, 0, -16));
    test_dials(seq);
    assert(!seq->page_key(&page, 0x0d, 1));
    tap(seq, 0x08);
    assert(!seq->page_key(&page, 0x0d, 0));
    assert(seq->page_key(&page, 0x0d, 1));
    tap(seq, 0x08);
    assert(seq->page_key(&page, 0x0d, 0));
    void *obj = seq->player(0);
    const struct opus_os_vfn *vt = *(const struct opus_os_vfn **)obj;
    void (*step)(void *, int) = vt[5].fn;
    step(obj, 0);
    tap(seq, 0x08);
    for (int n = 0; n < 4; ++n) {
        tap(seq, 0x0d);
        assert(seq->turn(page.where, 0, -1));
        clockwise(seq, 2, n * 2);
        assert(seq->turn(page.where, 0, 1));
    }
    shift = 1;
    tap(seq, 0x07);
    shift = 0;
    assert(seq->turn(page.where, 0, -2));
    tap(seq, 0x07);
    clockwise(seq, 1, 3);
    clockwise(seq, 2, 4);
    assert(seq->turn(page.where, 1, 1));
    clockwise(seq, 2, 7);
    tap(seq, 0x06);
    shift = 1;
    for (int i = 0; i < 57; ++i) assert(seq->turn(page.where, 0, -1024));
    shift = 0;
    snapshot(seq, "build/grid.ppm", 320);
    /* No page info and no Tracker draw on the next frame: leave it alone. */
    begin();
    memset(frame, 0, sizeof frame);
    finish(frame);
    for (unsigned i = 0; i < sizeof frame / sizeof *frame; ++i) assert(!frame[i]);
    page_known = 1;
    tap(seq, 0x07);
    assert(seq->turn(page.where, 3, -4)); /* Show step zero for chord entry. */
    snapshot(seq, "build/cell.ppm", 376);
    tap(seq, 0x09);
    snapshot(seq, "build/bank.ppm", 400);
    seq->chosen(0, 0);
    page.where = 1;
    assert(seq->turn(page.where, 0, -16));
    cycle_trigger(seq, 1);
    snapshot(seq, "build/drum.ppm", 376);
}
