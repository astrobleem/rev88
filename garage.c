/* Shared foreground UI. The dashboard pauses while the garage is open. */
#ifdef REV_W16
#include "w16/front.h"
#define keystroke window_key
#else
#ifdef REV_PC98
#include "pc98/pc98.h"
#else
#include <bios.h>
#endif
#include <dos.h>
#endif
#include <string.h>
#include "builds.h"
#ifdef PC_GRAPHICS
#include "pcgfx.h"
#endif

enum { DIM = 8, GREEN = 10, CYAN, RED, GOLD = 14, WHITE };
static Build slots[SLOT_COUNT];
static int state[SLOT_COUNT];
static const char blank[] = "                                                ";
static const char rule[]  = "----------------------------------------------";

#ifndef REV_W16
static int __far disk_error(unsigned device, unsigned code, unsigned __far *header)
{
    (void)device;
    (void)code;
    (void)header;
    return _HARDERR_FAIL;
}

static int keystroke(void)
{
    int c;
#ifdef PC_GRAPHICS
    ga_flush();
#endif
#ifdef REV_PC98
    c=pc98_key();
#else
    c = _bios_keybrd(_KEYBRD_READ) & 255;
#endif
    if (c >= 'a' && c <= 'z') c -= 'a'-'A';
    return c;
}
#endif

static void number(int right, int y, int value, int color)
{
    char s[6];
    char *p = s + 5;
    *p = 0;
    do {
        *--p = (char)('0' + value%10);
        value /= 10;
    } while (value);
    garage_text(right - (s + 5 - p), y, p, color);
}

static void spec(int line, Motor *m, const char *name, int color)
{
    static const char *const intake[] = {"N/A", "TRB", "S/C"};
    char time[6];
    motor_measure(m);
    garage_text(2,line,name,color);
    garage_text(18,line,intake[m->induction],m->induction ? WHITE : 7);
    if (m->mass) number(26,line,m->mass,7);
    else garage_text(22,line,"DYNO",7);
    number(31,line,m->peak_hp,CYAN);
    number(36,line,m->peak_nm,GOLD);
    track_time(m->best,time);
    garage_text(37,line,time,m->best ? GREEN : DIM);
    track_time(m->q_best,time);
    garage_text(43,line,time,m->q_best ? GREEN : DIM);
}

static void list(Motor *m, int action, int factory_page)
{
    int i;
    const char *title = action == SAVE_BUILD ? "SAVE BUILD" :
                        action == LOAD_BUILD ? "MY BUILDS" :
                        factory_page ? "FACTORY 2/2" : "FACTORY 1/2";
    garage_text(0,0,blank,0);
    garage_text(1,0,"REV",WHITE);
    garage_text(4,0,"/88",CYAN);
    garage_text(10,0,title,GOLD);
    garage_text(38,0,"ESC BACK",7);
    garage_text(1,1,rule,3);
    garage_text(2,2,"NAME            AIR   KG   HP   NM  0-60   1/4",7);
    for (i=0; i<SLOT_COUNT; ++i) {
        int line = i+3;
        garage_text(0,line,blank,0);
        number(1,line,i+1,GOLD);
        if (action == FACTORY) {
            factory_build(i+1+factory_page*SLOT_COUNT,&slots[i]);
            state[i] = BUILD_OK;
        } else state[i] = build_read(i+1,&slots[i]);
        if (state[i] == BUILD_OK)
            spec(line,&slots[i].motor,slots[i].name,WHITE);
        else if (state[i] == BUILD_EMPTY) garage_text(2,line,"- EMPTY -",DIM);
        else garage_text(2,line,state[i] == BUILD_BAD ?
                         "INVALID BUILD" : "DISK ERROR",RED);
    }
    garage_text(1,11,rule,3);
    spec(12,m,"ON BENCH",GREEN);
    garage_text(0,14,blank,0);
    garage_text(0,16,blank,0);
    if (action == SAVE_BUILD) {
        garage_text(1,14,"1-8  PICK A SAVE SLOT",CYAN);
        garage_text(1,16,"NAME YOUR BUILD AND PRESS ENTER TO SAVE",7);
    } else {
        garage_text(1,14,"1-8  LOAD BUILD",CYAN);
        garage_text(25,14,action == FACTORY ? "TAB  MY BUILDS" :
                    "TAB  FACTORY BUILDS",GOLD);
        garage_text(1,16,action==FACTORY ?
                    "SPACE PAGE  N/A NATURAL  TRB TURBO  S/C BLOWER" :
                    "N/A NATURAL     TRB TURBO     S/C BLOWER",7);
    }
}

static void error(int code)
{
    const char *s;
    switch (code) {
    case BUILD_EMPTY: s = "EMPTY SLOT - F2 SAVES FROM THE BENCH"; break;
    case BUILD_BAD: s = "INVALID FILE - CHECK DISK OR USE A NEW SLOT"; break;
    case BUILD_CHANGED: s = "SLOT CHANGED - CLOSE AND REOPEN THE MENU"; break;
    case BUILD_BUSY: s = "CHECK TMP OR BAK FILE - USE ANOTHER SLOT"; break;
    default: s = "DISK ERROR - CHECK FREE SPACE AND WRITE TAB"; break;
    }
    garage_text(0,15,blank,0);
    garage_text(1,15,s,RED);
}

/* Enter keeps an existing name, typing starts fresh, Backspace edits.
   Replacing the build always requires a second confirmation. */
static int name_build(int slot, char *name, const Build *old)
{
    int c, replace = old != NULL;
    int n = 0;
    name[0] = 0;
    if (old) {
        strcpy(name,old->name);
        n = strlen(name);
    }
    garage_text(0,14,blank,0);
    garage_text(0,16,blank,0);
    garage_text(1,14,"SLOT",7);
    number(7,14,slot,GOLD);
    garage_text(10,14,"NAME",7);
    garage_text(1,16,"ENTER SAVE     BACKSPACE EDIT     ESC CANCEL",7);
    for (;;) {
        garage_text(16,14,"                 ",0);
        garage_text(16,14,name,replace ? GOLD : CYAN);
        if (!replace && n < NAME_LENGTH) garage_text(16+n,14,"_",WHITE);
        c = keystroke();
        if (c == 27) return 0;
        if (c == 13) {
            while (n && name[n-1] == ' ') name[--n] = 0;
            if (n) break;
            garage_text(1,15,"GIVE YOUR BUILD A NAME",RED);
        } else if (c == 8) {
            replace = 0;
            if (n) name[--n] = 0;
        } else if (build_character(c)) {
            if (replace) n = replace = 0;
            if (!n && c == ' ') continue;
            if (n < NAME_LENGTH) {
                name[n++] = (char)c;
                name[n] = 0;
                garage_text(0,15,blank,0);
            }
        }
    }
    if (old) {
        garage_text(0,16,blank,0);
        garage_text(1,16,"REPLACE THIS BUILD    Y YES    N NO",GOLD);
        do c = keystroke(); while (c != 'Y' && c != 'N' && c != 27);
        if (c != 'Y') return 0;
    }
    return 1;
}

void garage(Motor *m, int action)
{
    int c, i, rc, factory_page=0;
    char notice[32];
    Build saved;
#ifndef REV_W16
    _harderr(disk_error);
#endif
    garage_panel(1);
    list(m,action,factory_page);
    notice[0] = 0;
    for (;;) {
        c = keystroke();
        if (c == 27) break;
        if (c==' ' && action==FACTORY) {
            factory_page=(factory_page+1)%(FACTORY_COUNT/SLOT_COUNT);
            garage_text(0,15,blank,0);
            list(m,action,factory_page);
            continue;
        }
        if (c == 9 && action != SAVE_BUILD) {
            action = action == LOAD_BUILD ? FACTORY : LOAD_BUILD;
            garage_text(0,15,blank,0);
            list(m,action,factory_page);
            continue;
        }
        if (c < '1' || c > '0'+SLOT_COUNT) continue;
        i = c - '1';
        rc = state[i];
        if (action == SAVE_BUILD && (rc == BUILD_EMPTY || rc == BUILD_OK)) {
            Build *old = rc == BUILD_OK ? &slots[i] : NULL;
            saved.motor = *m;
            garage_text(0,15,blank,0);
            if (!name_build(i+1,saved.name,old)) break;
            rc = build_write(i+1,&saved,old);
            if (rc == BUILD_OK) {
                strcpy(notice,"SAVED  ");
                strcat(notice,saved.name);
                break;
            }
            list(m,action,factory_page);
        } else if (rc == BUILD_OK) {
            int muted = m->muted, mix = m->mix, metric = m->metric;
            int card=m->card, page=m->page;
            *m = slots[i].motor;
            m->muted = muted;
            m->metric = metric;
            m->card = card;
            /* Old 0-60 records used unlimited grip. Keep the old time
               for comparison without making it the target on new tires. */
            if (m->grip==LEGACY_GRIP) {
                m->grip=STREET;
                if (m->mass) {
                    m->last=m->best;
                    m->best=0;
                }
            }
            m->page = page;
            if (action == FACTORY) m->mix = mix;
            strcpy(notice,"LOADED  ");
            strcat(notice,slots[i].name);
            break;
        }
        error(rc);
    }
    garage_panel(0);
    if (*notice) garage_notice(notice);
}
