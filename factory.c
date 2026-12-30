#include <string.h>
#include "builds.h"

/* The first three are also available with C on the bench. Each other
   build starts with one of the same three curve and sound families. */
void factory_build(int slot, Build *out)
{
    static const char *const names[] = {
        "PUSHROD EIGHT", "TURBO SIX", "TWIN CAM FOUR", "BLOWN BIG BLOCK",
        "RALLY FIVE", "SUNDAY SINGLE", "GRAND TOURER V12", "BOOSTED TRIPLE"
    };
    static const int base[] = {0, 1, 2, 0, 1, 0, 2, 2};
    Motor *m = &out->motor;
    if (slot < 1 || slot > SLOT_COUNT) slot = 1;
    strcpy(out->name, names[slot-1]);
    motor_init(m);
    motor_preset(m, base[slot-1]);
    switch (slot) {
    case 4:  /* Big flywheel, immediate boost, long, hard cuts. */
        m->induction = 2;
        m->psi = 10;
        m->torque = 575;
        m->flywheel = 17;
        m->idle = 700;
        m->redline = 5800;
        m->exhaust = m->whine = 5;
        m->cut_ticks = 7;
        break;
    case 5:  /* Uneven pulses and audible flutter on lift. */
        m->cylinders = 5;
        m->torque = 300;
        m->flywheel = 7;
        m->idle = 1050;
        m->redline = 7600;
        m->psi = 16;
        m->firing = 1;
        m->exhaust = 5;
        m->lag = 3;
        m->cut_ticks = 3;
        break;
    case 6:
        m->cylinders = 1;
        m->torque = 100;
        m->flywheel = 20;
        m->idle = 600;
        m->redline = 4100;
        m->firing = 1;
        m->exhaust = 2;
        m->cut_ticks = 9;
        m->pops = 0;
        break;
    case 7:
        m->cylinders = 12;
        m->torque = 525;
        m->flywheel = 11;
        m->idle = 750;
        m->redline = 7800;
        m->firing = 0;
        m->exhaust = 1;
        m->soft = 1;
        m->pops = 0;
        break;
    case 8:
        m->cylinders = 3;
        m->torque = 175;
        m->flywheel = 4;
        m->idle = 1200;
        m->redline = 8200;
        m->induction = 1;
        m->psi = 18;
        m->lag = 1;
        m->bov = 1;
        m->whine = 5;
        m->cut_ticks = 2;
        break;
    }
}
