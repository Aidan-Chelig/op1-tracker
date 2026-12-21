#include <assert.h>
#include <stdio.h>
#include "tracker.h"
#include "opus_plugin.h"
#include "op1fw.h"

static int held[128], attacks, releases;
static void record(void *ctx, int col, int midi, int velocity)
{
    (void)ctx;
    assert(col >= 0 && col < COLS && midi >= 0 && midi < 128);
    assert(held[midi] == !velocity);
    held[midi] = !!velocity;
    if (velocity) ++attacks;
    else ++releases;
}

static void test_core(void)
{
    Pattern pattern = { .cells = {
        [0] = {{1, 100, 1, 0}, {128, 127, 80, 0}, {128, 80, 12, 0}, {61, 70, 25, 0}},
        [1] = {{61, 80, 4, 0}, {.pitch = OFF}, {.pitch = 65}, {.pitch = OFF}},
        [63] = {{1, 90, 60, 0}}
    } };
    Player p = {0};
    tick(&p, &pattern, record, NULL);
    assert(attacks == 3 && held[0] && held[127] && held[60]);
    tick(&p, &pattern, record, NULL);
    assert(releases == 1 && !held[0]);
    for (int t = 2; t < 24; ++t) tick(&p, &pattern, record, NULL);
    assert(releases == 1);
    tick(&p, &pattern, record, NULL);
    assert(releases == 3 && attacks == 5 && held[60] && held[64]);
    for (int t = 25; t < ROWS * 24; ++t) tick(&p, &pattern, record, NULL);
    assert(!p.row && !p.phase && held[0]);
    tick(&p, &pattern, record, NULL);
    assert(attacks == 9 && releases == 6);
    stop(&p, record, NULL);
    stop(&p, record, NULL);
    assert(attacks == releases && !p.phase && !p.row);
}

static const struct opus_sequencer *registered;
int opus_seq_register(struct opl_self *self, const struct opus_sequencer *seq)
{
    (void)self;
    registered = seq;
    return 0;
}
void fw_make_midinote(void *ev, int index, int velocity)
{
    int *e = ev;
    assert(index >= 0 && index < 24);
    e[0] = index + 53 + 12;
    e[1] = velocity;
    e[2] = 1;
}
void fw_vc_note_on(void *ev, int param)
{
    int *e = ev;
    assert(!param && !e[2]);
    record(NULL, 0, e[0], e[1]);
}
void fw_vc_note_off(void *ev)
{
    int *e = ev;
    assert(!e[1] && !e[2]);
    record(NULL, 0, e[0], 0);
}

void cycle_trigger(const struct opus_sequencer *seq, int mode);
/* Only the mode switch uses the page. Play using OS player callbacks. */
static void test_triggers(int mode)
{
    void *obj = registered->player(mode);
    const struct opus_os_vfn *vt = *(const struct opus_os_vfn **)obj;
    int (*press)(void *, int, int) = vt[2].fn;
    void (*release)(void *, int) = vt[3].fn;
    void (*step)(void *, int) = vt[5].fn;
    void (*halt)(void *) = vt[7].fn;
    assert(!press(obj, 7, 0));
    cycle_trigger(registered, mode);
    step(obj, 0);
    assert(attacks == releases);
    assert(press(obj, 7, 0));
    step(obj, 1);
    assert(held[60] && held[64] && held[67]);
    assert(press(obj, 9, 0));
    for (int t = 1; t <= 24; ++t) step(obj, t);
    assert(held[mode ? 60 : 62] && held[mode ? 67 : 69]);
    release(obj, 9);
    for (int t = 1; t <= 24; ++t) step(obj, t);
    assert(held[60]);
    release(obj, 7);
    assert(press(obj, 0, 0)); /* Re-trigger between ticks. */
    step(obj, 2);
    assert(held[mode ? 60 : 53]);
    release(obj, 0);
    step(obj, 3);
    assert(attacks == releases);

    cycle_trigger(registered, mode);
    assert(press(obj, 19, 0));
    release(obj, 19);
    step(obj, 4);
    assert(held[mode ? 60 : 72]);
    assert(press(obj, 7, 0));
    release(obj, 7);
    for (int t = 1; t <= 24; ++t) step(obj, t);
    assert(held[60]);
    assert(press(obj, 7, 0));
    release(obj, 7);
    step(obj, 5);
    assert(attacks == releases);
    assert(press(obj, 7, 0));
    step(obj, 6);
    assert(held[60]);
    halt(obj);
    step(obj, 7);
    assert(attacks == releases);
    cycle_trigger(registered, mode);
}
static void test_probe(void)
{
    assert(opl_init(NULL) == 0 && registered);
    assert(registered->player(0) != registered->player(1));
    for (int m = 0; m < 2; ++m) {
        void *obj = registered->player(m);
        const struct opus_os_vfn *vt = *(const struct opus_os_vfn **)obj;
        void (*step)(void *, int) = vt[5].fn;
        void (*halt)(void *) = vt[7].fn;
        step(obj, 0);
        assert(held[60] && held[64] && held[67]);
        for (int t = 1; t <= 12; ++t) step(obj, t);
        assert(attacks == releases);
        registered->midi_start(m);
        step(obj, 0);
        assert(held[60]);
        registered->chosen(m, 0);
        assert(attacks == releases);
        step(obj, 0);
        halt(obj);
        assert(attacks == releases);

        /* A three-row loop, then shorten while row 01 is sounding. */
        for (int i = 0; i < 61; ++i) assert(registered->turn(m, 4, -1024));
        for (int t = 0; t < 72; ++t) step(obj, t % 48);
        assert(attacks == releases);
        step(obj, 24);
        assert(held[60] && held[64] && held[67]);
        for (int t = 1; t <= 26; ++t) step(obj, (24+t) % 48);
        for (int i = 0; i < 2; ++i) assert(registered->turn(m, 4, -1));
        for (int t = 27; t < 48; ++t) step(obj, t-24);
        assert(attacks == releases);
        step(obj, 24);
        assert(held[60] && held[64] && held[67]);
        halt(obj);
        test_triggers(m); /* one-row loop */
        for (int i = 0; i < 63; ++i) assert(registered->turn(m, 4, 1024));
        /* One blue and one green count: edit row 01, column 2. */
        assert(registered->turn(m, 0, 1));
        assert(registered->turn(m, 1, 1));
        assert(registered->turn(m, 2, 1));
        assert(registered->turn(m, 1, -1));
        assert(registered->turn(m, 2, 4));
        assert(registered->turn(m, 2, 1024)); /* One semitone, even for a large event. */
        for (int t = 0; t <= 24; ++t) step(obj, t);
        int root = m ? 53 : 60;
        assert(held[root] && held[root + 1]);
        halt(obj);
        struct opus_page page = {.where = m};
        /* Sweep both row 01 notes, stop on the middle note of the opening chord. */
        assert(registered->page_key(&page, 0x0c, 1));
        assert(registered->turn(m, 1, 1));
        assert(registered->turn(m, 0, -1));
        assert(registered->page_key(&page, 0x0c, 0));
        assert(registered->turn(m, 1, -1));
        step(obj, 0);
        assert(held[60] && held[64] && held[67]);
        for (int t = 1; t <= 24; ++t) step(obj, t);
        assert(attacks == releases);
        halt(obj);
        /* Simulate one four-bar loop and the first tick after wrap. */
        int before = attacks;
        for (int t = 0; t <= 16 * 96; ++t) {
            step(obj, t % 48);
            int offset = t - 4 * 96;
            if (offset >= 0 && offset < 24) {
                const int arp[] = {62, 65, 69};
                /* Erasing the playing row must not truncate the effect. */
                if (!offset) {
                    struct opus_page pg = {.where = m};
                    assert(registered->turn(m, 0, 16));
                    assert(registered->page_key(&pg, 0x0c, 1));
                    assert(registered->page_key(&pg, 0x0c, 0));
                }
                assert(held[arp[(offset / 4) % 3]] && attacks == releases + 1);
            }
            if (offset == 24) assert(attacks == releases);
            if (t == 8 * 96) assert(held[64]);
            if (t == 12 * 96) assert(held[67]);
        }
        assert(attacks == before + 14 && held[60] && held[64] && held[67]);
        void (*changed)(void *) = vt[4].fn;
        changed(obj);
        assert(attacks == releases);
    }
}

void test_display(const struct opus_sequencer *seq);
void test_flash(const struct opus_sequencer *seq);
int main(void)
{
    test_core();
    test_probe();
    test_display(registered);
    test_flash(registered);
    assert(attacks == releases);
    printf("ok: %d attacks, %d releases, pattern %zu bytes\n", attacks, releases, sizeof(Pattern));
}
