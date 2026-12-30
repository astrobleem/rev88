/* W16 keeps native file code resident once a game checks its preferences.
   Keep only the current view's graphics bank alongside it. Both RCDATA
   resources live in the EXE. No per-frame disk traffic. */
#include <windows.h>
#include "art.h"
#include "artsizes.h"

const unsigned char __far *art_data;
static HGLOBAL handle;
static int current;

void art_close(void)
{
    if (handle) {
        if (art_data) UnlockResource(handle);
        FreeResource(handle);
        handle=NULL;
        art_data=NULL;
    }
}

static int load(int camera)
{
    HRSRC info=FindResource(NULL,MAKEINTRESOURCE(1+camera),RT_RCDATA);
    if (!info) return 0;
    handle=LoadResource(NULL,info);
    if (!handle) return 0;
    if (GlobalSize(handle)>=ART_SIZE)
        art_data=(const unsigned char __far *)LockResource(handle);
    if (!art_data) {
        art_close();
        return 0;
    }
    current=camera;
    return 1;
}

int art_select(int camera)
{
    int had_bank=art_data!=NULL;
    if (had_bank && current==camera) return 1;
    art_close();
    if (load(camera)) return 1;
    /* Try to restore the previous view. The caller exits if both fail. */
    if (had_bank) load(current);
    return 0;
}
