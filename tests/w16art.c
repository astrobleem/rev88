/* Exercise resource ownership with room for exactly one art bank. */
#include <assert.h>
#include <stdio.h>
#include <windows.h>
#include "../w16/art.h"
#include "artsizes.h"
#include "panel.h"
#include "streamids.h"

static unsigned char data[ART_SIZE];
static unsigned char stream[6000];
static int loaded,locked,requests,failure,reject,stream_loaded,stream_locked;
static unsigned stream_size;
enum { MISSING=1, NO_SPACE, SHORT_READ, NO_LOCK };

static int fail(int step,int resource)
{
    return step==failure && (!reject || reject==resource);
}

HRSRC FindResource(HINSTANCE module,int name,int type)
{
    assert(module==0x1234 && type==RT_RCDATA);
    if(name<=2)assert(!loaded && !locked && !art_data && !stream_loaded);
    else assert(loaded==2 && locked && art_data && !stream_loaded);
    ++requests;
    return fail(MISSING,name) ? 0 : name;
}
HGLOBAL LoadResource(HINSTANCE module,HRSRC id)
{
    FILE *fp;unsigned size;char path[32];
    assert(module==0x1234);
    if(fail(NO_SPACE,id))return NULL;
    if(id>2){
        assert(loaded==2 && locked && !stream_loaded && !stream_locked);
        sprintf(path,"ART%d.BIN",id);fp=fopen(path,"rb");assert(fp);
        stream_size=(unsigned)fread(stream,1,sizeof(stream),fp);
        assert(fgetc(fp)==EOF && !ferror(fp) && !fclose(fp));
        stream_loaded=id;return stream;
    }
    assert(!loaded && !locked && (id==1 || id==2));
    size=id==1?ART_BENCH_SIZE:ART_WHEEL_SIZE;
    fp=fopen(id==1 ? "panel.bin" : "wheel.bin","rb");
    assert(fp && fread(data,1,size,fp)==size);
    assert(fgetc(fp)==EOF && !ferror(fp) && !fclose(fp));
    loaded=id;
    return data;
}
DWORD GlobalSize(HGLOBAL h)
{
    if(h==stream){assert(stream_loaded && stream_locked);return stream_size-(fail(SHORT_READ,stream_loaded)?1:0);}
    assert(loaded && h==data && locked);
    return (loaded==1 ? ART_BENCH_SIZE : ART_WHEEL_SIZE) - (fail(SHORT_READ,loaded) ? 1 : 0);
}
void *LockResource(HGLOBAL h)
{
    if(h==stream){assert(stream_loaded&&!stream_locked);if(fail(NO_LOCK,stream_loaded))return NULL;stream_locked=1;return stream;}
    assert(h==data && loaded && !locked);
    if (fail(NO_LOCK,loaded)) return NULL;
    locked=1;
    return data;
}
void GlobalUnlock(HGLOBAL h)
{
    if(h==stream){assert(stream_loaded&&stream_locked);stream_locked=0;return;}
    assert(h==data && locked);
    locked=0;
}
void FreeResource(HGLOBAL h)
{
    if(h==stream){assert(stream_loaded&&!stream_locked);stream_loaded=0;return;}
    assert(h==data && loaded && !locked);
    loaded=0;
}
int main(void)
{
    unsigned i;
    art_bind(0x1234);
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
    assert(art_get(A_PIPE_TOP,N_PIPE_TOP)==stream && stream_locked && loaded==2);
    assert(art_get(A_TREAD_FRAMES0,N_TREAD_FRAMES0)==stream && stream_locked);
    art_drop();assert(!stream_loaded && !stream_locked && loaded==2);
    reject=A_PIPE_TOP;
    for(failure=MISSING;failure<=NO_LOCK;failure++){
        assert(!art_get(A_PIPE_TOP,N_PIPE_TOP)&&art_failed&&!stream_loaded&&!stream_locked&&loaded==2);
    }
    failure=0;reject=0;
    assert(art_get(A_PIPE_TOP,N_PIPE_TOP)==stream);
    art_drop();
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
