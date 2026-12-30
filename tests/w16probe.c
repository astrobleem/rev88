/* Test-only, silent W16SFX DLL for an isolated ELKS directory.
   Build from the project root in the Open Watcom environment, with
   $WATCOM/h and $WATCOM/h/win in INCLUDE and build/ already created.
   SET_ROUTE is 1 (PSG), 2 (AdLib), 3 (speaker) or 4 (PC-98 26K).

   wcc -bt=windows -0 -mm -bd -zW -s -os -zq -wx -we -dSET_ROUTE=1 \
     -fo=build/w16probe.obj tests/w16probe.c
   wlink system windows dll name build/w16sfx.dll \
     file build/w16probe.obj,"$WATCOM/lib286/win/libentry.obj" \
     option heapsize=256,packcode=0,quiet segment type code moveable \
     libpath "$WATCOM/lib286:$WATCOM/lib286/win"

   Copy the test DLL and the W16 executable to an empty guest directory.
   w16 -L w16sfx.dll revw16.exe
   Press F, M, M, Esc with a short pause between keys. SFXTEST.TXT
   is replaced on release. Expect active and changed frames, two or
   more mutes, invalid=0, last=0 and released=1. Gap counts refer
   to consecutive active packets, excluding intentional silence.
   This DLL makes no sound hardware calls. */
#include <windows.h>
#ifndef SET_ROUTE
#define SET_ROUTE 1
#endif
#if SET_ROUTE < 1 || SET_ROUTE > 4
#error SET_ROUTE must be 1, 2, 3 or 4
#endif

typedef struct {
    WORD cue, retrigger, ticks, reg[8];
} Packet;
typedef char check_size[sizeof(Packet)==22 ? 1 : -1];

static WORD owned, active, silent, changed, attacks, mutes, invalid, last;
static WORD prior[8], prev_ms, gap_max, gap_60;
static DWORD start;
static char report[224];

int FAR PASCAL LibMain(HINSTANCE i, WORD data, WORD heap, LPSTR cmd)
{
    (void)i; (void)data; (void)heap; (void)cmd;
    return 1;
}

WORD FAR PASCAL __export Acquire(void)
{
    if (owned) return 0;
    owned=1;
    active=silent=changed=attacks=mutes=invalid=last=0;
    gap_max=gap_60=0;
    start=GetTickCount();
    return SET_ROUTE;
}

WORD FAR PASCAL __export Frame(const Packet FAR *p)
{
    unsigned i, diff=0;
    if (!owned || !p || p->cue>7 || p->retrigger>1 ||
        !p->ticks || p->ticks>6) goto bad;
    for (i=0;i<8;i++) {
        WORD v=p->reg[i];
        if (i&1) {
            if (v>15 || (!p->cue && v!=15)) goto bad;
        } else if (v!=0xffff && v>(i==6 ? 7 : 1023)) goto bad;
        if (prior[i]!=v) diff=1;
        prior[i]=v;
    }
    if (p->cue) {
        WORD now=(WORD)GetTickCount();
        if (last) {
            WORD gap=now-prev_ms;
            if (gap>gap_max) gap_max=gap;
            if (gap>=60) gap_60++;
        }
        prev_ms=now;
        active++;
        if (diff) changed++;
        if (p->retrigger) attacks++;
    } else {
        if (last) mutes++;
        silent++;
    }
    last=p->cue;
    return 1;
bad:
    invalid++;
    return 0;
}

void FAR PASCAL __export Release(void)
{
    HFILE fd;
    int n;
    if (!owned) return;
    owned=0;
    n=wsprintf(report,
        "route=%u ms=%lu active=%u silent=%u changed=%u attacks=%u "
        "mutes=%u max_gap_ms=%u gaps_ge_60ms=%u invalid=%u last=%u released=1\r\n",
        SET_ROUTE,GetTickCount()-start,active,silent,changed,attacks,
        mutes,gap_max,gap_60,invalid,last);
    fd=_lcreat(".\\SFXTEST.TXT",0);
    if (fd!=HFILE_ERROR) {
        _lwrite(fd,report,n);
        _lclose(fd);
    }
}

int FAR PASCAL __export WEP(int reason)
{
    (void)reason;
    return 1;
}
