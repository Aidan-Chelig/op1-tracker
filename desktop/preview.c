#include <stdio.h>
#include "tracker.h"

static void trace(void *ctx, int col, int midi, int velocity)
{
    printf("%04d  col %d  %-3s  note %3d  vel %3d\n",
           *(int *)ctx, col + 1, velocity ? "on" : "off", midi, velocity);
}

static void show(const Pattern *pattern)
{
    for (int r = 0; r < ROWS; ++r) {
        printf("%02X |", r);
        for (int c = 0; c < COLS; ++c) {
            int n = pattern->cells[r][c].pitch - 1;
            if (n < 0) printf(" ... |");
            else if (n == OFF - 1) printf(" OFF |");
            else printf(" %.2s%d |", "C-C#D-D#E-F-F#G-G#A-A#B-" + 2 * (n % 12), n / 12 - 1);
        }
        putchar('\n');
    }
}

int main(void)
{
    Pattern pattern = {0};
    char line[128];
    puts("Enter hex row, column 1-4, MIDI 0-127 (-1 clear, -2 off), velocity, gate ticks, optional hex arp XY.\nExample: 0A 1 60 90 24 47. Commands: view, play, quit.");
    while (fgets(line, sizeof line, stdin)) {
        if (line[0] == 'q') break;
        if (line[0] == 'v') { show(&pattern); continue; }
        if (line[0] == 'p') {
            Player player = {0};
            int t = 0;
            for (; t < ROWS * TICKS_PER_ROW; ++t) tick(&player, &pattern, trace, &t);
            stop(&player, trace, &t);
            continue;
        }
        unsigned row;
        int col, midi, velocity, gate;
        unsigned arp = 0;
        if (sscanf(line, "%4x %4d %4d %4d %4d %4x", &row, &col, &midi, &velocity, &gate, &arp) < 5 || arp > 255 ||
            row >= ROWS || col < 1 || col > COLS || midi < -2 || midi > 127 ||
            velocity < 0 || velocity > 127 || gate < 0 || gate > 255) {
            puts("Invalid cell");
            continue;
        }
        pattern.cells[row][col - 1] = (Cell){midi == -2 ? OFF : midi + 1, velocity, gate, arp};
    }
}
