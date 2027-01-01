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
/* CGA F7 keeps the clean car in native colors between presents. */
#ifndef REV_PC98
/* Rows -5..-1 preserve the top of the car on extension. */
#define GA_TRAVEL 5
#define GA_HUD 182
extern unsigned char *ga_rows[GA_TRAVEL+GA_HUD];
#define GA_ROW(y) ga_rows[(y)+GA_TRAVEL]
void ga_rows_init(unsigned char *store);
void ga_car(unsigned char *store,int pose);
int ga_jet(int frame);
void ga_patch(int y,int width,int height);
void ga_body(int old,int at,const unsigned char LT_GFX_FAR *left,const unsigned char LT_GFX_FAR *right);
void ga_flight(int gap,const unsigned char *feet,unsigned feet_size,
               const unsigned char *road,const unsigned char *runs,unsigned runs_size);
void ga_cloud(const unsigned char *levels,const unsigned short *tint);
#endif
void ga_close(void);
void ga_mark(int x, int y, int width, int height);
void ga_flush(void);
#endif
