/* Win16 front end for W16 on ELKS. USER owns the clock and keyboard.
   The simulation continues to use its original fixed 60 Hz steps. */
#include <windows.h>
#include <string.h>
#include "front.h"
#include "art.h"
#include "display.h"
#include "storage.h"
#include "audio.h"

static Motor live;
static DWORD last;
static unsigned fraction, notice;
static int pipe_view, pressed, in_garage, paused, closing, ready;
static unsigned char down[256];
static int startup_metric, startup_muted;

int window_camera(void) { return pipe_view; }
const char *window_output(void) { return audio_name(); }

static void reset_input(void)
{
    memset(down,0,sizeof(down));
    pressed=0;
    last=GetTickCount();
    fraction=0;
}

/* Keep painting exposures in the shared slot/name dialogs. The clock
   stays stopped. Only the outer loop closes the window and frees pixels. */
int window_key(void)
{
    MSG msg;
    window_flush();
    for (;;) {
        if (closing) return 27;
        if (!GetMessage(&msg,NULL,0,0)) {
            closing=1;
            PostQuitMessage(msg.wParam);
            return 27;
        }
        if (msg.message==WM_KEYDOWN) {
            int c=msg.wParam;
            if (c==0xbd || c==VK_SUBTRACT) return '-';
            if (c==0xbb || c==VK_ADD) return '+';
            if (c==0xbe || c==VK_DECIMAL) return '.';
            if (c==VK_ESCAPE || c==VK_TAB || c==VK_BACK || c==VK_RETURN ||
                c==' ' || (c>='0' && c<='9') || (c>='A' && c<='Z')) return c;
        } else DispatchMessage(&msg);
    }
}

static int select_view(HWND w,int camera)
{
    if (camera==pipe_view) return 1;
    if (!camera) display_leave_camera();
    if (!art_select(camera)) {
        if (!art_data) {
            closing=1;
            PostMessage(w,WM_CLOSE,0,0);
        } else if (!pipe_view) {
            garage_notice("F7 ART UNAVAILABLE");
            notice=120;
        } else window_mark(0,0,320,200);
        return 0;
    }
    pipe_view=camera;
    return 1;
}

static void show_garage(HWND w,int action)
{
    int was_camera=pipe_view;
    if (!select_view(w,0)) return;
    in_garage=1;
    audio_silence();
    if (notice) garage_notice(NULL);
    if (was_camera) {
        motor_measure(&live);
        panel_draw(&live);
    }
    garage(&live,action);
    in_garage=0;
    if (closing) {
        PostMessage(w,WM_CLOSE,0,0);
        return;
    }
    notice=120;
    reset_input();
    motor_measure(&live);
    panel_draw(&live);
    window_flush();
}

static void key_down(HWND w,unsigned key)
{
    int first;
    if (key>255) return;
    first=!down[key];
    down[key]=1;
    if ((key>='0' && key<='9') || key==VK_TAB || key=='V' || key=='Z' ||
        key=='X' || key==0xbd || key==VK_SUBTRACT || key==0xbb || key==VK_ADD) {
        if (!select_view(w,0)) return;
    }
    if (key>='0' && key<='9') motor_tune(&live,key=='0' ? 9 : key-'1');
    else switch (key) {
    case 0xbd: case VK_SUBTRACT: motor_tune(&live,10); break;
    case 0xbb: case VK_ADD: motor_tune(&live,11); break;
    case 'Z': motor_tune(&live,12); break;
    case 'X': motor_tune(&live,13); break;
    case 'W': case VK_UP: pressed|=GAS; break;
    case 'S': case VK_DOWN: pressed|=BRAKE; break;
    case VK_SPACE: pressed|=CLUTCH; break;
    default:
        if (!first) return;
        switch (key) {
        case VK_ESCAPE: PostMessage(w,WM_CLOSE,0,0); break;
        case VK_F2: show_garage(w,SAVE_BUILD); break;
        case VK_F3: show_garage(w,LOAD_BUILD); break;
        case VK_F4: show_garage(w,FACTORY); break;
        case 'O': audio_open(); break;
        case 'U': live.metric^=1; break;
        case VK_TAB: live.page=(live.page+1)%3; break;
        case 'V': live.page=live.page==VEHICLE ? 0 : VEHICLE; break;
        case 'T': motor_stage(&live); break;
        case VK_F7:
            if (notice) garage_notice(NULL);
            notice=0;
            select_view(w,!pipe_view);
            break;
        case 'G': motor_grip(&live,live.grip==TRACTION ? STREET : TRACTION); break;
        case 'I': motor_tune(&live,14); break;
        case 'H': if (select_view(w,0)) motor_config_next(&live); break;
        case 'F': pressed|=HOLD; break;
        case 'L': pressed|=HARD_SOFT; break;
        case 'B': pressed|=POPS; break;
        case 'Q': case VK_LEFT: pressed|=SHIFT_DN; break;
        case 'E': case VK_RIGHT: pressed|=SHIFT_UP; break;
        case VK_RETURN: pressed|=IGNITE; break;
        case 'C': pressed|=SWAP; break;
        case 'M':
            live.muted^=1;
            if (live.muted) audio_silence();
            break;
        case 'R': pressed|=RESET; break;
        case 'N': pressed|=NEUTRAL; break;
        }
    }
}

/* Drawing can consume multiple host timer periods on 8088. Refresh only
   while a bounded tile of actual rendering has completed. Do not advance
   physics twice, replay missed frames, or extend the native watchdog. */
unsigned long window_audio_progress(void)
{
    DWORD now=GetTickCount();
    if (ready && !paused && !in_garage && !closing)
        audio_update(&live,now);
    return now;
}

static void advance(void)
{
    DWORD now=GetTickCount(), ms=now-last;
    int held=0;
    last=now;
    /* Bound catch-up after a long repaint or host stall. */
    if (ms>250) ms=250;
    fraction+=(unsigned)ms*60;
    if (fraction<1000) return;
    if (down['W'] || down[VK_UP]) held|=GAS;
    if (down['S'] || down[VK_DOWN]) held|=BRAKE;
    if (down[VK_SPACE]) held|=CLUTCH;
    do {
        fraction-=1000;
        motor_step(&live,held|pressed);
        pressed=0;
        if (notice && !--notice) garage_notice(NULL);
    } while (fraction>=1000);
    audio_update(&live,now);
    if (pipe_view) {
        if (!display_pending()) pipe_draw(&live);
    }
    else {
        motor_measure(&live);
        panel_draw(&live);
    }
    window_flush();
}

LONG FAR PASCAL __export WndProc(HWND w,UINT msg,WPARAM wp,LPARAM lp)
{
    PAINTSTRUCT paint;
    switch (msg) {
    case WM_CREATE:
        if (!display_open(w,GetSystemMetrics(SM_CXSCREEN),
                         GetSystemMetrics(SM_CYSCREEN)) ||
            !panel_open(0) || !SetTimer(w,1,25,NULL)) {
            display_close();
            return -1L;
        }
        motor_init(&live);
        audio_open();
        prefs_read(&live.metric,&live.muted);
        startup_metric=live.metric;
        startup_muted=live.muted;
        motor_measure(&live);
        panel_draw(&live);
        ready=1;
        reset_input();
        return 0;
    case WM_ERASEBKGND: return 1L;
    case WM_PAINT:
        BeginPaint(w,&paint);
        if (ready) {
            window_mark(0,0,320,200);
            display_paint(paint.hdc);
        }
        EndPaint(w,&paint);
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp)==HTCLIENT) { SetCursor(NULL); return 1L; }
        break;
    case WM_KEYDOWN:
        if (ready && !paused && !in_garage) key_down(w,wp);
        return 0;
    case WM_KEYUP:
        if (wp<256) down[wp]=0;
        return 0;
    case WM_KILLFOCUS:
        paused=1;
        audio_silence();
        reset_input();
        return 0;
    case WM_SETFOCUS:
        reset_input();
        paused=0;
        return 0;
    case WM_TIMER:
        if (ready && !paused && !in_garage && !closing) {
            advance();
#ifdef REV_ART_STREAM
            if(pipe_view==1 && art_failed && select_view(w,0)) { garage_notice("F7 ART UNAVAILABLE");notice=120;panel_draw(&live);window_flush(); }
#endif
        }
        return 0;
    case WM_CLOSE:
        if (in_garage) { closing=1; return 0; }
        break;
    case WM_ENDSESSION:
        if (wp) audio_close();
        return 0;
    case WM_DESTROY:
        ready=0;
        KillTimer(w,1);
        audio_close();
        display_close();
        art_close();
        if (startup_metric!=live.metric || startup_muted!=live.muted)
            prefs_write(live.metric,live.muted);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(w,msg,wp,lp);
}

int PASCAL WinMain(HINSTANCE instance,HINSTANCE previous,LPSTR cmd,int show)
{
    WNDCLASS wc;
    HWND w;
    MSG msg;
    int width=GetSystemMetrics(SM_CXSCREEN), height=GetSystemMetrics(SM_CYSCREEN);
    (void)cmd;
    if (previous || width<320 || height<200) return 1;
    memset(&wc,0,sizeof(wc));
    wc.lpfnWndProc=WndProc;
    wc.hInstance=instance;
    wc.hbrBackground=GetStockObject(BLACK_BRUSH);
    wc.lpszClassName="REV88";
    if (!RegisterClass(&wc)) return 2;
    art_bind((unsigned)instance);
    if (!art_select(0)) return 4;
    w=CreateWindow("REV88","REV/88",WS_POPUP,0,0,width,height,NULL,NULL,instance,NULL);
    if (!w) { art_close(); return 3; }
    ShowWindow(w,show);
    while (GetMessage(&msg,NULL,0,0)) DispatchMessage(&msg);
    audio_close(); /* Also cover WM_QUIT without WM_DESTROY. */
    art_close();
    return (int)msg.wParam;
}
