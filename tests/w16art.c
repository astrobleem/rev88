/* Exercise resource ownership with room for exactly one art bank. */
#include <assert.h>
#include <stdio.h>
#include <windows.h>
#include "../w16/art.h"
#include "artsizes.h"
#include "panel.h"

static unsigned char data[ART_SIZE];
static int loaded,locked,requests,failure,reject;
enum { MISSING=1, NO_SPACE, SHORT_READ, NO_LOCK };

static int fail(int step,int resource)
{
    return step==failure && (!reject || reject==resource);
}

HRSRC FindResource(void *module,int name,int type)
{
    assert(!module && !loaded && !locked && !art_data);
    assert(type==RT_RCDATA && (name==1 || name==2));
    ++requests;
    return fail(MISSING,name) ? 0 : name;
}

HGLOBAL LoadResource(void *module,HRSRC id)
{
    FILE *fp;
    assert(!module && !loaded && !locked && (id==1 || id==2));
    if (fail(NO_SPACE,id)) return NULL;
    fp=fopen(id==1 ? "panel.bin" : "wheel.bin","rb");
    assert(fp && fread(data,1,sizeof(data),fp)==sizeof(data));
    assert(fgetc(fp)==EOF && !ferror(fp) && !fclose(fp));
    loaded=id;
    return data;
}

DWORD GlobalSize(HGLOBAL h)
{
    assert(loaded && h==data && !locked);
    return fail(SHORT_READ,loaded) ? ART_SIZE-1 : ART_SIZE;
}

void *LockResource(HGLOBAL h)
{
    assert(h==data && loaded && !locked);
    if (fail(NO_LOCK,loaded)) return NULL;
    locked=1;
    return data;
}

void GlobalUnlock(HGLOBAL h)
{
    assert(h==data && locked);
    locked=0;
}

void FreeResource(HGLOBAL h)
{
    assert(h==data && loaded && !locked);
    loaded=0;
}

int main(void)
{
    unsigned i;
    for (failure=MISSING;failure<=NO_LOCK;failure++) {
        assert(!art_select(0) && !art_data && !loaded);
    }
    failure=0;
    requests=0;
    assert(art_select(0) && art_select(0) && loaded==1 && requests==1);
    assert(zone_index[45]==sizeof(zones)/sizeof(zones[0]));
    for (i=0;i<zone_index[45];i++)
        assert(zones[i].pos<32768U && zones[i].before!=zones[i].after);
    for (i=0;i<20;i++) {
        int next=(i+1)&1;
        assert(art_select(next) && art_data && loaded==next+1 && locked);
    }
    reject=2;
    for (failure=MISSING;failure<=NO_LOCK;failure++) {
        assert(!art_select(1) && art_data && loaded==1 && locked);
    }
    failure=0;
    assert(art_select(1));
    failure=NO_SPACE;
    reject=1;
    assert(!art_select(0) && art_data && loaded==2 && locked);
    reject=0;
    assert(!art_select(0) && !art_data && !loaded && !locked);
    failure=0;
    assert(art_select(0));
    art_close();
    art_close();
    assert(!art_data && !loaded && !locked);
    puts("W16 art swap, recovery, ownership and redline patch checks passed.");
    return 0;
}
