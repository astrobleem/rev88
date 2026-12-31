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
#define RETRY_MS 1000UL
#define RETRY_COUNT 3
static unsigned long retry_at;
static unsigned retry_left;
static int retry_started;
static void try_open(void);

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
    retry_started=0;
}

static void submit(void)
{
    if (!stream_valid(&frame) || !send_frame(&frame)) unbind();
}

void audio_update(const Motor *m,unsigned long now)
{
    /* An installed broker may be briefly busy at startup or lose its
       stream. Retry only a few times, never spin or probe an absent
       module forever. Missed timer callbacks cannot accumulate attempts. */
    if(!backend && retry_left) {
        if(!retry_started) { retry_at=now;retry_started=1; }
        else if(now-retry_at>=RETRY_MS) {
            --retry_left;retry_at=now;
            try_open();
        }
    }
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
    retry_left=0;
}

static void try_open(void)
{
    HMODULE module;
    AcquireProc acquire;
    module=GetModuleHandle("W16SFX");
    if (!module) {retry_left=0;return;}
    acquire=(AcquireProc)GetProcAddress(module,"Acquire");
    send_frame=(FrameProc)GetProcAddress(module,"Frame");
    release=(ReleaseProc)GetProcAddress(module,"Release");
    if (!acquire || !send_frame || !release) {retry_left=0;return;}
    backend=acquire();
    if (!backend || backend>PC98_26K) {
        unbind();
        return;
    }
    stream_start();
    audio_silence();
}

void audio_open(void)
{
    if(backend)return; /* O allows another bounded attempt window. */
    retry_left=RETRY_COUNT;retry_started=0;
    try_open();
}
