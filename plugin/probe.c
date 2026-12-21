#include "opus_plugin.h"
#include "op1fw.h"
#include "editor.h"
#include "grid.h"

#ifdef __bfin__
_Static_assert(sizeof(struct opus_os_vfn) == 8, "OS dispatch stride");
_Static_assert(__builtin_offsetof(struct opus_os_vfn, fn) == 4, "OS dispatch offset");
_Static_assert(sizeof(int) == 4, "VoiceCtl event word size");
#endif

/* Initial pattern, copied separately for synth and drum. */
static const Pattern phrase = { .cells = {
    [0]  = {{60 + 1, 90, 12, 0}, {64 + 1, 75, 12, 0}, {67 + 1, 75, 12, 0}},
    [16] = {{62 + 1, 90, 24, 0x37}}, /* D F A D F A */
    [32] = {{64 + 1, 90, 12, 0}},
    [48] = {{67 + 1, 90, 12, 0}}
} };

typedef struct {
    const struct opus_os_vfn *methods;
    Player clock;
    int events[COLS][4];
    Editor editor;
    Cell row[COLS];
    unsigned consumed;
} Instrument;

static void output(void *ctx, int col, int midi, int velocity)
{
    Instrument *instrument = ctx;
    int *event = instrument->events[col];
    if (!velocity) {
        if (event[0] < 0) return;
        event[1] = 0;
        fw_vc_note_off(event);
        return;
    }
    /* Construct with a physical key, then restore absolute pitch. */
    int key = midi - 53;
    if (instrument->editor.drum && (unsigned)key >= 24) {
        event[0] = -1;
        return;
    }
    fw_make_midinote(event, (unsigned)key < 24 ? key : 0, velocity);
    event[0] = midi;
    event[2] = 0; /* no USB echo */
    fw_vc_note_on(event, 0);
}

static void reset(void *obj)
{
    Instrument *i = obj;
    stop(&i->clock, output, i);
    i->editor.play = -1;
}
static void advance(void *obj, int pos)
{
    Instrument *i = obj;
    (void)pos; /* wraps at 48, not an absolute position */
    /* Latch once so edits cannot change a running arpeggio. */
    if (!i->clock.phase) {
        if (i->clock.row >= i->editor.cursor.length) i->clock.row = 0;
        i->editor.play = i->clock.row;
        for (int c = 0; c < COLS; ++c)
            i->row[c] = read_cell(&i->editor, i->clock.row, c);
    }
    tick_row(&i->clock, i->row, output, i);
}
static int idle(void *i) { (void)i; return 0; }
static int down(void *i, int key, int shift)
{
    (void)i; (void)key; (void)shift;
    return 0;
}
static void up(void *i, int key) { (void)i; (void)key; }

/* Function pointers are at entry + 4 on Blackfin. */
static const struct opus_os_vfn methods[] = {
    {0}, {.fn = idle}, {.fn = down}, {.fn = up},
    {.fn = reset}, {.fn = advance}, {.fn = idle}, {.fn = reset}
};
static Instrument instruments[2] = {{.methods = methods}, {.methods = methods}};
static void *player(int mode) { return &instruments[mode]; }
static void restart(int mode) { reset(player(mode)); }
static volatile int last_mode;
static void chosen(int mode, int on)
{
    if (!on) restart(mode);
    else if ((unsigned)mode < 2) last_mode = mode;
}

/* page_turn rounds four raw counts into one step. Use the sequencer's
 * raw callback for immediate navigation, keeping fine control for edits. */
static int raw_turn(int mode, int encoder, int delta)
{
    static int remainder[2][2];
    if ((unsigned)mode > 1 || (unsigned)encoder > 7) return 0;
    last_mode = mode;
    int knob = encoder & 3;
    if (knob >= 2) {
        int *pending = &remainder[mode][knob - 2];
        int count = *pending + (delta < -1024 ? -1024 : delta > 1024 ? 1024 : delta);
        delta = count / 4;
        *pending = count % 4;
    }
    turn(&instruments[mode].editor, knob, delta, encoder >= 4 || fw_shift_held());
    return 1;
}

/* fw_key_to_index asserts on any code outside the documented keyboard. */
static int musical(int k)
{
    return (k >= 0x0d && k <= 0x0f) || (k >= 0x16 && k <= 0x20) ||
           (k >= 0x27 && k <= 0x2a) || (k >= 0x30 && k <= 0x35);
}

static int page_key(struct opus_page *pg, int k, int pressed)
{
    if ((unsigned)pg->where > 1) return 0;
    last_mode = pg->where;
    Instrument *i = &instruments[pg->where];
    Editor *e = &i->editor;
    if (musical(k)) {
        int index = fw_key_to_index(k);
        if ((unsigned)index >= 24) return 0;
        unsigned bit = 1u << index;
        int taken = (i->consumed & bit) != 0;
        i->consumed &= ~bit;
        if (!pressed) return taken;
        if (!e->cursor.write || e->cursor.help) return 0;
        int event[4];
        fw_make_midinote(event, index, 100);
        enter_note(e, e->drum ? index+53 : event[0]);
        i->consumed |= bit;
        return 1;
    }
    enum Action a;
    switch (k) {
    case 0x06: a = fw_shift_held() ? FOLLOW : GRID; break;
    case 0x07: a = fw_shift_held() ? INSERT_OFF : DETAIL; break;
    case 0x08: a = WRITE; break;
    case 0x09: a = HELP; break;
    case 0x0a: a = COPY; break;
    case 0x0b: a = PASTE; break;
    case 0x0c: a = fw_shift_held() ? UNDO : CLEAR; break;
    default: return 0;
    }
    if (pressed) action(e,a);
    return 1;
}

/* The OS draws the sequencer document. Use the completed frame instead
 * of requiring a page pixel context inside the document callback. */
static int tracker_visible;
static void frame_begin(void) { tracker_visible = 0; }
static void screen_init(void *scr) { (void)scr; }
static void screen_draw(void *scr, int dt)
{
    (void)dt;
    fw_screen_draw(scr);
    tracker_visible = 1;
}

static const struct opus_sequencer seq = {
    .size = sizeof(struct opus_sequencer), .name = "tracker",
    .player = player, .midi_start = restart, .chosen = chosen,
    .svg = "/yaffs2/mod/icy.tracker/grid.svg",
    .screen_init = screen_init, .screen_draw = screen_draw,
    .page_key = page_key, .turn = raw_turn
};

static void frame_draw(unsigned short *frame)
{
    struct opus_page pg;
    int mode = last_mode;
    if (opus_page_now(&pg)) {
        if (pg.kind != OPUS_PAGE_SEQ || (pg.module && pg.module != &seq)) return;
        if (!tracker_visible && pg.module != &seq) return;
        if ((unsigned)pg.where < 2) mode = pg.where;
    } else if (!tracker_visible) return;

    struct opus_tempo tempo = {.size = sizeof tempo};
    opus_tempo(&tempo);
    draw_editor(&instruments[mode].editor, frame, opus_panel_size(0), (tempo.mbpm + 500) / 1000);
}

int opl_init(struct opl_self *self)
{
    if (opus_art_text(self, "grid.svg", svg, sizeof svg - 1) < 0) return -1;
    for (int m = 0; m < 2; ++m) editor_init(&instruments[m].editor, &phrase, m);
    if (opus_seq_register(self, &seq) < 0) return -1;
    opus_on_frame_begin(self, frame_begin);
    opus_on_frame(self, frame_draw);
    return 0;
}
