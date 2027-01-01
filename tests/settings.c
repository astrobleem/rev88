/* Host and real-mode DOS tests. Never use the caller's REV88.CFG. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__DOS__) || defined(_WIN32)
#include <direct.h>
#define NEWDIR(path) mkdir(path)
#else
#include <sys/stat.h>
#include <unistd.h>
#define NEWDIR(path) mkdir(path,0700)
#endif
#include "setup.h"

#define TEST(x) do { if (!(x)) { \
    printf("Setup test failed at line %d: %s\n",__LINE__,#x); \
    exit(1); } } while (0)

static void check_args(const Settings *s, int test)
{
    static const char *const video[]={"","/VGA60","/VGA","/EGA","/CGA",""};
    static const char *const cards[]={"","/FM","/SB","/MMB","/CMS","/GUS","/SB386","/MUTE"};
    static const unsigned ay[]={0x300,0x220,0x2f0,0x310,0x320};
    static const unsigned cms[]={0x220,0x210,0x230,0x240,0x250};
    const char *args[ARG_COUNT];
    int i=0, n=setup_args(s,test,args);
    int layered=s->layer && s->audio!=AUD_NATIVE && s->audio!=AUD_MUTE;
    TEST(n>0 && n<ARG_COUNT && !args[n]);
    TEST(!strcmp(args[i++],s->video==VID_TANDY ? "REV.EXE" :
                           s->video==VID_TEXT ? "REVPC.EXE" : "REVGA.EXE"));
    if (*video[s->video]) TEST(!strcmp(args[i++],video[s->video]));
    if (test) TEST(!strcmp(args[i++],"/TEST"));
    else {
        if (s->audio==AUD_MUTE) TEST(!strcmp(args[i++],"/MUTE"));
        else if (s->audio!=AUD_NATIVE) {
            int card=-1;
            unsigned port=0xffff;
            TEST(card_option(args[i],&card,&port) && card==s->audio);
            if (card==MIND_SCAPE) TEST(port==ay[s->mmb]);
            else if (card==GAME_BLASTER) TEST(port==cms[s->cms]);
            else TEST(!port && !strcmp(args[i],cards[s->audio]));
            ++i;
        }
        if (layered) TEST(!strcmp(args[i++],"/LAYER"));
        if (s->video==VID_TANDY && (layered || s->audio==AUD_NATIVE)) {
            if (s->mix>=TWIN_PC) TEST(!strcmp(args[i++],"/TWIN"));
            if (s->mix==PSG_ONLY || s->mix==TWIN_ONLY)
                TEST(!strcmp(args[i++],"/PSG"));
            if (s->mix==SPEAKER) TEST(!strcmp(args[i++],"/SPEAKER"));
        }
        if (s->metric) TEST(!strcmp(args[i++],"/KMH"));
    }
    TEST(i==n);
}

static void loaded(int status, const Settings *expected)
{
    Settings s;
    memset(&s,0xff,sizeof(s));
    TEST(setup_load(&s)==status);
    TEST(setup_same(&s,expected));
}

static void put(const char *path, const char *data)
{
    FILE *fp=fopen(path,"wb");
    TEST(fp);
    TEST(fputs(data,fp)>=0);
    TEST(!fclose(fp));
}

static void blocked(const char *path, const Settings *s, const Settings *prior)
{
    FILE *fp;
    put(path,"X");
    TEST(setup_save(s)==CONFIG_IO);
    loaded(CONFIG_OK,prior);
    fp=fopen(path,"rb");
    TEST(fp && getc(fp)=='X' && getc(fp)==EOF);
    TEST(!fclose(fp));
    TEST(!remove(path));
}

static void options(void)
{
    static const char *bad[]={
        "/GUS:240","/MMB:330","/MMB:","/MMB:2FO","/CMS:300",
        "/CMS:0220","/CMS:3F8","/MMB:300 /SB","/MMB:30","/CMS220",
        "/CMS:","/GUSX","/FM:388","/SB:220","/SB386:2","/SB38","/SB386X","/","", "MMB"
    };
    int card=-1;
    unsigned i,port=0;
    for (i=0;i<sizeof(bad)/sizeof(*bad);i++)
        TEST(!card_option(bad[i],&card,&port) && card==-1 && !port);
    TEST(card_option("/mMb",&card,&port) && card==MIND_SCAPE && port==0x300);
    TEST(card_option("/mmb:2f0",&card,&port) && card==MIND_SCAPE && port==0x2f0);
    TEST(card_option("/cms",&card,&port) && card==GAME_BLASTER && port==0x220);
    TEST(card_option("/sb386",&card,&port) && card==SB386 && !port);
    TEST(card_option("/gus",&card,&port) && card==ULTRASOUND && !port);
}

int main(void)
{
    Settings def, s, twin={VID_TANDY,SOUND_BLASTER,TWIN_ONLY,1,1,0,0};
    const char *args[ARG_COUNT];
    static const char *const invalid[]={
        "", "REV88=1\nVIDEO=VGA60\nSOUND=SB\n",
        "REV88=2\nVIDEO=VGA60\nSOUND=SB\nTANDY=PSG\nUNITS=MPH\n",
        "REV88=1\nVIDEO=OTHER\nSOUND=FM\nTANDY=PSG\nUNITS=MPH\n",
        "REV88=1\nVIDEO=EGA\nSOUND=SB /TWIN\nTANDY=PSG\nUNITS=MPH\n",
        "REV88=1\nVIDEO=EGA\nSOUND=SB\nTANDY=PSG\nUNITS=MPH\nEXTRA\n",
        "REV88=1\nVIDEO=EGA\nSOUND=GUS\nTANDY=PSG\nUNITS=MPH\n",
        "REV88=2\nVIDEO=EGA\nSOUND=MMB\nTANDY=PSG\nUNITS=MPH\n"
        "LAYER=ON\nMMB=330\nCMS=220\n",
        "REV88=2\nVIDEO=EGA\nSOUND=CMS\nTANDY=PSG\nUNITS=MPH\n"
        "LAYER=ON\nMMB=300\nCMS=220 /SB\n"
    };
    unsigned i;
    options();
    TEST(!NEWDIR("CFGTEST"));
    TEST(!chdir("CFGTEST"));
    setup_defaults(&def);
    TEST(def.video==VID_TEXT && def.audio==AUD_NATIVE &&
         def.mix==PSG_PC && !def.metric);
    loaded(CONFIG_NEW,&def);
    for (s.video=0;s.video<VIDEO_COUNT;s.video++)
        for (s.audio=0;s.audio<AUDIO_COUNT;s.audio++)
            for (s.mix=0;s.mix<MIX_COUNT;s.mix++)
                for (s.metric=0;s.metric<2;s.metric++)
                    for (s.layer=0;s.layer<2;s.layer++)
                        for (s.mmb=0;s.mmb<PORT_COUNT;s.mmb++)
                            for (s.cms=0;s.cms<PORT_COUNT;s.cms++) {
                                check_args(&s,0);
                                check_args(&s,1);
                            }
    TEST(!setup_args(&s,0,args));
    TEST(setup_save(&s)==CONFIG_BAD);
    loaded(CONFIG_NEW,&def);
    put(CONFIG_FILE,"REV88=1\nVIDEO=TANDY\nSOUND=SB+NATIVE\nTANDY=TWIN\nUNITS=KMH\n");
    loaded(CONFIG_OK,&twin);
    TEST(setup_save(&twin)==CONFIG_OK);
    loaded(CONFIG_OK,&twin);
    blocked("REV88.TMP",&def,&twin);
    blocked("REV88.OLD",&def,&twin);
    for (i=0;i<AUDIO_COUNT*PORT_COUNT;i++) {
        s.video=i%VIDEO_COUNT;
        s.audio=i%AUDIO_COUNT;
        s.mix=i%MIX_COUNT;
        s.metric=i%2;
        s.layer=(i/2)%2;
        s.mmb=i%PORT_COUNT;
        s.cms=PORT_COUNT-1-s.mmb;
        TEST(setup_save(&s)==CONFIG_OK);
        loaded(CONFIG_OK,&s);
    }
    for (i=0;i<sizeof(invalid)/sizeof(*invalid);i++) {
        put(CONFIG_FILE,invalid[i]);
        loaded(CONFIG_BAD,&def);
    }
    TEST(setup_save(&def)==CONFIG_OK);
    loaded(CONFIG_OK,&def);
    TEST(!remove(CONFIG_FILE));
    TEST(!NEWDIR(CONFIG_FILE));
    TEST(setup_save(&twin)==CONFIG_IO);
    TEST(!rmdir(CONFIG_FILE));
    TEST(!chdir(".."));
    TEST(!rmdir("CFGTEST"));
    puts("Setup settings and launch arguments passed.");
    return 0;
}
