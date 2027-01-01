/* Run in 16-bit DOS. Exercise the actual queue and 16-bit counters with
   a simulated DSP completion inside either mix. No card is opened. */
#include <assert.h>
#include <stdio.h>
#include "../sb.c"

static unsigned char ring[PCM_BYTES];
static unsigned calls,advance[2];

void PCM_FAR mix_block(unsigned char PCM_FAR *dst,
                       const unsigned char PCM_FAR *fx,const unsigned *starts)
{
    (void)fx;
    (void)starts;
    assert(calls<2);
    assert(dst==scratch);
    _fmemset(dst,1+calls,PCM_BLOCK/2);
    completed+=advance[calls];   /* IRQ midway through synthesis */
    _fmemset(dst+PCM_BLOCK/2,1+calls,PCM_BLOCK/2);
    ++calls;
}

void PCM_FAR mix_reset(void) { assert(0); }
void PCM_FAR mix_controls(const Motor *m,int hz)
{
    (void)m;
    (void)hz;
    assert(0);
}

static void run(unsigned read,unsigned write,unsigned first,unsigned second)
{
    memset(ring,0x80,sizeof(ring));
    stream=ring;
    completed=origin+read;
    writer=write;
    calls=underruns=0;
    advance[0]=first;
    advance[1]=second;
    fill_stream();
}

/* Check all bytes, including the two protected slots and stale targets.
   PCM_BLOCKS is a sentinel for a render that must leave no trace. */
static void check(unsigned first,unsigned second,unsigned next,unsigned drops)
{
    unsigned i;
    for (i=0;i<PCM_BYTES;i++) {
        unsigned slot=i/PCM_BLOCK;
        assert(ring[i]==(slot==first ? 1 : slot==second ? 2 : 0x80));
    }
    assert(writer==next && underruns==drops);
}

int main(void)
{
    origin=0;
    run(0,3,0,0);                /* initial silence and two queued blocks */
    check(3,4,5,0);
    run(0,5,0,0);
    assert(!calls);
    check(PCM_BLOCKS,PCM_BLOCKS,5,0);
    run(0,3,1,1);                /* both renders still safe */
    check(3,4,5,0);
    run(0,3,3,0);                /* first target becomes active */
    check(PCM_BLOCKS,5,6,2);
    run(0,3,0,4);                /* second target becomes active */
    check(3,PCM_BLOCKS,6,2);
    run(0,3,2,0);                /* next block is also protected */
    check(PCM_BLOCKS,4,5,1);
    run(0,3,4,3);                /* both missed, do not render forever */
    assert(calls==2);
    check(PCM_BLOCKS,PCM_BLOCKS,9,6);
    run(12,3,0,0);               /* more than a whole ring behind */
    check(6,7,16,11);
    run(65532U,65535U,1,1);      /* writer wraps, slots 7 and 0 */
    check(7,0,1,0);
    run(65534U,1,3,0);           /* reader wraps during the first render */
    check(PCM_BLOCKS,3,4,2);
    origin=65534U;               /* garage restart, cumulative IRQ wraps */
    run(0,3,0,4);
    check(3,PCM_BLOCKS,6,2);
    puts("DMA playback race and wrap checks passed.");
    return 0;
}
