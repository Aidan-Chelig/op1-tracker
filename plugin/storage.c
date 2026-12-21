#include <stddef.h>
#include "opus_plugin.h"
#include "op1fw.h"
#include "storage.h"

/* TRK1: little-endian 32-bit words, with the same packed cells as Editor.
 * Each instrument and slot owns two generations. Never truncate the newest
 * valid file. No pointers, playback state or compiler-sized enums on disk. */
typedef struct {
    unsigned magic, generation;
    Byte drum, slot, length, step, trigger, reserved[3];
    unsigned cells[ROWS][COLS];
    unsigned checksum;
} Record;
_Static_assert(sizeof(Record) == 1044, "TRK1 layout");
#define MAGIC 0x314b5254u
#define FOLDER "/yaffs2/mod/icy.tracker"

/* Both buffers must start on cache lines for YAFFS reads. */
static Record a __attribute__((aligned(32)));
static Record b __attribute__((aligned(32)));
static char path[] = FOLDER "/s0a.trk";

static const char *filename(int drum, int slot, const Record *record)
{
    char *name = path + sizeof FOLDER;
    name[0] = drum ? 'd' : 's';
    name[1] = '0' + slot;
    name[2] = record == &a ? 'a' : 'b';
    return path;
}

static unsigned checksum(const Record *r)
{
    const Byte *bytes = (const Byte *)r;
    unsigned sum = 2166136261u;
    for (unsigned n = 0; n < __builtin_offsetof(Record, checksum); ++n)
        sum = (sum ^ bytes[n]) * 16777619u;
    return sum;
}

int slot_exists(int drum, int slot)
{
    return !fw_yaffs_access(filename(drum, slot, &a), 0) ||
           !fw_yaffs_access(filename(drum, slot, &b), 0);
}
static enum Result read_copy(Record *r, int drum, int slot)
{
    const char *name = filename(drum, slot, r);
    if (fw_yaffs_access(name, 0) < 0) return EMPTY;
    int fd = fw_yaffs_open(name, 0, 0);
    if (fd < 0) return IO_ERROR;
    int n = fw_yaffs_read(fd, r, sizeof *r);
    if (fw_yaffs_close(fd) < 0 || n < 0) return IO_ERROR;
    if (n != sizeof *r || r->magic != MAGIC || r->checksum != checksum(r) ||
        r->drum != drum || r->slot != slot || r->trigger >= TRIGGERS ||
        !r->length || r->length > ROWS || r->step > 16) return CORRUPT;
    for (int row = 0; row < ROWS; ++row)
        for (int col = 0; col < COLS; ++col) {
            unsigned cell = r->cells[row][col];
            if ((cell & 255) > OFF || (cell & 0x8000)) return CORRUPT;
        }
    return LOADED;
}

static enum Result newest(int drum, int slot, Record **best)
{
    enum Result x = read_copy(&a, drum, slot), y = read_copy(&b, drum, slot);
    *best = NULL;
    if (x == LOADED) *best = &a;
    if (y == LOADED && (!*best || (int)(b.generation - a.generation) > 0)) *best = &b;
    if (x == IO_ERROR || y == IO_ERROR) return IO_ERROR;
    if (x == CORRUPT || y == CORRUPT) return *best ? RECOVERED : CORRUPT;
    return *best ? LOADED : EMPTY;
}

enum Result load_pattern(Editor *e, int slot)
{
    Record *r;
    enum Result status = newest(e->drum, slot, &r);
    if (!r) return status;
    e->replacing = 1;
    for (int row = 0; row < ROWS; ++row)
        for (int col = 0; col < COLS; ++col)
            e->cells[row][col] = r->cells[row][col];
    e->cursor.length = r->length;
    e->cursor.step = r->step;
    e->cursor.row = e->cursor.follow = e->cursor.write = 0;
    e->has_undo = e->erasing = 0;
    e->trigger = r->trigger;
    /* Caller publishes the rewind before clearing replacing. */
    return status == IO_ERROR ? RECOVERED : status;
}

enum Result save_pattern(const Editor *e, int slot, unsigned revision)
{
    if (opus_flash_headroom() < 4096) return FULL;
    if (fw_yaffs_access(FOLDER, 0) < 0 && fw_yaffs_mkdir(FOLDER, 0700) < 0) return IO_ERROR;
    Record *last;
    if (newest(e->drum, slot, &last) == IO_ERROR) return IO_ERROR;
    Record *r = last == &a ? &b : &a;
    r->magic = MAGIC;
    r->generation = last ? last->generation + 1 : 1;
    r->drum = e->drum;
    r->slot = slot;
    r->length = e->cursor.length;
    r->step = e->cursor.step;
    r->trigger = e->trigger;
    r->reserved[0] = r->reserved[1] = r->reserved[2] = 0;
    for (int row = 0; row < ROWS; ++row)
        for (int col = 0; col < COLS; ++col)
            r->cells[row][col] = e->cells[row][col];
    if (revision != e->revision) return READY; /* edited during snapshot */
    r->checksum = checksum(r);
    unsigned expected = r->checksum;
    int fd = fw_yaffs_open(filename(e->drum, slot, r), 2 | 0x40 | 0x200, 0600);
    if (fd < 0) return IO_ERROR;
    int n = fw_yaffs_write(fd, r, sizeof *r);
    if (fw_yaffs_close(fd) < 0 || n != sizeof *r) return IO_ERROR;
    if (read_copy(r, e->drum, slot) != LOADED || r->checksum != expected) return IO_ERROR;
    return SAVED;
}
