#ifndef BUILDS_H
#define BUILDS_H

#include "motor.h"

#define SLOT_COUNT 8
#define FACTORY_COUNT 16
#define NAME_LENGTH 16
#define MAX_BUILD_BYTES 53
typedef struct {
    char name[NAME_LENGTH+1];
    Motor motor;
} Build;

enum { BUILD_OK, BUILD_EMPTY, BUILD_BAD, BUILD_IO, BUILD_CHANGED, BUILD_BUSY };
int build_read(int slot, Build *out);
int build_write(int slot, const Build *new_build, const Build *previous);
int build_character(int c);

void factory_build(int slot, Build *out);
enum { SAVE_BUILD = 1, LOAD_BUILD, FACTORY };
void garage(Motor *m, int action);
void garage_panel(int show);
void garage_text(int col, int line, const char *s, int color);
void garage_notice(const char *s);

#endif
