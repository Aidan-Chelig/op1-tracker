#include "editor.h"

/* 5x7 columns, top bit first from the low end. Fixed metrics keep every
 * tracker column aligned without consuming the OS's 32 text slots. */
static const Byte font[][5] = {
    ['0']={62,81,73,69,62}, ['1']={0,66,127,64,0}, ['2']={98,81,73,73,70},
    ['3']={34,65,73,73,54}, ['4']={24,20,18,127,16}, ['5']={39,69,69,69,57},
    ['6']={60,74,73,73,48}, ['7']={1,113,9,5,3}, ['8']={54,73,73,73,54},
    ['9']={6,73,73,41,30}, ['A']={126,9,9,9,126}, ['B']={127,73,73,73,54},
    ['C']={62,65,65,65,34}, ['D']={127,65,65,34,28}, ['E']={127,73,73,73,65},
    ['F']={127,9,9,9,1}, ['G']={62,65,73,73,122}, ['H']={127,8,8,8,127},
    ['I']={0,65,127,65,0}, ['J']={32,64,65,63,1}, ['K']={127,8,20,34,65},
    ['L']={127,64,64,64,64}, ['M']={127,2,12,2,127}, ['N']={127,4,8,16,127},
    ['O']={62,65,65,65,62}, ['P']={127,9,9,9,6}, ['Q']={62,65,81,33,94},
    ['R']={127,9,25,41,70}, ['S']={38,73,73,73,50}, ['T']={1,1,127,1,1},
    ['U']={63,64,64,64,63}, ['V']={31,32,64,32,31}, ['W']={127,32,24,32,127},
    ['X']={99,20,8,20,99}, ['Y']={3,4,120,4,3}, ['Z']={97,81,73,69,67},
    ['#']={20,127,20,127,20}, ['-']={8,8,8,8,8}, ['.']={0,96,96,0,0},
    ['+']={8,8,62,8,8}, ['/']={32,16,8,4,2}, ['>']={0,65,34,20,8}
};

typedef unsigned short Ink;
typedef struct { Ink *pixels; int width; } Panel;
enum { BLACK=0x0000, STRIPE=0x1082, RULE=0x2124, DIM=0x52cb, MID=0x9d15,
       WHITE=0xef7d, BLUE=0x353f, GREEN=0x8730, ORANGE=0xfc05, RED=0xfaea };

/* The OS stores columns bottom-addressed from the right, stride 256.
 * Only coordinates in x 0..319 and y 2..146 are used. */
static int scale(int n, int width) { return (n * width + 160) / 320; }
static void box(Panel p, int x, int y, int w, int h, Ink ink)
{
    int x0 = scale(x, p.width), x1 = scale(x+w, p.width);
    int y0 = scale(y, p.width), y1 = scale(y+h, p.width);
    for (int i = x0; i < x1; ++i) {
        Ink *column = p.pixels + 256 * (p.width - 1 - i);
        for (int j = y0; j < y1; ++j) column[j] = ink;
    }
}

static void text(Panel p, int x, int y, Ink ink, const char *s)
{
    /* Snap whole glyphs to physical pixels. Fractional scaling of individual
     * strokes makes the same digit appear at different weights across a row. */
    int top = scale(y+4, p.width) - 4;
    for (; *s; ++s, x += 6) {
        const Byte *glyph = font[(Byte)*s];
        int left = scale(x+2, p.width) - 2;
        for (int i = 0; i < 5; ++i) {
            Ink *column = p.pixels + 256 * (p.width - 1 - left - i) + top;
            int bits = glyph[i];
            for (int j = 0; bits; ++j, bits >>= 1)
                if (bits & 1) column[j] = ink;
        }
    }
}

static void num(Panel p, int x, int y, Ink ink, unsigned n, int digits, unsigned base)
{
    char buf[4];
    buf[digits] = 0;
    while (digits) {
        buf[--digits] = "0123456789ABCDEF"[n % base];
        n /= base;
    }
    text(p, x, y, ink, buf);
}

static void pitch(Panel p, int x, int y, Ink ink, Byte value, int drum)
{
    if (!value || value == OFF) {
        text(p, x, y, ink, value ? "OFF" : "...");
        return;
    }
    int n = value - 1;
    if (drum) {
        text(p, x, y, ink, "P");
        num(p, x+6, y, ink, n-52, 2, 10);
    } else {
        const char *name = "C-C#D-D#E-F-F#G-G#A-A#B-" + 2 * (n % 12);
        char s[] = {name[0], name[1], '0' + n/12 - 1, 0, 0};
        if (n < 12) { s[2] = '-'; s[3] = '1'; } /* C--1 vs C-1 */
        text(p, x, y, ink, s);
    }
}

static int failed(enum Result status)
{
    return status == IO_ERROR || status == FULL || status == CORRUPT;
}

static void bank(Panel p, const Editor *e, Cursor s)
{
    static const char *const message[] = {
        "", "SAVED", "LOADED", "EMPTY", "BAD DATA", "FILE ERROR", "DISK FULL", "RECOVERED"
    };
    text(p,8,24,BLUE,"SLOT");
    for (int n = 1; n <= SLOTS; ++n) {
        int x = 51 + 33*(n-1), selected = n == e->slot;
        box(p,x,21,28,13,selected ? BLUE : RULE);
        num(p,x+8,24,selected ? BLACK : WHITE,n,2,10);
    }
    text(p,8,44,MID,"LENGTH"); num(p,60,44,WHITE,s.length,2,10);
    text(p,100,44,MID,"STEP"); num(p,139,44,WHITE,s.step,2,10);
    text(p,179,44,ORANGE,"PLAYBACK MODE");
    box(p,4,58,312,1,RULE);
    enum Result status = e->autosave;
    const char *state = failed(status) ? message[status] : e->revision != e->saved ? "PENDING" :
        status == EMPTY ? "DEMO" : status == RECOVERED ? "RECOVERED" : "SAVED";
    text(p,8,68,MID,"WORKING COPY");
    text(p,118,68,failed(status) ? RED : e->revision != e->saved ? ORANGE : GREEN,
         e->job == SAVE_NOW ? "SAVING" : state);
    text(p,8,85,MID,"SLOT"); num(p,46,85,BLUE,e->slot,2,10);
    enum Result result = e->result;
    const char *slot = e->checked_slot != e->slot ? "..." : e->occupied ? "IN USE" : "EMPTY";
    if (result != READY) slot = message[result];
    if (e->job == SAVE_SLOT || e->job == LOAD_SLOT) slot = "BUSY";
    text(p,118,85,failed(result) ? RED : WHITE,slot);
    enum Job confirm = e->confirm;
    if (confirm) {
        text(p,8,104,ORANGE,confirm == SAVE_SLOT ? "T1 AGAIN TO OVERWRITE SLOT" : "T2 AGAIN TO REPLACE WORKING COPY");
        text(p,8,117,MID,"T4 CANCEL");
    } else {
        text(p,8,108,BLUE,"BLUE SLOT");
        text(p,179,108,ORANGE,"ORANGE MODE");
    }
    box(p,4,133,312,1,RULE);
    text(p,9,137,WHITE,"SAVE SLOT"); text(p,90,137,WHITE,"LOAD SLOT");
    text(p,173,137,GREEN,"SAVE NOW"); text(p,268,137,MID,"BACK");
}

static void overview(Panel p, const Editor *e, Cursor s, int play)
{
    text(p, 259, 20, MID, "LEN");
    num(p, 294, 20, BLUE, s.length, 2, 10);
    box(p, 258, 33+s.length, 49, 1, BLUE);
    for (int r = 0; r < s.length; ++r) {
        int y = 33+r;
        if (!(r % 16)) box(p, 258, y, 49, 1, RULE);
        for (int c = 0; c < COLS; ++c) {
            Cell cell = read_cell(e,r,c);
            if (cell.pitch) box(p, 260+12*c, y, 9, 1, c == s.col ? GREEN : MID);
        }
        if (r == s.row) box(p, 253, y, 5, 1, BLUE);
        if (r == play) box(p, 309, y, 6, 2, ORANGE);
    }
    text(p, 259, 103, s.follow ? ORANGE : MID, s.follow ? "FOLLOW" : "EDIT");
    if (s.step != 1) {
        text(p,259,114,ORANGE,"STEP");
        num(p,294,114,ORANGE,s.step,2,10);
    }
}

static void grid(Panel p, const Editor *e, Cursor s, int play)
{
    int left = s.row - 4;
    if (left > s.length - 9) left = s.length - 9;
    if (left < 0) left = 0;
    static const char *const labels[] = {"NOTE", "VEL", "GATE", "X", "Y"};
    static const int offsets[] = {34, 84, 137, 190, 217, 245};
    text(p, 7, 20, BLUE, "ROW");
    if (s.detail) {
        for (int f=0; f<FIELDS; ++f)
            text(p, offsets[f]+7, 20, f == s.field ? GREEN : MID, labels[f]);
    } else {
        for (int c=0; c<COLS; ++c) {
            char title[] = {'C','H',' ','1'+c,0};
            text(p, 48+53*c, 20, c == s.col ? GREEN : MID, title);
        }
    }
    for (int i=0; i<9 && left+i < s.length; ++i) {
        int r = left+i, y = 31+10*i;
        int selected = r == s.row;
        if (selected || !(r%4)) box(p, 4, y, 241, 10, selected ? RULE : STRIPE);
        if (r == play) box(p, 1, y+1, 4, 8, ORANGE);
        num(p, 10, y+1, r == play ? ORANGE : selected ? BLUE : r%4 ? MID : WHITE, r, 2, 16);
        int start = s.detail ? offsets[s.field] : 34+53*s.col;
        int width = s.detail ? offsets[s.field+1]-start-1 : 51;
        if (selected) box(p, start, y, width, 10, s.write ? RED : BLUE);
        if (s.detail) {
            Cell c = read_cell(e,r,s.col);
            int present = c.pitch && c.pitch != OFF;
            for (int f=0; f<FIELDS; ++f) {
                Ink fg = selected && f == s.field ? BLACK : c.pitch ? WHITE : DIM;
                int x = offsets[f]+7;
                if (f == NOTE) pitch(p,x,y+1,fg,c.pitch,e->drum);
                else if (!present) text(p,x,y+1,fg,"-");
                else if (f == VELOCITY) num(p,x,y+1,fg,c.velocity ? c.velocity : 100,3,10);
                else if (f == GATE) num(p,x,y+1,fg,c.gate ? c.gate : 24,3,10);
                else num(p,x,y+1,fg,f == ARP_X ? c.arp >> 4 : c.arp & 15,1,16);
            }
        } else {
            for (int j=0; j<COLS; ++j) {
                Cell c = read_cell(e,r,j);
                int hot = selected && j == s.col, x = 34+53*j;
                Ink fg = hot ? BLACK : c.pitch ? WHITE : DIM;
                pitch(p,x+11,y+1,fg,c.pitch,e->drum);
                if (c.pitch && c.pitch != OFF) {
                    int h = 1 + ((c.velocity ? c.velocity : 100) * 6 >> 7);
                    box(p,x+42,y+8-h,2,h,hot ? BLACK : GREEN);
                    if (c.arp) text(p,x+35,y+1,hot ? BLACK : ORANGE,"+");
                }
            }
        }
    }
}

void draw_editor(const Editor *e, Ink *frame, int width, unsigned bpm)
{
    if (!frame || (width != 320 && width != 376 && width != 400)) return;
    Panel p = {frame,width};
    Cursor s = e->cursor;
    int play = e->play;
    if (s.row >= s.length) s.row = s.length - 1;
    if (play >= s.length) play = 0;
    if (s.follow && play >= 0) s.row = play;
    box(p,0,2,320,145,BLACK);
    for (int i=0; i<3; ++i) box(p,6+i*4,10-2*i,2,4+2*i,GREEN);
    text(p,22,6,WHITE,"TRACKER");
    text(p,75,6,MID,e->drum ? "DRUM" : "SYNTH");
    num(p,123,6,WHITE,bpm,3,10);
    text(p,145,6,MID,"BPM");
    if (play >= 0) { text(p,184,6,ORANGE,">"); num(p,195,6,ORANGE,play,2,16); }
    else text(p,181,6,DIM,"STOP");
    text(p,222,6,GREEN,s.bank ? "BANK" : s.detail ? "CELL" : "GRID");
    int writing = s.write && !s.bank;
    box(p,263,4,53,11,writing ? RED : s.bank ? ORANGE : RULE);
    static const char *const modes[] = {"ALWAYS", "ON HOLD", "TOGGLE"};
    int x = writing ? 273 : e->trigger == KEY_GATE ? 266 : 269;
    text(p,x,6,writing || s.bank ? BLACK : WHITE,writing ? "WRITE" : modes[e->trigger]);
    box(p,4,17,312,1,RULE);
    if (s.bank) { bank(p,e,s); return; }
    grid(p,e,s,play);
    overview(p,e,s,play);
    Cell c = read_cell(e,s.row,s.col);
    text(p,7,124,MID,"CH"); num(p,22,124,GREEN,s.col+1,1,10);
    pitch(p,41,124,WHITE,c.pitch,e->drum);
    if (c.pitch && c.pitch != OFF) {
        text(p,79,124,MID,"VEL"); num(p,103,124,WHITE,c.velocity ? c.velocity : 100,3,10);
        text(p,139,124,MID,"GATE"); num(p,169,124,WHITE,c.gate ? c.gate : 24,3,10);
        text(p,209,124,MID,"ARP"); num(p,233,124,ORANGE,c.arp,2,16);
    }
    if (e->has_clip) text(p,259,124,GREEN,"DROP");
    box(p,4,133,312,1,RULE);
    text(p,28,137,s.detail ? MID : WHITE,"GRID");
    text(p,108,137,s.detail ? WHITE : MID,"CELL");
    text(p,185,137,s.write ? WHITE : MID,"WRITE");
    text(p,268,137,failed(e->autosave) ? RED : MID,"BANK");
    if (e->revision != e->saved) box(p,301,139,4,4,failed(e->autosave) ? RED : ORANGE);
}
