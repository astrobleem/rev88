/* Foreground save slots. The disk format is independent of int size,
   compiler padding, and all the running engine and dyno state. */
#include <stddef.h>
#include <string.h>
#ifdef REV_W16
#include "w16/storage.h"
#else
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#if defined(__DOS__) || defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif
#ifdef __DOS__
#include <dos.h>
#endif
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
    EXTRA = FIRST + CONTROLS,
    LEGACY = EXTRA + 2,
    RECORD = LEGACY + 3,
    DRIVE_INDEX = EXTRA + 3,
    CONFIG_INDEX = DRIVE_INDEX + 1,
    RECORD4 = RECORD + 2,
    BOX_INDEX = CONFIG_INDEX + 1,
    RECORD5 = RECORD4 + 1,
    BORE_INDEX = BOX_INDEX + 1,
    STROKE_INDEX = BORE_INDEX + 1,
    QUARTER_INDEX = STROKE_INDEX + 1,
    TRAP_INDEX = QUARTER_INDEX + 2
};

/* Keep default-weight builds without a time readable on older releases.
   Version 2 adds a mass index and a little-endian 60 Hz best time.
   Version 3 uses the high bits of the mass index for limited grip.
   Version 4 appends the final drive and engine configuration byte
   before the two checksums. Emit v4 only for nondefault extensions;
   keep old bytes canonical for legacy and stock-ratio tunes.
   Version 5 appends a non-stock gearbox byte.
   Version 6 adds bore, stroke, and two little endian words for the
   best quarter and that run's trap speed. Never store a partial run.
   Keep the older encoding when no new fields are needed. */
static int record_size(const Byte *data)
{
    return data[5]==1 ? LEGACY : data[5]==4 ? RECORD4 :
           data[5]==5 ? RECORD5 : data[5]==6 ? MAX_BUILD_BYTES : RECORD;
}

int build_character(int c)
{
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           c == ' ' || c == '-' || c == '+' || c == '.';
}

static int pack(const Build *b, Byte *data)
{
    const Motor *m=&b->motor;
    int geometry=m->bore || m->stroke;
    int i, v, check, config=0, extended, nonblank = 0, sum = 0, rolling = 0;
    memset(data, 0, MAX_BUILD_BYTES);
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
    if (b->motor.grip<LEGACY_GRIP || b->motor.grip>TRACTION) return BUILD_BAD;
    if (b->motor.final_drive<FINAL_DRIVE_MIN || b->motor.final_drive>FINAL_DRIVE_MAX ||
        (b->motor.final_drive-FINAL_DRIVE_MIN)%FINAL_DRIVE_STEP) return BUILD_BAD;
#ifdef MOTOR_CONFIG_MAX
    config=b->motor.config;
    if (config<0 || config>MOTOR_CONFIG_MAX ||
        !motor_config_valid(config,b->motor.cylinders)) return BUILD_BAD;
#endif
    if (b->motor.gearbox_type<BOX_STOCK || b->motor.gearbox_type>GEARBOX_MAX)
        return BUILD_BAD;
    if (geometry && (m->bore<BORE_MIN || m->bore>BORE_MAX ||
        m->stroke<STROKE_MIN || m->stroke>STROKE_MAX ||
        (m->bore==REF_BORE(m->engine) && m->stroke==REF_STROKE(m->engine))))
        return BUILD_BAD;
    if (m->q_best<0 || m->q_best>MAX_TIME || m->best_trap<0 ||
        m->best_trap>ROAD_MAX || (!m->q_best)!=(!m->best_trap) ||
        (m->q_best && (!m->mass || (unsigned long)m->q_best*ROAD_MAX<QUARTER_LINE)))
        return BUILD_BAD;
    extended=m->final_drive!=FINAL_DRIVE_STOCK || config || m->gearbox_type ||
             geometry || m->q_best;
    if (extended || b->motor.mass!=STOCK_KG || b->motor.best || b->motor.grip) {
        int kg=b->motor.mass, time=b->motor.best;
        if ((kg && (kg<500 || kg>3000 || kg%100)) || time<0 || time>MAX_TIME)
            return BUILD_BAD;
        data[5]=b->motor.gearbox_type ? 5 : extended ? 4 : b->motor.grip ? 3 : 2;
        data[EXTRA]=(Byte)(kg/100 + (b->motor.grip<<5));
        data[EXTRA+1]=(Byte)time;
        data[EXTRA+2]=(Byte)(time>>8);
    }
    if (extended) {
        data[DRIVE_INDEX]=(Byte)((b->motor.final_drive-FINAL_DRIVE_MIN)/FINAL_DRIVE_STEP);
        data[CONFIG_INDEX]=(Byte)config;
        data[BOX_INDEX]=(Byte)m->gearbox_type;
        if (geometry || m->q_best) {
            data[5]=6;
            data[BORE_INDEX]=(Byte)m->bore;
            data[STROKE_INDEX]=(Byte)m->stroke;
            data[QUARTER_INDEX]=(Byte)m->q_best;
            data[QUARTER_INDEX+1]=(Byte)(m->q_best>>8);
            data[TRAP_INDEX]=(Byte)m->best_trap;
            data[TRAP_INDEX+1]=(Byte)(m->best_trap>>8);
        }
    }
    check=record_size(data)-2;
    for (i = 0; i < check; ++i) {
        sum = (sum + data[i]) % 255;
        rolling = (rolling + sum) % 255;
    }
    data[check] = (Byte)sum;
    data[check + 1] = (Byte)rolling;
    return BUILD_OK;
}

static int read_record(const char *path, Byte *data)
{
#ifdef REV_W16
    int n, rc;
    memset(data,0,MAX_BUILD_BYTES);
    rc=storage_read(path,data,MAX_BUILD_BYTES,&n);
    if (rc) return rc;
    return n==record_size(data) ? BUILD_OK : BUILD_BAD;
#else
    FILE *fp = fopen(path, "rb");
    size_t n;
    int rc;
    if (!fp) return errno == ENOENT ? BUILD_EMPTY : BUILD_IO;
    memset(data,0,MAX_BUILD_BYTES);
    n=fread(data,1,MAX_BUILD_BYTES,fp);
    rc = n == (size_t)record_size(data) && getc(fp) == EOF
        ? BUILD_OK : BUILD_BAD;
    if (ferror(fp)) rc = BUILD_IO;
    if (fclose(fp)) rc = BUILD_IO;
    return rc;
#endif
}

int build_read(int slot, Build *out)
{
    char path[] = "REV88-1.ENG";
    Byte data[MAX_BUILD_BYTES], canonical[MAX_BUILD_BYTES];
    Build b;
    int i, rc, v;
    if (slot < 1 || slot > SLOT_COUNT || !out) return BUILD_BAD;
    path[6] = (char)('0' + slot);
    rc = read_record(path, data);
    if (rc != BUILD_OK) return rc;
    motor_init(&b.motor);
    b.motor.grip=LEGACY_GRIP;
    memcpy(b.name, data + sizeof(header), NAME_LENGTH);
    b.name[NAME_LENGTH] = 0;
    for (i = 0; i < CONTROLS; ++i) {
        const Setting *s = &settings[i];
        v = data[FIRST + i];
        if (v > (s->max - s->min) / s->step) return BUILD_BAD;
        v = s->min + v * s->step;
        memcpy((Byte *)&b.motor + s->offset, &v, sizeof(v));
    }
    if (data[5]>=2 && data[5]<=6) {
        if (data[EXTRA+2] > (MAX_TIME>>8)) return BUILD_BAD;
        b.motor.grip=data[EXTRA]>>5;
        b.motor.mass=(data[EXTRA]&31)*100;
        b.motor.best=data[EXTRA+1]+(data[EXTRA+2]<<8);
    }
    if (data[5]>=4 && data[5]<=6) {
        if (data[DRIVE_INDEX]>(FINAL_DRIVE_MAX-FINAL_DRIVE_MIN)/FINAL_DRIVE_STEP)
            return BUILD_BAD;
        b.motor.final_drive=FINAL_DRIVE_MIN+(int)data[DRIVE_INDEX]*FINAL_DRIVE_STEP;
#ifdef MOTOR_CONFIG_MAX
        if (data[CONFIG_INDEX]>MOTOR_CONFIG_MAX) return BUILD_BAD;
        b.motor.config=data[CONFIG_INDEX];
#else
        if (data[CONFIG_INDEX]) return BUILD_BAD;
#endif
    }
    if (data[5]==5 || data[5]==6) {
        if (data[BOX_INDEX]>GEARBOX_MAX) return BUILD_BAD;
        b.motor.gearbox_type=data[BOX_INDEX];
    }
    if (data[5]==6) {
        if (data[QUARTER_INDEX+1]>(MAX_TIME>>8) || data[TRAP_INDEX+1]>(ROAD_MAX>>8))
            return BUILD_BAD;
        b.motor.bore=data[BORE_INDEX];
        b.motor.stroke=data[STROKE_INDEX];
        b.motor.q_best=data[QUARTER_INDEX]+(data[QUARTER_INDEX+1]<<8);
        b.motor.best_trap=data[TRAP_INDEX]+(data[TRAP_INDEX+1]<<8);
    }
    /* Re-encoding checks the signature, version, name padding and sums. */
    if (pack(&b, canonical) || memcmp(data, canonical, MAX_BUILD_BYTES)) return BUILD_BAD;
    motor_geometry(&b.motor);
    *out = b;
    return BUILD_OK;
}

#ifndef REV_W16
static int matches(const char *path, const Byte *expected)
{
    Byte data[MAX_BUILD_BYTES];
    int rc = read_record(path, data);
    if (rc == BUILD_IO) return rc;
    if (!expected) return rc == BUILD_EMPTY ? BUILD_OK : BUILD_CHANGED;
    return rc == BUILD_OK && !memcmp(data, expected, MAX_BUILD_BYTES)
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
#endif

int build_write(int slot, const Build *new_build, const Build *previous)
{
    char path[] = "REV88-1.ENG", tmp[] = "REV88-1.TMP", bak[] = "REV88-1.BAK";
    Byte data[MAX_BUILD_BYTES], old[MAX_BUILD_BYTES];
#ifndef REV_W16
    int fd, rc, length;
#ifdef __DOS__
    struct _diskfree_t disk;
#endif
#endif
    if (slot < 1 || slot > SLOT_COUNT || !new_build ||
        pack(new_build, data) || (previous && pack(previous, old)))
        return BUILD_BAD;
    path[6] = tmp[6] = bak[6] = (char)('0' + slot);
#ifdef REV_W16
    return storage_write(path,tmp,bak,data,record_size(data),
                         old,previous ? record_size(old) : 0);
#else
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
    length=record_size(data);
    rc = write(fd, data, length) == length ? BUILD_OK : BUILD_IO;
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
#endif
}
