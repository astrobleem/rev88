#ifndef CARDS_H
#define CARDS_H

enum { NO_CARD, FM_ONLY, SOUND_BLASTER, MIND_SCAPE, GAME_BLASTER, ULTRASOUND, SB386,
       CARD_COUNT };
#define PORT_COUNT 5
extern const char *const mmb_ports[PORT_COUNT];
extern const char *const cms_ports[PORT_COUNT];

/* Parses one complete DOS sound switch. No hardware access. */
int card_option(const char *arg,int *card,unsigned *base);

#endif
