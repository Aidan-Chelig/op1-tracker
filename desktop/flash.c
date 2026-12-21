#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "opus_plugin.h"
#include "op1fw.h"
#include "../plugin/storage.h"

static void (*pass)(void), (*timer)(void);
static int room = 65536, idle = 1, writes, truncate_write;
static struct { Byte data[1200]; unsigned size; } files[36];

void opus_on_main_pass(struct opl_self *self, void (*fn)(void)) { (void)self; pass = fn; }
void opus_key_timer(struct opl_self *self, unsigned ms, void (*fn)(void))
{
    (void)self;
    assert(ms == 2000);
    timer = fn;
}
int opus_bgfile_idle(void) { return idle; }
int opus_flash_headroom(void) { return room; }
int fw_yaffs_mkdir(const char *path, int mode) { (void)path; (void)mode; return 0; }

#define ROOT "/yaffs2/mod/icy.tracker"
static int file_number(const char *path)
{
    assert(!strncmp(path, ROOT "/", sizeof ROOT));
    const char *p = path + sizeof ROOT;
    assert((p[0] == 's' || p[0] == 'd') && p[1] >= '0' && p[1] <= '8');
    assert(!strcmp(p+2, "a.trk") || !strcmp(p+2, "b.trk"));
    return (p[0] == 'd') * 18 + (p[1] - '0') * 2 + p[2] - 'a';
}
int fw_yaffs_access(const char *path, int mode)
{
    assert(!mode);
    return !strcmp(path, ROOT) || files[file_number(path)].size ? 0 : -1;
}
int fw_yaffs_open(const char *path, int flags, int mode)
{
    int fd = file_number(path);
    if (flags) {
        assert(flags == 0x242 && mode == 0600);
        files[fd].size = 0;
    }
    return fd;
}
int fw_yaffs_close(int fd) { (void)fd; return 0; }
int fw_yaffs_write(int fd, const void *data, unsigned size)
{
    ++writes;
    assert(size <= sizeof files[fd].data);
    if (truncate_write) size /= 2;
    memcpy(files[fd].data, data, size);
    return files[fd].size = size;
}
int fw_yaffs_read(int fd, void *data, unsigned size)
{
    assert(!((uintptr_t)data & 31));
    if (size > files[fd].size) size = files[fd].size;
    memcpy(data, files[fd].data, size);
    return size;
}

static void tap(const struct opus_sequencer *seq, int key)
{
    struct opus_page page = {.where = 0};
    assert(seq->page_key(&page, key, 1));
    assert(seq->page_key(&page, key, 0));
}

void test_flash(const struct opus_sequencer *seq)
{
    /* Both instruments were edited in test_display. Synth is in BANK. */
    assert(pass && timer && !writes);
    pass();
    assert(!writes);
    timer();
    idle = 0;
    pass();
    assert(!writes);
    idle = 1;
    pass(); pass(); pass();
    assert(writes == 2);
    Editor synth = {0}, drum = {.drum = 1};
    assert(load_pattern(&synth, 0) == LOADED);
    assert(synth.cursor.length == 7 && !synth.cursor.step && synth.trigger == FREE_RUN);
    assert(read_cell(&synth, 3, 0).arp == 0x47);
    assert(load_pattern(&drum, 0) == LOADED && drum.trigger == KEY_GATE);
    assert(drum.cursor.length == ROWS && drum.cursor.step == 1);

    seq->turn(0, 0, -1); /* wrap to slot 8 */
    tap(seq, 6); pass();
    assert(writes == 2);
    tap(seq, 6); pass();
    assert(writes == 3 && load_pattern(&synth, 8) == LOADED);
    assert(load_pattern(&drum, 8) == EMPTY);
    seq->turn(0, 3, 1);
    tap(seq, 8); pass(); /* save working copy, not the slot */
    assert(load_pattern(&synth, 0) == LOADED && synth.trigger == KEY_GATE);
    tap(seq, 7); tap(seq, 7); pass(); pass();
    assert(load_pattern(&synth, 0) == LOADED && synth.trigger == FREE_RUN);
    assert(writes == 5);

    /* Torn writes, checksum errors and low space leave a valid generation. */
    synth.cells[63][3] = 72;
    truncate_write = 1;
    assert(save_pattern(&synth, 8, 0) == IO_ERROR);
    truncate_write = 0;
    Editor restart = {0};
    assert(load_pattern(&restart, 8) == RECOVERED && !restart.cells[63][3]);
    assert(save_pattern(&synth, 8, 0) == SAVED);
    assert(load_pattern(&restart, 8) == LOADED && restart.cells[63][3] == 72);
    files[17].data[200] ^= 1;
    assert(load_pattern(&restart, 8) == RECOVERED && !restart.cells[63][3]);
    room = 0;
    assert(save_pattern(&synth, 8, 0) == FULL);
    files[16].data[100] ^= 1;
    assert(load_pattern(&synth, 8) == CORRUPT && synth.cells[63][3] == 72);
}
