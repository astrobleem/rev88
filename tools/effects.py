"""Bake five original, unsigned 8-bit mono effects for the Sound Blaster."""
from cmath import rect
from math import exp, pi, sin, sqrt, tanh
from pathlib import Path
from random import Random

RATE = 8000
TURN = 2*pi


class Resonator:
    """Damped resonator with a moving center and fixed bandwidth in Hz."""
    def __init__(self, width):
        self.decay = exp(-pi*width/RATE)
        self.gain = sqrt(2*(1 - self.decay**2))
        self.state = 0j

    def __call__(self, sample, hz):
        self.state = self.state*rect(self.decay, TURN*hz/RATE) + self.gain*sample
        return self.state.imag


def crank(noise):
    # The pinion speeds up between compression strokes and bogs down on each.
    motor, clutch = Resonator(400), Resonator(630)
    phase = 0
    for i in range(3040):
        t = i/RATE
        stroke = (9*t + 10*t*t) % 1
        drag = exp(-4*stroke)*min(1, stroke*22)
        phase += TURN*(85 + 125*t)*(1 - .35*drag + .04*noise.uniform(-1, 1))/RATE
        r = noise.uniform(-1, 1)
        mesh = sin(5*phase + .4*sin(2*phase)) + .55*sin(10*phase)
        thump = drag*(1.21*sin(phase) + 1.65*motor(r, 410) + .44*r)
        solenoid = exp(-144*t)*(sin(TURN*233*t) + r)
        yield solenoid + .32*mesh + .16*sin(2*phase) + thump + .35*clutch(r, 1430)


def shift(noise):
    # Linkage click, then a deeper transmission knock 18 ms later.
    case = Resonator(540)
    for i in range(640):
        t = i/RATE
        ring = case(noise.uniform(-1, 1), 1850)
        s = exp(-145*t)*(.94*ring + .68*sin(TURN*766*t))
        u = t - .018
        if u >= 0:
            s += exp(-74*u)*sin(TURN*(162*u - 595*u*u))
            s += min(1, 980*u)*exp(-126*u)*(.61*sin(TURN*414*u) + .88*ring)
        yield s


def pop(noise):
    # A sharp pressure front and reflection ride over a falling exhaust note.
    pipe, crack = Resonator(260), Resonator(1150)
    for i in range(512):
        t = i/RATE
        r = noise.uniform(-1, 1)
        front = exp(-185*t)
        if t > .011:
            front += .32*exp(-260*(t - .011))
        body = sin(TURN*(73*t + .93*(1 - exp(-125*t))))
        yield front*1.88*crack(r, 1950) + exp(-53*t)*(.96*body + .76*pipe(r, 398))


def vent(noise, flutter):
    # As the compressor slows, each surge comes later and excites a lower
    # intake resonance. A freely venting valve gives one long discharge.
    pipe, air = Resonator(100), Resonator(840)
    phase = whine = 0
    for i in range(1504):
        t = i/RATE
        pressure = exp(-8*t)
        whine += TURN*(730 + 1130*pressure)/RATE
        r = noise.uniform(-1, 1)
        if flutter:
            phase = (phase + (10 + 19*pressure)/RATE) % 1
            pulse = min(1, phase*17)*exp(-4*phase)
            hiss = .45*air(r, 1460 + 800*pressure)
            tone = pipe(r, 390 + 520*pressure + 360*pulse)
            yield pressure*pulse*(tone + hiss + .22*sin(whine))
        else:
            hiss = air(r, 990 + 1510*pressure)
            tone = .51*pipe(r, 490 + 1070*pressure)
            yield min(1, t*87)*pressure*(hiss + tone + .17*sin(whine))


def render():
    # Keep the 7,200-byte DMA bank in FX_* order from fm.h. Independent
    # seeds let one effect change without changing the rest of the bank.
    effects = ((crank(Random(88)), .48), (shift(Random(89)), 1.02),
               (pop(Random(90)), .92), (vent(Random(91), False), .68),
               (vent(Random(92), True), 2.05))
    pcm, offsets = [], [0, 0]
    for source, gain in effects:
        samples = list(source)
        for i, sample in enumerate(samples):
            # Return to DAC midpoint at both ends and leave headroom for FM.
            fade = min(1, i/5, (len(samples)-1-i)/64)
            pcm.append(128 + round(60*fade*tanh(sample*gain)))
        offsets.append(len(pcm))
    return offsets, pcm


if __name__ == '__main__':
    starts, samples = render()
    with Path('build/effects.h').open('w') as out:
        out.write('static const unsigned offsets[] = {'+', '.join(map(str,starts))+'};\n')
        out.write('static const unsigned char __far pcm[] = {\n')
        for i in range(0,len(samples),24):
            out.write(','.join(map(str,samples[i:i+24]))+',\n')
        out.write('};\n')
