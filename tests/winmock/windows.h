/* Minimal Win16 surface for the host display and W16SFX tests. */
#ifndef REV88_WINDOWS_MOCK_H
#define REV88_WINDOWS_MOCK_H
#include <stddef.h>
#define FAR
#define PASCAL
#define __far
#define GMEM_FIXED 0
#define QUERYESCSUPPORT 8
typedef const char *LPCSTR;
#define RGB(r,g,b) ((r) | ((g)<<8) | ((unsigned long)(b)<<16))
typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef WORD HMODULE,HINSTANCE;
typedef void (*FARPROC)(void);
typedef void *HWND, *HDC, *HGLOBAL;
typedef int HBRUSH;
typedef struct { int left, top, right, bottom; } RECT;
HMODULE GetModuleHandle(const char *name);
FARPROC GetProcAddress(HMODULE module, const char *name);
typedef int HRSRC;
#define MAKEINTRESOURCE(n) (n)
#define RT_RCDATA 10
#define UnlockResource(h) GlobalUnlock(h)
HRSRC FindResource(HINSTANCE module,int name,int type);
HGLOBAL LoadResource(HINSTANCE module,HRSRC id);
DWORD GlobalSize(HGLOBAL h);
void *LockResource(HGLOBAL h);
void FreeResource(HGLOBAL h);
HGLOBAL GlobalAlloc(int flags,unsigned bytes);
void *GlobalLock(HGLOBAL block);
void GlobalUnlock(HGLOBAL block);
void GlobalFree(HGLOBAL block);
HBRUSH CreateSolidBrush(DWORD color);
void DeleteObject(HBRUSH brush);
int FillRect(HDC dc,const RECT *r,HBRUSH brush);
HDC GetDC(HWND w);
void ReleaseDC(HWND w,HDC dc);
int Escape(HDC dc,int fn,int size,LPCSTR data,void *out);
DWORD GetTickCount(void);
#endif
