/* Run in a writable directory. Never use the caller's actual slots. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__DOS__) || defined(_WIN32)
#include <direct.h>
#define NEWDIR(path) mkdir(path)
#else
#include <sys/stat.h>
#include <unistd.h>
#define NEWDIR(path) mkdir(path, 0700)
#endif
#include "builds.h"
#include "synth.h"
#ifdef REV_W16
void w16_store_tests(void);
#endif

#define TEST(x) do { if (!(x)) { \
    printf("Save test failed at line %d: %s\n", __LINE__, #x); \
    exit(1); } } while (0)

#define ENG "REV88-1.ENG"
#define TMP "REV88-1.TMP"
#define BAK "REV88-1.BAK"
typedef unsigned char Byte;

/* Independent fixture, all controls at maximum including the name size. */
static const Byte maximum[41] = {
    'R','E','V','8','8',1,
    'M','Y',' ','6','.','2','+','V','8','-','R','A','C','E',' ','9',
    2,11,24,20,45,20,2,20,1,7,1,2,5,5,2,5,2,199,135
};

static void put(const char *path, const Byte *data, size_t len)
{
    FILE *fp = fopen(path, "wb");
    TEST(fp);
    TEST(fwrite(data, 1, len, fp) == len);
    TEST(!fclose(fp));
}

static void verify(const char *path, const Byte *data)
{
    Byte buf[47];
    size_t len = data[5] == 1 ? 41 : data[5] == 4 ? 46 : data[5] == 5 ? 47 : 44;
    FILE *fp = fopen(path, "rb");
    TEST(fp);
    TEST(fread(buf, 1, len, fp) == len);
    TEST(!memcmp(data, buf, len));
    TEST(getc(fp) == EOF && !ferror(fp));
    TEST(!fclose(fp));
}

static void sums(Byte *data, int count)
{
    int i, a = 0, b = 0;
    for (i = 0; i < count; ++i) {
        a += data[i];
        b += a;
        b %= 255;
    }
    data[count] = (Byte)(a % 255);
    data[count+1] = (Byte)b;
}

static void failed_read(int slot, int expected)
{
    Build b;
    Byte before[sizeof(b)];
    memset(&b, 0x55, sizeof(b));
    memcpy(before, &b, sizeof(b));
    TEST(build_read(slot, &b) == expected);
    TEST(!memcmp(before, &b, sizeof(b)));
}

static void corrupt(void)
{
    int i;
    Byte data[42];
    memcpy(data, maximum, 41);
    data[41] = 0;
    put(ENG, data, 42);
    failed_read(1, BUILD_BAD);
    put(ENG, data, 40);
    failed_read(1, BUILD_BAD);
    put(ENG, data, 0);
    failed_read(1, BUILD_BAD);
    /* Recompute valid sums on bad fields to exercise range checks. */
    for (i = 0; i < 41; ++i) {
        memcpy(data, maximum, 41);
        if (i < 6 || i >= 39) ++data[i];
        else if (i < 22) data[i] = '*';
        else ++data[i];
        if (i < 39) sums(data,39);
        put(ENG, data, 41);
        failed_read(1, BUILD_BAD);
    }
    memcpy(data, maximum, 41);
    data[8] = 0;    /* nonzero padding after terminator */
    sums(data,39);
    put(ENG, data, 41);
    failed_read(1, BUILD_BAD);
    memset(data + 6, ' ', 16);
    sums(data,39);
    put(ENG, data, 41);
    failed_read(1, BUILD_BAD);
    TEST(!remove(ENG));
}

static void saves(void)
{
    Build b, original, loaded;
    Byte minimum[41];
    Motor *m;
    int i;
    char path[] = "REV88-1.ENG";
    for (i = 0; i < 256; ++i) {
        const char *allowed = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -+.";
        TEST(!!build_character(i) == (i && strchr(allowed, i) != NULL));
    }
    failed_read(0, BUILD_BAD);
    failed_read(9, BUILD_BAD);
    failed_read(1, BUILD_EMPTY);
    TEST(build_read(1, NULL) == BUILD_BAD);
    TEST(build_write(1, NULL, NULL) == BUILD_BAD);
    put(ENG, maximum, 41);
    TEST(!build_read(1, &original));
    m = &original.motor;
    TEST(m->grip == LEGACY_GRIP);
    TEST(!strcmp(original.name, "MY 6.2+V8-RACE 9"));
    TEST(m->engine == 2 && m->cylinders == 12 && m->torque == 700);
    TEST(m->idle == 1600 && m->redline == 8500 && m->flywheel == 24);
    TEST(m->induction == 2 && m->psi == 20 && m->soft && m->cut_ticks == 9);
    TEST(m->pops && m->firing == 2 && m->exhaust == 5 && m->lag == 5);
    TEST(m->bov == 2 && m->whine == 5 && m->mix == 2);
    TEST(m->state == CRANK && m->starter == 29 && !m->gear && !m->ticks);
    TEST(build_write(0, &original, NULL) == BUILD_BAD);
    TEST(build_write(9, &original, NULL) == BUILD_BAD);
    b = original;
    memset(b.name, 'A', sizeof(b.name));
    TEST(build_write(1, &b, &original) == BUILD_BAD);
    strcpy(b.name, "  ");
    TEST(build_write(1, &b, &original) == BUILD_BAD);
    strcpy(b.name, "BAD!");
    TEST(build_write(1, &b, &original) == BUILD_BAD);
    strcpy(b.name, "A");
    b.motor.torque = 699;
    TEST(build_write(1, &b, &original) == BUILD_BAD);
    b.motor.torque = -1;
    TEST(build_write(1, &b, &original) == BUILD_BAD);
    b.motor.torque = 725;
    TEST(build_write(1, &b, &original) == BUILD_BAD);
    verify(ENG, maximum);

    /* A one-letter name and every control at its minimum. */
    memset(minimum, 0, sizeof(minimum));
    memcpy(minimum, maximum, 6);
    minimum[6] = 'A';
    sums(minimum,39);
    put("REV88-2.ENG", minimum, 41);
    TEST(!build_read(2, &b));
    TEST(!remove("REV88-2.ENG"));
    TEST(!strcmp(b.name, "A"));
    TEST(b.motor.torque == 100 && b.motor.idle == 600 && b.motor.cylinders == 1);
    TEST(!b.motor.engine && b.motor.redline == 4000 && b.motor.flywheel == 4);
    TEST(b.motor.cut_ticks == 2 && !b.motor.pops && !b.motor.mix);
    b.motor.gear = 5;
    b.motor.rpm = 3200;
    b.motor.hold = b.motor.muted = b.motor.boost = b.motor.ticks = 1;
    TEST(build_write(1, &b, NULL) == BUILD_CHANGED);
    TEST(build_write(1, &b, &b) == BUILD_CHANGED);
    verify(ENG, maximum);
    put(TMP, minimum, 41);
    TEST(build_write(1, &b, &original) == BUILD_BUSY);
    verify(TMP, minimum);
    TEST(!remove(TMP));
    put(BAK, minimum, 41);
    TEST(build_write(1, &b, &original) == BUILD_BUSY);
    verify(BAK, minimum);
    TEST(!remove(BAK));
    verify(ENG, maximum);
    TEST(!build_write(1, &b, &original));
    verify(ENG, minimum);
    TEST(build_write(1, &original, &original) == BUILD_CHANGED);
    TEST(!build_read(1, &loaded));
    m = &loaded.motor;
    TEST(!m->gear && !m->rpm && !m->hold && !m->muted && !m->ticks && !m->boost);
    TEST(!build_write(1, &original, &loaded));
    verify(ENG, maximum);
    TEST(!remove(ENG));
    TEST(build_write(1, &b, &original) == BUILD_CHANGED);
    put(ENG, maximum, 17);
    TEST(build_write(1, &b, &original) == BUILD_CHANGED);
    TEST(build_write(1, &b, NULL) == BUILD_CHANGED);
    failed_read(1, BUILD_BAD);
    TEST(!remove(ENG));
    TEST(!NEWDIR(ENG));
    failed_read(1, BUILD_IO);
    TEST(build_write(1, &b, NULL) == BUILD_IO);
    TEST(!rmdir(ENG));
    for (i = 1; i <= SLOT_COUNT; ++i) {
        failed_read(i, BUILD_EMPTY);
        TEST(!build_write(i, i & 1 ? &original : &b, NULL));
    }
    for (i = 1; i <= SLOT_COUNT; ++i) {
        path[6] = (char)('0' + i);
        verify(path, i & 1 ? maximum : minimum);
        TEST(!remove(path));
    }
}

/* Compare the actual tone and volume bytes sent to each simulated PSG
   before and after saving. Start from cold chips for both runs. */
typedef struct {
    lt_chip chip;
    unsigned count;
    lt_u8 data[11];
} Output;

static void emit(void *ctx, lt_u8 byte)
{
    Output *out = (Output *)ctx;
    TEST(out->count < sizeof(out->data));
    out->data[out->count++] = byte;
}

static void replay(Motor *a, Motor *b)
{
    Output o[4];
    int i, t, limited = 0;
    for (i = 0; i < 4; ++i) {
        lt_init(&o[i].chip,emit,&o[i]);
        TEST(lt_claim(&o[i].chip,1,15));
    }
    for (t = 0; t < 320; ++t) {
        int keys = t < 50 || t >= 285 ? 0 : GAS;
        if (t == 255) keys |= SHIFT_UP;
        if (t == 280) keys |= SHIFT_UP;
        motor_step(a,keys);
        motor_step(b,keys);
        if (a->limiting) limited = 1;
        TEST(a->rpm == b->rpm && a->boost == b->boost && a->hp == b->hp);
        TEST(motor_pitch(a) == motor_pitch(b));
        for (i = 0; i < 4; ++i) o[i].count = 0;
        exhaust(&o[0].chip,a);
        exhaust(&o[1].chip,b);
        second_bank(&o[2].chip,a);
        second_bank(&o[3].chip,b);
        for (i = 0; i < 4; i += 2) {
            TEST(o[i].count == o[i+1].count);
            TEST(!memcmp(o[i].data,o[i+1].data,o[i].count));
        }
    }
    TEST(limited);
}

static void factory(void)
{
    Build a, b;
    int slot;
    for (slot = 1; slot <= SLOT_COUNT; ++slot) {
        factory_build(slot,&a);
        motor_measure(&a.motor);
        TEST(a.motor.peak_nm && a.motor.peak_hp);
        TEST(!build_write(1,&a,NULL));
        TEST(!build_read(1,&b));
        TEST(!strcmp(a.name,b.name));
        motor_measure(&b.motor);
        TEST(a.motor.peak_nm == b.motor.peak_nm);
        TEST(a.motor.peak_hp == b.motor.peak_hp);
        replay(&a.motor,&b.motor);
        TEST(!remove(ENG));
    }
}

static void records(void)
{
    Byte data[45];
    FILE *fp;
    Build a,b;
    int i;
    factory_build(4,&a);
    a.motor.mass=1000;
    a.motor.best=107;
    a.motor.grip=LEGACY_GRIP;
    a.motor.finished=1;
    a.motor.elapsed=350;
    TEST(!build_write(1,&a,NULL));
    TEST(!build_read(1,&b));
    TEST(b.motor.mass==1000 && b.motor.best==107);
    TEST(b.motor.grip==LEGACY_GRIP);
    TEST(!b.motor.finished && !b.motor.elapsed);
    fp=fopen(ENG,"rb");
    TEST(fp && fread(data,1,sizeof(data),fp)==44);
    TEST(!fclose(fp) && data[5]==2);
    for (i=0;i<44;++i) {
        data[i]^=1;
        put(ENG,data,44);
        failed_read(1,BUILD_BAD);
        data[i]^=1;
    }
    put(ENG,data,43);
    failed_read(1,BUILD_BAD);
    data[44]=0;
    put(ENG,data,45);
    failed_read(1,BUILD_BAD);
    put(ENG,data,44);
    a.motor.best=MAX_TIME;
    a.motor.mass=3000;
    TEST(!build_write(1,&a,&b));
    TEST(build_write(1,&a,&b)==BUILD_CHANGED);
    TEST(!build_read(1,&b) && b.motor.best==MAX_TIME && b.motor.mass==3000);
    a.motor.mass=490;
    TEST(build_write(1,&a,&b)==BUILD_BAD);
    a.motor.mass=0;
    a.motor.best=MAX_TIME+1;
    TEST(build_write(1,&a,&b)==BUILD_BAD);
    a.motor.best=40;
    TEST(!build_write(1,&a,&b));
    TEST(!build_read(1,&b) && !b.motor.mass && b.motor.best==40);
    a.motor.mass=STOCK_KG;
    a.motor.best=0;
    TEST(!build_write(1,&a,&b));
    TEST(!build_read(1,&b) && b.motor.mass==STOCK_KG && !b.motor.best);
    TEST(!remove(ENG));
}

/* The v3 mass byte contains a grip code above the five mass bits.
   Compare disk bytes independently of the reader, including the
   transition back to the original 41-byte legacy file. */
static void grip_records(void)
{
    static const Byte bad[][2]={
        {2,0x2e}, /* v2 with a Street bit */
        {3,0x0a}, /* v3 with legacy grip */
        {3,0x6e}, {3,0x8e}, /* reserved grip codes */
        {3,0x24}, {3,0x5f}  /* 400 and 3100 kg */
    };
    Byte data[44];
    Build a,b;
    size_t i;
    put(ENG,maximum,sizeof(maximum));
    TEST(!build_read(1,&b));
    a=b;
    a.motor.grip=-1;
    TEST(build_write(1,&a,&b)==BUILD_BAD);
    a.motor.grip=TRACTION+1;
    TEST(build_write(1,&a,&b)==BUILD_BAD);
    verify(ENG,maximum);

    a.motor.grip=STREET;
    a.motor.spin=1;
    a.motor.wheel=3000;
    a.motor.smoke=240;
    a.motor.flame=9;
    a.motor.squat=103;
    a.motor.heave=-9;
    a.motor.road_phase=32100U;
    a.motor.lift=AERO_AIR;
    a.motor.air_ticks=6;
    a.motor.clearance=5;
    TEST(!build_write(1,&a,&b));
    memcpy(data,maximum,39);
    data[5]=3;
    data[39]=0x2e; /* Street with stock 1400 kg and no best time */
    data[40]=data[41]=0;
    sums(data,42);
    verify(ENG,data);
    TEST(build_write(1,&a,&b)==BUILD_CHANGED);
    TEST(!build_read(1,&b));
    TEST(b.motor.grip==STREET);
    TEST(b.motor.mass==STOCK_KG && !b.motor.best);
    TEST(!b.motor.wheel && !b.motor.spin && !b.motor.tc);
    TEST(!b.motor.smoke && !b.motor.flame && !b.motor.squat && !b.motor.heave);
    TEST(!b.motor.lift && !b.motor.air_ticks && !b.motor.clearance && !b.motor.road_phase);

    a=b;
    a.motor.grip=TRACTION;
    a.motor.tc=1;
    a.motor.mass=3000;
    a.motor.best=0x1234;
    TEST(!build_write(1,&a,&b));
    data[39]=0x5e;
    data[40]=0x34;
    data[41]=0x12;
    sums(data,42);
    verify(ENG,data);
    TEST(!build_read(1,&b));
    TEST(b.motor.grip==TRACTION && !b.motor.tc);
    TEST(b.motor.mass==3000 && b.motor.best==0x1234);
    a=b;
    a.motor.grip=LEGACY_GRIP;
    a.motor.mass=STOCK_KG;
    a.motor.best=0;
    TEST(!build_write(1,&a,&b));
    verify(ENG,maximum);

    /* Keep valid checksums so only the version or packed field fails. */
    for (i=0;i<sizeof(bad)/sizeof(bad[0]);++i) {
        data[5]=bad[i][0];
        data[39]=bad[i][1];
        sums(data,42);
        put(ENG,data,sizeof(data));
        failed_read(1,BUILD_BAD);
    }
    TEST(!remove(ENG));
}

/* v4 adds two indexed bytes after the mass/time fields. The original
   41-byte fixture must be restored byte-for-byte when extensions reset. */
static void drive_records(void)
{
    Byte data[46], bad[46];
    Build a,original,loaded;
    int i;
    FILE *fp;
    put(ENG,maximum,sizeof(maximum));
    TEST(!build_read(1,&original));
    TEST(original.motor.final_drive==FINAL_DRIVE_STOCK);
    a=original;
    a.motor.final_drive=FINAL_DRIVE_MIN;
    TEST(!build_write(1,&a,&original));
    TEST(!build_read(1,&loaded));
    TEST(loaded.motor.final_drive==FINAL_DRIVE_MIN);
    TEST(loaded.motor.grip==LEGACY_GRIP && loaded.motor.mass==STOCK_KG);
    fp=fopen(ENG,"rb");
    TEST(fp && fread(data,1,sizeof(data),fp)==sizeof(data));
    TEST(getc(fp)==EOF && !fclose(fp));
    TEST(data[5]==4 && data[42]==0 && data[43]==0);
    TEST(data[39]==STOCK_KG/100 && !data[40] && !data[41]);
    a=loaded;
    a.motor.final_drive=FINAL_DRIVE_MAX;
    a.motor.grip=TRACTION;
    a.motor.best=MAX_TIME;
    a.motor.mass=3000;
    TEST(!build_write(1,&a,&loaded));
    TEST(!build_read(1,&loaded));
    TEST(loaded.motor.final_drive==FINAL_DRIVE_MAX &&
         loaded.motor.best==MAX_TIME && loaded.motor.mass==3000 &&
         loaded.motor.grip==TRACTION);
    fp=fopen(ENG,"rb");
    TEST(fp && fread(data,1,sizeof(data),fp)==sizeof(data));
    TEST(getc(fp)==EOF && !fclose(fp));
    TEST(data[5]==4 && data[42]==(FINAL_DRIVE_MAX-FINAL_DRIVE_MIN)/FINAL_DRIVE_STEP);
    for (i=0;i<46;i++) {
        memcpy(bad,data,sizeof(bad));
        bad[i]^=1;
        put(ENG,bad,sizeof(bad));
        failed_read(1,BUILD_BAD);
    }
    memcpy(bad,data,sizeof(bad));
    bad[42]=(Byte)((FINAL_DRIVE_MAX-FINAL_DRIVE_MIN)/FINAL_DRIVE_STEP+1);
    sums(bad,44);
    put(ENG,bad,sizeof(bad));
    failed_read(1,BUILD_BAD);
    memcpy(bad,data,sizeof(bad));
    bad[43]=255;
    sums(bad,44);
    put(ENG,bad,sizeof(bad));
    failed_read(1,BUILD_BAD);
    memcpy(bad,data,sizeof(bad));
    bad[42]=(Byte)((FINAL_DRIVE_STOCK-FINAL_DRIVE_MIN)/FINAL_DRIVE_STEP);
    sums(bad,44); /* redundant v4, canonical encoding would be v3 */
    put(ENG,bad,sizeof(bad));
    failed_read(1,BUILD_BAD);
    put(ENG,data,45);
    failed_read(1,BUILD_BAD);
    put(ENG,data,sizeof(data));
    a=loaded;
    a.motor.final_drive=FINAL_DRIVE_MIN-1;
    TEST(build_write(1,&a,&loaded)==BUILD_BAD);
    a.motor.final_drive=FINAL_DRIVE_MAX+1;
    TEST(build_write(1,&a,&loaded)==BUILD_BAD);
    a.motor.final_drive=FINAL_DRIVE_STOCK+1;
    TEST(build_write(1,&a,&loaded)==BUILD_BAD);
#ifdef MOTOR_CONFIG_MAX
    a=original;
    a.motor.config=CONFIG_V_TWIN;
    a.motor.cylinders=2;
    TEST(!build_write(1,&a,&loaded)); /* config alone uses v4 */
    TEST(!build_read(1,&loaded));
    TEST(loaded.motor.final_drive==FINAL_DRIVE_STOCK &&
         loaded.motor.config==CONFIG_V_TWIN && loaded.motor.cylinders==2);
    a=loaded;
    a.motor.cylinders=3;
    TEST(build_write(1,&a,&loaded)==BUILD_BAD);
#endif
    TEST(!build_write(1,&original,&loaded));
    verify(ENG,maximum);
    TEST(!remove(ENG));
}

static void gearbox_records(void)
{
    Build a,b,loaded;
    Byte data[47],bad[47];
    FILE *fp;
    int k,i;
    put(ENG,maximum,sizeof(maximum));
    TEST(!build_read(1,&a));
    b=a;
    for(k=BOX_MUSCLE;k<=GEARBOX_MAX;k++) {
        b.motor.gearbox_type=k;
        TEST(!build_write(1,&b,&a));
        TEST(!build_read(1,&loaded));
        TEST(loaded.motor.gearbox_type==k);
        a=loaded;
    }
    fp=fopen(ENG,"rb");
    TEST(fp && fread(data,1,sizeof(data),fp)==sizeof(data));
    TEST(getc(fp)==EOF && !fclose(fp));
    TEST(data[5]==5 && data[44]==GEARBOX_MAX);
    for(i=0;i<47;i++) {
        memcpy(bad,data,sizeof(bad)); bad[i]^=1;
        put(ENG,bad,sizeof(bad)); failed_read(1,BUILD_BAD);
    }
    memcpy(bad,data,sizeof(bad)); bad[44]=GEARBOX_MAX+1;
    sums(bad,45); put(ENG,bad,sizeof(bad)); failed_read(1,BUILD_BAD);
    memcpy(bad,data,sizeof(bad)); bad[44]=0;
    sums(bad,45); put(ENG,bad,sizeof(bad)); failed_read(1,BUILD_BAD);
    put(ENG,data,sizeof(data));
    b=a;
    b.motor.gearbox_type=0;
    TEST(!build_write(1,&b,&a));
    verify(ENG,maximum);
    TEST(!remove(ENG));
}

/* Version 6 retains two distinct records, never the live run.
   Recompute checksums for malformed but otherwise intact payloads. */
static void quarter_records(void)
{
    Build a,b,c;
    Byte data[54],bad[53];
    FILE *fp;
    int i;
    static const Byte errors[][2]={
        {44,7},{45,0},{45,59},{45,121},{46,0},{46,49},{46,121},
        {48,24},{50,75},{39,32}
    };
    factory_build(3,&a);
    a.motor.page=VEHICLE;
    motor_tune(&a.motor,7);
    motor_tune(&a.motor,9);
    TEST(!build_write(1,&a,NULL) && !build_read(1,&b));
    TEST(b.motor.bore==87 && b.motor.stroke==87 && !b.motor.q_best);
    TEST(b.motor.size_nm==a.motor.size_nm && b.motor.size_rpm==a.motor.size_rpm);
    a.motor.gearbox_type=BOX_AUTO;
    a.motor.final_drive=FINAL_DRIVE_MIN;
    a.motor.best=420;
    a.motor.q_best=919;
    a.motor.best_trap=5601;
    a.motor.quarter=330;
    a.motor.distance=432100;
    a.motor.q_last=947;
    a.motor.last_trap=5108;
    TEST(!build_write(1,&a,&b) && !build_read(1,&c));
    TEST(c.motor.gearbox_type==BOX_AUTO && c.motor.final_drive==FINAL_DRIVE_MIN);
    TEST(c.motor.best==420 && c.motor.q_best==919 && c.motor.best_trap==5601);
    TEST(!c.motor.q_last && !c.motor.last_trap && !c.motor.distance);
    TEST(!c.motor.quarter && !c.motor.trap && !c.motor.trap_start);
    fp=fopen(ENG,"rb");
    TEST(fp && fread(data,1,sizeof(data),fp)==53 && !fclose(fp));
    TEST(data[5]==6 && data[45]==87 && data[46]==87);
    TEST(data[47]==151 && data[48]==3 && data[49]==225 && data[50]==21);
    data[53]=0;
    put(ENG,data,54); failed_read(1,BUILD_BAD);
    put(ENG,data,52); failed_read(1,BUILD_BAD);
    for (i=0;i<53;i++) {
        memcpy(bad,data,53);
        bad[i]^=1;
        put(ENG,bad,53); failed_read(1,BUILD_BAD);
    }
    for (i=0;i<(int)(sizeof(errors)/sizeof(errors[0]));i++) {
        memcpy(bad,data,53);
        bad[errors[i][0]]=errors[i][1];
        sums(bad,51);
        put(ENG,bad,53); failed_read(1,BUILD_BAD);
    }
    for (i=0;i<4;i++) {
        memcpy(bad,data,53);
        if (i==0) bad[45]=bad[46]=86; /* noncanonical stock dimensions */
        if (i==1) bad[49]=bad[50]=0;  /* missing best trap */
        if (i==2) bad[47]=bad[48]=0;  /* missing ET */
        if (i==3) bad[48]=0;          /* impossible 151-tick quarter */
        sums(bad,51);
        put(ENG,bad,53); failed_read(1,BUILD_BAD);
    }
    put(ENG,data,53);
    TEST(build_write(1,&a,&b)==BUILD_CHANGED);
    factory_build(4,&a);
    a.motor.q_best=MAX_TIME;
    a.motor.best_trap=ROAD_MAX;
    TEST(!build_write(1,&a,&c) && !build_read(1,&b));
    TEST(!b.motor.bore && !b.motor.stroke && b.motor.q_best==MAX_TIME);
    TEST(!b.motor.best && b.motor.best_trap==ROAD_MAX);
    motor_grip(&a.motor,TRACTION);
    TEST(!build_write(1,&a,&b));
    fp=fopen(ENG,"rb");
    TEST(fp && fread(data,1,sizeof(data),fp)==44 && !fclose(fp));
    TEST(data[5]==3 && !remove(ENG));
}

int main(void)
{
    TEST(!NEWDIR("SAVETEST"));
    TEST(!chdir("SAVETEST"));
    corrupt();
    saves();
    factory();
    records();
    grip_records();
    drive_records();
    gearbox_records();
    quarter_records();
#ifdef REV_W16
    w16_store_tests();
#endif
    TEST(!chdir(".."));
    TEST(!rmdir("SAVETEST"));
    puts("Save slot tests passed.");
    return 0;
}
