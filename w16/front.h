#ifndef REV88_FRONT_H
#define REV88_FRONT_H
/* Small interface between the shared packed panel and the W16 window.
   Keep Windows macros out of the DOS/libtandy drawing code. */
unsigned char __far *window_pixels(void);
void window_mark(int x, int y, int width, int height);
void window_flush(void);
void window_audio_progress(void);
int window_key(void);
const char *window_output(void);
#endif
