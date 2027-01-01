/* Exercise the production native FM driver without emulating its sound.
   Test the captured output separately with tests/pc98pcm.py. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc98/pc98.h"
#include "pc98/voice.h"

static unsigned base, reg, mask, release[3], tl[3][4], seen[3][4];
static unsigned off_count, on_count, level_changes, release_ops, waiting;
static unsigned long now, rekey, keyoff;
static int check, value;

int pc98_platform(void) { return 1; }
unsigned long pc98_delta(unsigned long a,unsigned long b) { return a-b; }

int inp(unsigned port)
{
    assert(port==base || port==base+2);
    return 0;
}

int outp(unsigned port,int v)
{
    unsigned ch,k;
    if(port==base) {reg=(unsigned)v;return v;}
    assert(port==base+2 && reg>=0x28 && reg<256 && v>=0 && v<256);
    ch=reg&3;
    k=(reg>>2)&3;
    if(reg==0x28) {
        ch=(unsigned)v&3;
        assert(ch<3);
        if(v&0xf0) {
            assert(v==(int)(0xf0|ch));
            assert(release[ch]==15 && !(mask&(1U<<ch)));
            if(check) {
                assert(waiting==ch+1 && now-keyoff>=2);
                waiting=0;
            }
            mask|=1U<<ch;
            ++on_count;
            rekey=now;
        } else if(mask&(1U<<ch)) {
            if(check) {
                assert(!waiting && mask==7 && now-rekey>=6);
                assert(ch==off_count%3);
                waiting=ch+1;
                keyoff=now;
            }
            mask&=~(1U<<ch);
            ++off_count;
        }
    } else if((reg&0xf0)==0x80) {
        assert(ch<3 && (v&15)==15);
        release[ch]|=1U<<k;
        ++release_ops;
    } else if((reg&0xf0)==0x40) {
        assert(ch<3);
        if(check) {
            assert(seen[ch][k] && abs(v-(int)tl[ch][k])<=2);
            ++level_changes;
        }
        tl[ch][k]=(unsigned)v;
        seen[ch][k]=1;
    }
    return v;
}

/* Hold all banks active even during large gain swings. This isolates
   refresh from actual new notes, shifts and intentional exhaust events. */
void pc98_voice(FXOPNFrame *f,const Motor *m)
{
    unsigned i;
    assert(m->state==RUN && !m->muted);
    f->cue=1;
    f->noise=1;
    for(i=0;i<3;i++) {
        f->hz[i]=100+50*i;
        f->loss[i]=(unsigned char)value;
    }
}

int main(int argc,char **argv)
{
    Motor m;
    unsigned i;
    unsigned long n;
    assert(argc==2);
    base=(unsigned)strtol(argv[1],NULL,16);
    assert(base==0x188 || base==0x88);
    memset(&m,0,sizeof m);
    m.state=RUN;
    assert(pc98_audio_open(base==0x188?1:2));
    pc98_audio_frame(&m,0);
    assert(mask==7 && on_count==3 && release_ops==12);
    check=1;
    value=14;
    for(i=1;i<=6;i++) pc98_audio_frame(&m,++now);
    assert(mask==6 && waiting==1 && keyoff==6);
    pc98_audio_frame(&m,++now);
    assert(mask==6);
    pc98_audio_frame(&m,++now);
    assert(mask==7 && !waiting && rekey==8);
    /* A missed repaint must never turn into a burst of stale attacks. */
    for(i=0;i<600;i++) {
        now+=i%17 ? 1 : 13;
        value=(i/30)&1 ? 0 : 14;
        pc98_audio_frame(&m,now);
        assert(mask==7 || mask==6 || mask==5 || mask==3);
    }
    assert(off_count>60 && level_changes>500 && release_ops==12);
    for(i=0;i<15 && !waiting;i++) pc98_audio_frame(&m,++now);
    assert(waiting);
    check=0;
    m.muted=1;
    pc98_audio_frame(&m,++now);
    assert(!mask);
    n=pc98_audio_writes();
    for(i=0;i<20;i++) pc98_audio_frame(&m,++now);
    assert(pc98_audio_writes()==n);
    m.muted=0;
    pc98_audio_frame(&m,++now);
    assert(mask==7 && release_ops==12);
    m.state=OFF;
    pc98_audio_frame(&m,++now);
    assert(!mask && pc98_audio_ok());
    pc98_audio_stop();
    printf("26K %03Xh passed: %u rekeys/starts, %u slew checks, RR=15, no SSG writes.\n",
           base,on_count,level_changes);
    return 0;
}
