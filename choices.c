/* Small, bounded settings file. Only known options can reach the child. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#if defined(__DOS__) || defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#define O_BINARY 0
#endif
#ifdef __DOS__
#include <dos.h>
#else
#include <sys/stat.h>
#endif
#include "setup.h"

#define TEMP_FILE "REV88.TMP"
#define OLD_FILE "REV88.OLD"
#define CAPACITY 112
static const char *const modes[] = {"TEXT","VGA60","VGA","EGA","CGA","TANDY"};
static const char *const sounds[] = {"NATIVE","FM","SB","MMB","CMS","GUS","SB386","MUTE"};
static const char *const layers[] = {"OFF","ON"};
static const char *const mixes[] = {"PSG+PC","PSG","PC","TWIN+PC","TWIN"};
static const char *const units[] = {"MPH","KMH"};

void setup_defaults(Settings *s)
{
    s->video=VID_TEXT;
    s->audio=AUD_NATIVE;
    s->mix=PSG_PC;
    s->metric=s->layer=s->mmb=s->cms=0;
}

static int valid(const Settings *s)
{
    return (unsigned)s->video<VIDEO_COUNT && (unsigned)s->audio<AUDIO_COUNT &&
           (unsigned)s->mix<MIX_COUNT && (unsigned)s->metric<2 &&
           (unsigned)s->layer<2 && (unsigned)s->mmb<PORT_COUNT &&
           (unsigned)s->cms<PORT_COUNT;
}

int setup_native(const Settings *s)
{
    return s->audio==AUD_NATIVE || (s->audio!=AUD_MUTE && s->layer);
}

int setup_same(const Settings *a,const Settings *b)
{
    return a->video==b->video && a->audio==b->audio && a->mix==b->mix &&
           a->metric==b->metric && a->layer==b->layer &&
           a->mmb==b->mmb && a->cms==b->cms;
}

int setup_args(const Settings *s, int test, const char **args)
{
    static const char *const flags[]={NULL,"/VGA60","/VGA","/EGA","/CGA",NULL};
    static char sound_arg[9];
    int n=0;
    if (!valid(s)) return 0;
    args[n++]=s->video==VID_TEXT ? "REVPC.EXE" :
              s->video==VID_TANDY ? "REV.EXE" : "REVGA.EXE";
    if (flags[s->video]) args[n++]=flags[s->video];
    if (test) args[n++]="/TEST";
    else {
        if (s->audio!=AUD_NATIVE) {
            if (s->audio==MIND_SCAPE || s->audio==GAME_BLASTER) {
                const char *port=s->audio==MIND_SCAPE ?
                    mmb_ports[s->mmb] : cms_ports[s->cms];
                sprintf(sound_arg,"/%s:%s",sounds[s->audio],port);
            } else sprintf(sound_arg,"/%s",sounds[s->audio]);
            args[n++]=sound_arg;
            if (setup_native(s)) args[n++]="/LAYER";
        }
        if (s->video==VID_TANDY && setup_native(s)) {
            if (s->mix==TWIN_PC || s->mix==TWIN_ONLY) args[n++]="/TWIN";
            if (s->mix==PSG_ONLY || s->mix==TWIN_ONLY) args[n++]="/PSG";
            if (s->mix==SPEAKER) args[n++]="/SPEAKER";
        }
        if (s->metric) args[n++]="/KMH";
    }
    args[n]=NULL;
    return n;
}

/* Match complete lines. Unknown, partial or extra fields reject the file. */
static int field(FILE *fp, const char *key, const char *const *choices, int count)
{
    char line[CAPACITY];
    int i, c, n=0;
    while ((c=getc(fp))!='\n') {
        if (c==EOF || !c || n==CAPACITY-1) return -1;
        line[n++]=(char)c;
    }
    if (n && line[n-1]=='\r') --n;
    line[n]=0;
    if (strncmp(line,key,strlen(key))) return -1;
    for (i=0;i<count;i++)
        if (!strcmp(line+strlen(key),choices[i])) return i;
    return -1;
}

static int read_file(const char *path, Settings *out)
{
    static const char *const version[]={"1","2"};
    static const char *const old[]={"NATIVE","FM","SB","FM+NATIVE","SB+NATIVE","MUTE"};
    static const int card[]={NO_CARD,FM_ONLY,SOUND_BLASTER,FM_ONLY,SOUND_BLASTER,AUD_MUTE};
    Settings s;
    FILE *fp=fopen(path,"rb");
    int ok, error, v;
    if (!fp) return errno==ENOENT ? CONFIG_NEW : CONFIG_IO;
    setup_defaults(&s);
    v=field(fp,"REV88=",version,2);
    ok=v>=0;
    s.video=field(fp,"VIDEO=",modes,VIDEO_COUNT);
    if (v==0) {
        int i=field(fp,"SOUND=",old,6);
        s.audio=i<0 ? -1 : card[i];
        s.layer=i==3 || i==4;
    } else s.audio=field(fp,"SOUND=",sounds,AUDIO_COUNT);
    s.mix=field(fp,"TANDY=",mixes,MIX_COUNT);
    s.metric=field(fp,"UNITS=",units,2);
    if (v==1) {
        s.layer=field(fp,"LAYER=",layers,2);
        s.mmb=field(fp,"MMB=",mmb_ports,PORT_COUNT);
        s.cms=field(fp,"CMS=",cms_ports,PORT_COUNT);
    }
    if (getc(fp)!=EOF || !valid(&s)) ok=0;
    error=ferror(fp);
    if (fclose(fp) || error) return CONFIG_IO;
    if (!ok) return CONFIG_BAD;
    *out=s;
    return CONFIG_OK;
}

int setup_load(Settings *s)
{
    setup_defaults(s);
    return read_file(CONFIG_FILE,s);
}

/* Verify the new file on disk before moving the previous one aside.
   Leave unrelated scratch files and failed rollback copies alone. */
int setup_save(const Settings *s)
{
    char data[CAPACITY];
    int n, fd, ok, replace;
    Settings check;
    if (!valid(s)) return CONFIG_BAD;
    if (!access(TEMP_FILE,0) || !access(OLD_FILE,0)) return CONFIG_IO;
#ifdef __DOS__
    {
        unsigned attr;
        struct _diskfree_t disk;
        unsigned rc=_dos_getfileattr(CONFIG_FILE,&attr);
        if (rc && rc!=2) return CONFIG_IO; /* DOS error 2: file not found */
        replace=!rc;
        if (replace && (attr&(_A_RDONLY|_A_SUBDIR|_A_SYSTEM|_A_HIDDEN)))
            return CONFIG_IO;
        if (_dos_getdiskfree(0,&disk) || !disk.avail_clusters) return CONFIG_IO;
    }
#else
    {
        struct stat st;
        replace=stat(CONFIG_FILE,&st)==0;
        if (replace) {
            if (!S_ISREG(st.st_mode) || access(CONFIG_FILE,2)) return CONFIG_IO;
        } else if (errno!=ENOENT) return CONFIG_IO;
    }
#endif
    n=sprintf(data,"REV88=2\r\nVIDEO=%s\r\nSOUND=%s\r\nTANDY=%s\r\nUNITS=%s\r\n"
              "LAYER=%s\r\nMMB=%s\r\nCMS=%s\r\n",
              modes[s->video],sounds[s->audio],mixes[s->mix],units[s->metric],
              layers[s->layer],mmb_ports[s->mmb],cms_ports[s->cms]);
    fd=open(TEMP_FILE,O_CREAT|O_EXCL|O_WRONLY|O_BINARY,0600);
    if (fd<0) return CONFIG_IO;
    ok=write(fd,data,n)==n;
    if (close(fd)) ok=0;
    if (!ok || read_file(TEMP_FILE,&check)!=CONFIG_OK ||
        !setup_same(&check,s)) goto fail;
    if (replace && rename(CONFIG_FILE,OLD_FILE)) goto fail;
    if (rename(TEMP_FILE,CONFIG_FILE)) {
        if (replace) rename(OLD_FILE,CONFIG_FILE);
        goto fail;
    }
    if (replace) remove(OLD_FILE);
    return CONFIG_OK;
fail:
    remove(TEMP_FILE);
    return CONFIG_IO;
}
