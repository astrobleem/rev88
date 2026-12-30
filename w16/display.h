#ifndef REV88_DISPLAY_H
#define REV88_DISPLAY_H
int display_open(HWND w, int width, int height);
int display_pending(void);
void display_leave_camera(void);
void display_close(void);
void display_paint(HDC dc);
#endif
