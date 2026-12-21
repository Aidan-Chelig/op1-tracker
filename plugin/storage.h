#ifndef STORAGE_H
#define STORAGE_H
#include "editor.h"

/* OP_Main only. Slot zero is the working copy. */
int slot_exists(int drum, int slot);
enum Result load_pattern(Editor *e, int slot);
enum Result save_pattern(const Editor *e, int slot, unsigned revision);
#endif
