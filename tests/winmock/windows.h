/* Minimal Win16 surface used only by the host W16SFX tests. */
#ifndef REV88_WINDOWS_MOCK_H
#define REV88_WINDOWS_MOCK_H
#define FAR
#define PASCAL
typedef unsigned short WORD;
typedef WORD HMODULE;
typedef void (*FARPROC)(void);
HMODULE GetModuleHandle(const char *name);
FARPROC GetProcAddress(HMODULE module, const char *name);
#endif
