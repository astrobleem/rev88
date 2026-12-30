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
    static const char *const cards[]={"","/FM","/SB","/FM","/SB","/MUTE"};
    const char *args[ARG_COUNT];
    int i=0, n=setup_args(s,test,args);
    int layered=s->audio==AUD_FMMIX || s->audio==AUD_SBMIX;
    TEST(n>0 && n<ARG_COUNT && !args[n]);
    TEST(!strcmp(args[i++],s->video==VID_TANDY ? "REV.EXE" :
                           s->video==VID_TEXT ? "REVPC.EXE" : "REVGA.EXE"));
    if (*video[s->video]) TEST(!strcmp(args[i++],video[s->video]));
    if (test) TEST(!strcmp(args[i++],"/TEST"));
    else {
        if (*cards[s->audio]) TEST(!strcmp(args[i++],cards[s->audio]));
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
    TEST(s.video==expected->video && s.audio==expected->audio);
    TEST(s.mix==expected->mix && s.metric==expected->metric);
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

int main(void)
{
    Settings def, s, twin={VID_TANDY,AUD_SBMIX,TWIN_ONLY,1};
    const char *args[ARG_COUNT];
    static const char *const invalid[]={
        "", "REV88=1\nVIDEO=VGA60\nSOUND=SB\n",
        "REV88=2\nVIDEO=VGA60\nSOUND=SB\nTANDY=PSG\nUNITS=MPH\n",
        "REV88=1\nVIDEO=OTHER\nSOUND=FM\nTANDY=PSG\nUNITS=MPH\n",
        "REV88=1\nVIDEO=EGA\nSOUND=SB /TWIN\nTANDY=PSG\nUNITS=MPH\n",
        "REV88=1\nVIDEO=EGA\nSOUND=SB\nTANDY=PSG\nUNITS=MPH\nEXTRA\n"
    };
    unsigned i;
    TEST(!NEWDIR("CFGTEST"));
    TEST(!chdir("CFGTEST"));
    setup_defaults(&def);
    TEST(def.video==VID_TEXT && def.audio==AUD_NATIVE &&
         def.mix==PSG_PC && !def.metric);
    loaded(CONFIG_NEW,&def);
    for (s.video=0;s.video<VIDEO_COUNT;s.video++)
        for (s.audio=0;s.audio<AUDIO_COUNT;s.audio++)
            for (s.mix=0;s.mix<MIX_COUNT;s.mix++)
                for (s.metric=0;s.metric<2;s.metric++) {
                    check_args(&s,0);
                    check_args(&s,1);
                }
    TEST(!setup_args(&s,0,args));
    TEST(setup_save(&s)==CONFIG_BAD);
    loaded(CONFIG_NEW,&def);
    TEST(setup_save(&twin)==CONFIG_OK);
    loaded(CONFIG_OK,&twin);
    blocked("REV88.TMP",&def,&twin);
    blocked("REV88.OLD",&def,&twin);
    for (i=0;i<VIDEO_COUNT;i++) {
        s.video=i;
        s.audio=i%AUDIO_COUNT;
        s.mix=i%MIX_COUNT;
        s.metric=i%2;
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
