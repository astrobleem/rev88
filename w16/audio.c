/* Optional W16SFX broker as used by astrobleem/wonderland-pinball.
   The broker owns the hardware. No DOS port writes, timer or IRQ hooks. */
#include <windows.h>
#include "audio.h"
#include "frame.h"

typedef WORD (FAR PASCAL *AcquireProc)(void);
typedef WORD (FAR PASCAL *FrameProc)(const SoundFrame FAR *);
typedef void (FAR PASCAL *ReleaseProc)(void);

static WORD backend;
static FrameProc send_frame;
static ReleaseProc release;
static SoundFrame frame;

const char *audio_name(void)
{
    switch (backend) {
    case TANDY: return "TANDY PSG";
    case ADLIB: return "ADLIB FM";
    case SPEAKER: return "SPEAKER";
    case PC98_26K: return "PC98 26K";
    default: return "NO AUDIO";
    }
}

static void unbind(void)
{
    if (backend) release();
    backend=NONE;
    send_frame=0;
    release=0;
}

static void submit(void)
{
    if (!stream_valid(&frame) || !send_frame(&frame)) unbind();
}

void audio_update(const Motor *m,unsigned long now)
{
    if (backend && stream_sample(&frame,backend,m,now)) submit();
}

void audio_silence(void)
{
    if (!backend) return;
    stream_mute(&frame);
    submit();
}

void audio_close(void)
{
    audio_silence();
    unbind();
}

void audio_open(void)
{
    HMODULE module;
    AcquireProc acquire;
    if (backend) return;  /* O retries a missing route, never steals a lease. */
    module=GetModuleHandle("W16SFX");
    if (!module) return;
    acquire=(AcquireProc)GetProcAddress(module,"Acquire");
    send_frame=(FrameProc)GetProcAddress(module,"Frame");
    release=(ReleaseProc)GetProcAddress(module,"Release");
    if (acquire && send_frame && release) backend=acquire();
    if (!backend || backend>PC98_26K) {
        unbind();
        return;
    }
    stream_start();
    audio_silence();
}
