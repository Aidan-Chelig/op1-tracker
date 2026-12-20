#include "opus_plugin.h"
#include "op1fw.h"
#include "tracker.h"

#ifdef __bfin__
_Static_assert(sizeof(struct opus_os_vfn) == 8, "OS dispatch stride");
_Static_assert(__builtin_offsetof(struct opus_os_vfn, fn) == 4, "OS dispatch offset");
_Static_assert(sizeof(int) == 4, "VoiceCtl event word size");
#endif

/* Fixed test phrase, one bar apart. The editor will replace this data. */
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
} Instrument;

static void output(void *ctx, int col, int midi, int velocity)
{
    Instrument *instrument = ctx;
    int *event = instrument->events[col];
    if (!velocity) {
        event[1] = 0;
        fw_vc_note_off(event);
        return;
    }
    /* This probe uses only the physical keyboard range at octave zero. */
    fw_make_midinote(event, midi - 53, velocity);
    event[0] = midi;
    event[2] = 0; /* no USB echo */
    fw_vc_note_on(event, 0);
}

static void reset(void *obj)
{
    Instrument *i = obj;
    stop(&i->clock, output, i);
}
static void advance(void *obj, int pos)
{
    Instrument *i = obj;
    (void)pos; /* wraps at 48, not an absolute position */
    tick(&i->clock, &phrase, output, i);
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
static void chosen(int mode, int on) { if (!on) restart(mode); }

int opl_init(struct opl_self *self)
{
    static const struct opus_sequencer seq = {
        .size = sizeof(struct opus_sequencer), .name = "tracker",
        .player = player, .midi_start = restart, .chosen = chosen
    };
    return opus_seq_register(self, &seq) < 0 ? -1 : 0;
}
