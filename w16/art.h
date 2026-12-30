#ifndef REV88_ART_H
#define REV88_ART_H
/* Only one view needs its sprite tables at any given time. */
extern const unsigned char __far *art_data;
int art_select(int camera);
void art_close(void);
#endif
