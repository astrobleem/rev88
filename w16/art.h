#ifndef REV88_ART_H
#define REV88_ART_H
/* Only one view needs its sprite tables at any given time. */
extern const unsigned char __far *art_data;
void art_bind(unsigned instance);
int art_select(int camera);
void art_close(void);
const unsigned char __far *art_get(unsigned id,unsigned size);
void art_drop(void);
extern int art_failed;
#endif
