#ifndef PIPE_H
#define PIPE_H

#include "motor.h"

#ifndef __WATCOMC__
#define __far
#endif

/* Packed surface hooks, also exercised by the host playback test. */
typedef unsigned char FilmByte;
const FilmByte __far *pipe_expand(FilmByte __far *dst,const FilmByte __far *r,unsigned left);
void pipe_unpack(const FilmByte __far *data,int first,int lines);
void pipe_damage(int x,int y,int width,int height);
void pipe_render(const Motor *m,int fresh,FilmByte __far *pixels,const unsigned *rows);

#ifndef REV_W16
/* F7 and the garage never appear together. */
extern FilmByte bench_store[152*150];
#endif

#endif
