/* Exercise the Win16 adapter on a host, including short writes and a
   failed rollback. Link with tests/saves.c and -DREV_W16. */
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>

#define TEST(x) do { if (!(x)) { \
    printf("Win16 save test failed at line %d: %s\n", __LINE__, #x); \
    exit(1); } } while (0)

typedef struct { unsigned nErrCode; } OFSTRUCT;
enum { HFILE_ERROR=-1, OF_READ=0, OF_CREATE, OF_DELETE, OF_EXIST };
static FILE *file;
static unsigned failures;

static int OpenFile(const char *name, OFSTRUCT *info, int mode)
{
    TEST(!file && !strncmp(name,".\\",2));
    name+=2;
    if (mode==OF_DELETE) return remove(name);
    file=fopen(name,mode==OF_CREATE ? "wb" : "rb");
    if (!file) {
        info->nErrCode=errno==ENOENT ? 2 : 5;
        return HFILE_ERROR;
    }
    if (mode==OF_EXIST) {
        TEST(!fclose(file));
        file=NULL;
    }
    return 5;
}

static int _lclose(int fd)
{
    TEST(file && fd==5);
    TEST(!fclose(file));
    file=NULL;
    return 0;
}

static int _lread(int fd, void *data, int len)
{
    int n;
    TEST(file && fd==5);
    n=(int)fread(data,1,len,file);
    return ferror(file) ? -1 : n;
}

static int _lwrite(int fd, const void *data, int len)
{
    TEST(file && fd==5);
    if (failures&1) len/=2;
    failures>>=1;
    return (int)fwrite(data,1,len,file);
}

#define REV_STORAGE_TEST
#include "../w16/storage.c"

void w16_store_tests(void)
{
    Build first, next, loaded;
    int m, u, i;
    TEST(prefs_read(&m,&u)==BUILD_EMPTY);
    for (i=0;i<4;i++) {
        TEST(!prefs_write(i&1,i>>1));
        TEST(!prefs_read(&m,&u));
        TEST(m==(i&1) && u==(i>>1));
    }
    TEST(prefs_write(-1,0)==BUILD_BAD);
    TEST(prefs_write(1,2)==BUILD_BAD);
    TEST(!prefs_read(&m,&u) && m==1 && u==1);
    file=fopen(PREFS,"ab");
    TEST(file && fputc(0,file)==0 && !fclose(file));
    file=NULL;
    TEST(prefs_read(&m,&u)==BUILD_BAD && m==1 && u==1);
    TEST(prefs_write(0,0)==BUILD_BAD);
    TEST(!remove(PREFS));

    factory_build(4,&first);
    next=first;
    next.motor.mass=900;
    next.motor.best=107;
    next.motor.final_drive=FINAL_DRIVE_MIN;
    failures=1;
    TEST(build_write(1,&first,NULL)==BUILD_IO);
    TEST(build_read(1,&loaded)==BUILD_EMPTY);
    TEST(!build_write(1,&first,NULL));
    for (i=1;i<=2;i++) {
        failures=i; /* short backup, then short replacement */
        TEST(build_write(1,&next,&first)==BUILD_IO);
        TEST(!build_read(1,&loaded) && loaded.motor.mass==STOCK_KG &&
             loaded.motor.final_drive==FINAL_DRIVE_STOCK);
    }
    failures=6; /* successful backup, failed replacement and rollback */
    TEST(build_write(1,&next,&first)==BUILD_IO);
    TEST(build_write(1,&next,&first)==BUILD_BUSY);
    TEST(!remove("REV88-1.ENG"));
    TEST(!rename("REV88-1.BAK","REV88-1.ENG"));
    TEST(!build_read(1,&loaded) && !strcmp(loaded.name,first.name));
    TEST(!build_write(1,&next,&loaded));
    TEST(!build_read(1,&loaded) && loaded.motor.best==107 &&
         loaded.motor.mass==900 && loaded.motor.final_drive==FINAL_DRIVE_MIN);
    TEST(!remove("REV88-1.ENG"));
    puts("Win16 preferences, short writes and backup recovery passed.");
}
