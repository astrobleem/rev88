/* Optional elks-w16 display escape. The payload is exactly 16 bytes
   under Win16, including the far source pointer (offset, segment). */
#define W16_PACKED4 0x5744
typedef struct {
    short left, top;
    WORD width, rows, pitch;
    unsigned char sx, sy;
    const unsigned char FAR *bits;
} Packed4;
#ifdef __WATCOMC__
typedef char Packed4Size[sizeof(Packed4)==16 ? 1 : -1];
#endif
