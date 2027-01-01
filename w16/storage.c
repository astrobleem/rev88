/* W16 maps the launch directory to C:\. Use its Win16 file API so no
   native DOS file descriptors or hard links are required on ELKS. */
#ifndef REV_STORAGE_TEST
#include <windows.h>
#endif
#include <string.h>
#include "storage.h"

typedef unsigned char Byte;
#define MAX_RECORD MAX_BUILD_BYTES
#define PREFS "REV88.W16"

/* A bare OpenFile name can search the Windows path. Use a relative
   directory and clear the error field in case the file bank is absent. */
static int file_op(const char *name, int mode, int *handle)
{
    char path[16];
    OFSTRUCT info;
    int fd;
    if (strlen(name)>12) return BUILD_BAD;
    path[0]='.';
    path[1]='\\';
    strcpy(path+2,name);
    info.nErrCode=0;
    fd=OpenFile(path,&info,mode);
    if (fd==HFILE_ERROR) return info.nErrCode==2 ? BUILD_EMPTY : BUILD_IO;
    if (handle) *handle=fd;
    return BUILD_OK;
}

int storage_read(const char *path, Byte *data, int cap, int *len)
{
    int fd, n, tail, rc;
    Byte extra;
    rc=file_op(path,OF_READ,&fd);
    if (rc) return rc;
    n=(int)_lread(fd,data,cap);
    tail=n<0 ? -1 : (int)_lread(fd,&extra,1);
    if (_lclose(fd) || tail<0) return BUILD_IO;
    if (tail) return BUILD_BAD;
    *len=n;
    return BUILD_OK;
}

static int matches(const char *path, const Byte *expected, int size)
{
    Byte check[MAX_RECORD];
    int n, rc=storage_read(path,check,sizeof(check),&n);
    if (rc==BUILD_IO) return rc;
    if (!size) return rc==BUILD_EMPTY ? BUILD_OK : BUILD_CHANGED;
    if (rc || n!=size || memcmp(check,expected,n)) return BUILD_CHANGED;
    return BUILD_OK;
}

/* Keep track of whether create/truncate succeeded, so a denied open
   can never cause an existing file to be removed. */
static int write_checked(const char *path, const Byte *data, int len, int *created)
{
    int fd, n;
    *created=0;
    if (file_op(path,OF_CREATE,&fd)) return BUILD_IO;
    *created=1;
    n=(int)_lwrite(fd,data,len);
    if (_lclose(fd) || n!=len || matches(path,data,len)) return BUILD_IO;
    return BUILD_OK;
}

int storage_write(const char *path, const char *tmp, const char *bak,
                  const Byte *data, int len, const Byte *old, int old_len)
{
    int rc, created;
    if (len<=0 || len>MAX_RECORD || old_len<0 || old_len>MAX_RECORD)
        return BUILD_BAD;
    if ((tmp && file_op(tmp,OF_EXIST,NULL)!=BUILD_EMPTY) ||
        file_op(bak,OF_EXIST,NULL)!=BUILD_EMPTY) return BUILD_BUSY;
    rc=matches(path,old,old_len);
    if (rc) return rc;
    if (!old_len) {
        rc=write_checked(path,data,len,&created);
        if (rc && created) file_op(path,OF_DELETE,NULL);
        return rc;
    }
    if (old_len==len && !memcmp(data,old,len)) return BUILD_OK;

    /* W16 uses link/unlink for DOS rename. FAT lacks hard links.
       Close and verify a backup before replacing an occupied slot.
       On failed rollback, keep that verified copy for recovery. */
    rc=write_checked(bak,old,old_len,&created);
    if (rc) {
        if (created) file_op(bak,OF_DELETE,NULL);
        return rc;
    }
    rc=matches(path,old,old_len);
    if (!rc) {
        rc=write_checked(path,data,len,&created);
        if (rc && created && write_checked(path,old,old_len,&created))
            return BUILD_IO;
    }
    if (file_op(bak,OF_DELETE,NULL)) return BUILD_IO;
    return rc;
}

/* Fixed, versioned startup preferences. Keep these separate from
   REV88.CFG so the DOS launcher's hardware settings remain intact. */
static const Byte signature[]={'R','E','V','8','8','W',1};
enum { METRIC=sizeof(signature), MUTED, CHECK, PREF_SIZE };

static int pref_record(Byte *p)
{
    int n, rc=storage_read(PREFS,p,PREF_SIZE,&n);
    if (rc) return rc;
    if (n!=PREF_SIZE || memcmp(p,signature,sizeof(signature)) ||
        p[METRIC]>1 || p[MUTED]>1 ||
        p[CHECK]!=255-(p[METRIC]+8*p[MUTED])) return BUILD_BAD;
    return BUILD_OK;
}

int prefs_read(int *metric, int *muted)
{
    Byte p[PREF_SIZE];
    int rc=pref_record(p);
    if (rc) return rc;
    *metric=p[METRIC];
    *muted=p[MUTED];
    return BUILD_OK;
}

int prefs_write(int metric, int muted)
{
    Byte p[PREF_SIZE], old[PREF_SIZE];
    int rc;
    if ((unsigned)metric>1 || (unsigned)muted>1)
        return BUILD_BAD;
    rc=pref_record(old);
    if (rc!=BUILD_OK && rc!=BUILD_EMPTY) return rc;
    memcpy(p,signature,sizeof(signature));
    p[METRIC]=(Byte)metric;
    p[MUTED]=(Byte)muted;
    p[CHECK]=(Byte)(255-(metric+8*muted));
    return storage_write(PREFS,NULL,"REV88W.BAK",p,PREF_SIZE,
                         old,rc==BUILD_EMPTY ? 0 : PREF_SIZE);
}
