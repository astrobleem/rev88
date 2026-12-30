/* Foreground DOS save slots. The disk format is independent of int size,
   compiler padding, and all the running engine and dyno state. */
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#if defined(__DOS__) || defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif
#ifdef __DOS__
#include <dos.h>
#endif
#include "builds.h"

typedef unsigned char Byte;
typedef struct {
    size_t offset;
    int min, max, step;
} Setting;

/* Version 1 stores one zero-based index per control in this order. */
#define FIELD(f,lo,hi,step) {offsetof(Motor, f), lo, hi, step}
static const Setting settings[] = {
    FIELD(engine,    0,    2,    1),
    FIELD(cylinders, 1,    12,   1),
    FIELD(torque,    100,  700,  25),
    FIELD(idle,      600,  1600, 50),
    FIELD(redline,   4000, 8500, 100),
    FIELD(flywheel,  4,    24,   1),
    FIELD(induction, 0,    2,    1),
    FIELD(psi,       0,    20,   1),
    FIELD(soft,      0,    1,    1),
    FIELD(cut_ticks, 2,    9,    1),
    FIELD(pops,      0,    1,    1),
    FIELD(firing,    0,    2,    1),
    FIELD(exhaust,   0,    5,    1),
    FIELD(lag,       0,    5,    1),
    FIELD(bov,       0,    2,    1),
    FIELD(whine,     0,    5,    1),
    FIELD(mix,       0,    2,    1)
};
static const Byte header[] = {'R','E','V','8','8',1};
enum {
    CONTROLS = sizeof(settings) / sizeof(settings[0]),
    FIRST = sizeof(header) + NAME_LENGTH,
    CHECK = FIRST + CONTROLS,
    RECORD = CHECK + 2
};

int build_character(int c)
{
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           c == ' ' || c == '-' || c == '+' || c == '.';
}

static int pack(const Build *b, Byte *data)
{
    int i, v, nonblank = 0, sum = 0, rolling = 0;
    memset(data, 0, RECORD);
    memcpy(data, header, sizeof(header));
    for (i = 0; i < NAME_LENGTH && b->name[i]; ++i) {
        if (!build_character(b->name[i])) return BUILD_BAD;
        if (b->name[i] != ' ') nonblank = 1;
        data[sizeof(header) + i] = (Byte)b->name[i];
    }
    if (!nonblank || b->name[i]) return BUILD_BAD;
    for (i = 0; i < CONTROLS; ++i) {
        const Setting *s = &settings[i];
        memcpy(&v, (const Byte *)&b->motor + s->offset, sizeof(v));
        if (v < s->min || v > s->max || (v - s->min) % s->step)
            return BUILD_BAD;
        data[FIRST + i] = (Byte)((v - s->min) / s->step);
    }
    for (i = 0; i < CHECK; ++i) {
        sum = (sum + data[i]) % 255;
        rolling = (rolling + sum) % 255;
    }
    data[CHECK] = (Byte)sum;
    data[CHECK + 1] = (Byte)rolling;
    return BUILD_OK;
}

static int read_record(const char *path, Byte *data)
{
    FILE *fp = fopen(path, "rb");
    int rc;
    if (!fp) return errno == ENOENT ? BUILD_EMPTY : BUILD_IO;
    rc = fread(data, 1, RECORD, fp) == RECORD && getc(fp) == EOF
        ? BUILD_OK : BUILD_BAD;
    if (ferror(fp)) rc = BUILD_IO;
    if (fclose(fp)) rc = BUILD_IO;
    return rc;
}

int build_read(int slot, Build *out)
{
    char path[] = "REV88-1.ENG";
    Byte data[RECORD], canonical[RECORD];
    Build b;
    int i, rc, v;
    if (slot < 1 || slot > SLOT_COUNT || !out) return BUILD_BAD;
    path[6] = (char)('0' + slot);
    rc = read_record(path, data);
    if (rc != BUILD_OK) return rc;
    motor_init(&b.motor);
    memcpy(b.name, data + sizeof(header), NAME_LENGTH);
    b.name[NAME_LENGTH] = 0;
    for (i = 0; i < CONTROLS; ++i) {
        const Setting *s = &settings[i];
        v = data[FIRST + i];
        if (v > (s->max - s->min) / s->step) return BUILD_BAD;
        v = s->min + v * s->step;
        memcpy((Byte *)&b.motor + s->offset, &v, sizeof(v));
    }
    /* Re-encoding checks the signature, version, name padding and sums. */
    if (pack(&b, canonical) || memcmp(data, canonical, RECORD)) return BUILD_BAD;
    *out = b;
    return BUILD_OK;
}

static int matches(const char *path, const Byte *expected)
{
    Byte data[RECORD];
    int rc = read_record(path, data);
    if (rc == BUILD_IO) return rc;
    if (!expected) return rc == BUILD_EMPTY ? BUILD_OK : BUILD_CHANGED;
    return rc == BUILD_OK && !memcmp(data, expected, RECORD)
        ? BUILD_OK : BUILD_CHANGED;
}

/* DOS rename refuses an existing destination. POSIX rename replaces it,
   so use a same-directory link on hosts to preserve that guarantee. */
static int move_new(const char *from, const char *to)
{
#if defined(__DOS__) || defined(_WIN32)
    return rename(from, to);
#else
    if (link(from, to)) return -1;
    if (!remove(from)) return 0;
    remove(to);
    return -1;
#endif
}

int build_write(int slot, const Build *new_build, const Build *previous)
{
    char path[] = "REV88-1.ENG", tmp[] = "REV88-1.TMP", bak[] = "REV88-1.BAK";
    Byte data[RECORD], old[RECORD];
    int fd, rc;
#ifdef __DOS__
    struct _diskfree_t disk;
#endif
    if (slot < 1 || slot > SLOT_COUNT || !new_build ||
        pack(new_build, data) || (previous && pack(previous, old)))
        return BUILD_BAD;
    path[6] = tmp[6] = bak[6] = (char)('0' + slot);
    if (!access(bak, 0) || !access(tmp, 0)) return BUILD_BUSY;
#ifdef __DOS__
    /* A full FAT image under DOSBox 0.74 can acknowledge and even read
       back a write with no cluster allocated. Check before creating. */
    if (_dos_getdiskfree(0, &disk) || !disk.avail_clusters) return BUILD_IO;
#endif
#if defined(__DOS__) || defined(_WIN32)
    fd = open(tmp, O_CREAT | O_EXCL | O_WRONLY | O_BINARY, S_IREAD | S_IWRITE);
#else
    fd = open(tmp, O_CREAT | O_EXCL | O_WRONLY, 0600);
#endif
    if (fd < 0) return errno == EEXIST ? BUILD_BUSY : BUILD_IO;
    rc = write(fd, data, RECORD) == RECORD ? BUILD_OK : BUILD_IO;
    if (close(fd)) rc = BUILD_IO;
    if (!rc && matches(tmp, data)) rc = BUILD_IO;
    if (!rc) rc = matches(path, previous ? old : NULL);
    if (!rc && previous) {
        if (move_new(path, bak)) rc = BUILD_IO;
        else {
            /* Recheck the file we actually moved before replacing it.
               On failed rollback the backup survives for recovery. */
            rc = matches(bak, old);
            if (!rc && move_new(tmp, path)) rc = BUILD_IO;
            if (!rc) return remove(bak) ? BUILD_IO : BUILD_OK;
            if (move_new(bak, path)) rc = BUILD_IO;
        }
    } else if (!rc) {
        if (!move_new(tmp, path)) return BUILD_OK;
        rc = BUILD_IO;
    }
    if (remove(tmp)) rc = BUILD_IO;
    return rc;
}
