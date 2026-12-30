#ifndef PCGFX_H
#define PCGFX_H
#include "lt_gfx.h"

#define CGA 4
#define EGA 13
#define VGA60 18
#define VGA 19
int ga_adapter(void);
int ga_open(lt_gfx_surface *screen, int mode);
int ga_cga(void);
void ga_close(void);
void ga_mark(int x, int y, int width, int height);
void ga_flush(void);
#endif
