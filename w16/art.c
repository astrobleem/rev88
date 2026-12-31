/* Keep only the active view's graphics bank and one bounded streamed
   wheel asset alongside it; neither bank is padded to the other size.
   Bind to the actual Win16 module so genuine Windows 3.0 locks work. */
#include <windows.h>
#include "art.h"
#include "artsizes.h"

const unsigned char __far *art_data;
static HGLOBAL handle;
static int current;
static HINSTANCE module;
static HGLOBAL temp;
static const unsigned char __far *temp_data;
int art_failed;

void art_bind(unsigned instance) { module=(HINSTANCE)instance; }
void art_drop(void)
{
    if(temp){if(temp_data)UnlockResource(temp);FreeResource(temp);}
    temp=NULL;temp_data=NULL;
}
const unsigned char __far *art_get(unsigned id,unsigned size)
{
    HRSRC info;
    art_drop();
    info=FindResource(module,MAKEINTRESOURCE(id),RT_RCDATA);
    if(info)temp=LoadResource(module,info);
    if(temp)temp_data=(const unsigned char __far *)LockResource(temp);
    if(!temp_data||GlobalSize(temp)<size){art_drop();art_failed=1;}
    return temp_data;
}
void art_close(void)
{
    art_drop();
    if (handle) {
        if (art_data) UnlockResource(handle);
        FreeResource(handle);
        handle=NULL;
        art_data=NULL;
    }
}

static int load(int camera)
{
    HRSRC info=FindResource(module,MAKEINTRESOURCE(1+camera),RT_RCDATA);
    if (!info) return 0;
    handle=LoadResource(module,info);
    if (!handle) return 0;
    /* Windows 3.0 loads resources lazily. Query size only after lock. */
    art_data=(const unsigned char __far *)LockResource(handle);
    if(!art_data||GlobalSize(handle)<(camera?ART_WHEEL_SIZE:ART_BENCH_SIZE)) {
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
    art_failed=0;
    if (load(camera)) return 1;
    /* Try to restore the previous view. The caller exits if both fail. */
    if (had_bank) load(current);
    return 0;
}
