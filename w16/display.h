#ifndef REV88_DISPLAY_H
#define REV88_DISPLAY_H
int display_open(HWND w, int width, int height);
void display_close(void);
void display_paint(HDC dc);
#endif
