/* Only explicitly supported bases. A typo in a switch or a damaged
   setup file must never become an arbitrary ISA port write. */
#include <ctype.h>
#include <string.h>
#include "cards.h"

const char *const mmb_ports[PORT_COUNT]={"300","220","2F0","310","320"};
const char *const cms_ports[PORT_COUNT]={"220","210","230","240","250"};

int card_option(const char *arg,int *card,unsigned *base)
{
    static const char *const names[CARD_COUNT]={"","/FM","/SB","/MMB","/CMS","/GUS","/SB386"};
    char text[9];
    int i,j,n;
    const char *const *ports;
    unsigned port=0;
    for (n=0;arg[n];n++) {
        if (n>=8) return 0;
        text[n]=(char)toupper((unsigned char)arg[n]);
    }
    text[n]=0;
    if (n==8 && text[4]==':') text[4]=0;
    for (i=1;i<CARD_COUNT;i++) if (!strcmp(text,names[i])) break;
    if (i==CARD_COUNT || (n==8 && i!=MIND_SCAPE && i!=GAME_BLASTER)) return 0;
    if (i==MIND_SCAPE || i==GAME_BLASTER) {
        ports=i==MIND_SCAPE ? mmb_ports : cms_ports;
        if (n==8) {
            for (j=0;j<PORT_COUNT;j++) if (!strcmp(text+5,ports[j])) break;
            if (j==PORT_COUNT) return 0;
        } else j=0;
        /* The allowlist above has only hex digits 0..9 and F. */
        for (n=0;n<3;n++)
            port=port*16+(ports[j][n]=='F' ? 15 : ports[j][n]-'0');
    }
    *card=i;
    *base=port;
    return 1;
}
