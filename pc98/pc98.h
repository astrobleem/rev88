#ifndef REV_PC98_H
#define REV_PC98_H
#include "motor.h"
int pc98_platform(void);
unsigned char pc98_bda(unsigned off);
void pc98_bios(unsigned ax,unsigned cx);
int pc98_key(void);
int pc98_pending(void);
void pc98_keys_reset(void);
void pc98_keys_poll(void);
int pc98_held(unsigned scan);
int pc98_pressed(unsigned scan);
unsigned long pc98_clock(void);
unsigned long pc98_delta(unsigned long now,unsigned long prev);
int pc98_audio_open(int enabled);
void pc98_audio_stop(void);
void pc98_audio_frame(const Motor *m,unsigned long cs);
const char *pc98_audio_name(void);
unsigned long pc98_audio_writes(void);
int pc98_audio_ok(void);
#endif
