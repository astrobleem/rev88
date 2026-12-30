#ifndef SETUP_H
#define SETUP_H

/* The setup file and DOS command line are separate from engine tunes. */
enum { VID_TEXT, VID_60, VID_70, VID_EGA, VID_CGA, VID_TANDY, VIDEO_COUNT };
enum { AUD_NATIVE, AUD_FM, AUD_SB, AUD_FMMIX, AUD_SBMIX, AUD_MUTE, AUDIO_COUNT };
enum { PSG_PC, PSG_ONLY, SPEAKER, TWIN_PC, TWIN_ONLY, MIX_COUNT };
enum { CONFIG_OK, CONFIG_NEW, CONFIG_BAD, CONFIG_IO };
#define CONFIG_FILE "REV88.CFG"
#define ARG_COUNT 8

typedef struct {
    int video, audio, mix, metric;
} Settings;

void setup_defaults(Settings *s);
int setup_load(Settings *s);
int setup_save(const Settings *s);
int setup_args(const Settings *s, int test, const char **args);
int setup_native(const Settings *s);

#endif
