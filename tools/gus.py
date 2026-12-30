"""Generate small, signed 8-bit GF1 loops. All timbres are procedural."""
from math import exp, pi, sin, tanh
from pathlib import Path
from random import Random

TURN = 2*pi
# With 14 hardware voices, 44100 / 512 is almost exactly 86. Using this
# many samples per bank pulse lets a 16-bit DOS shift replace a division.
STEP = 86


def pipe(firing, side):
    # Four bank pulses in one cycle. Each pressure front excites the pipe
    # and its shorter reflections. Keep the banks related in mono while
    # allowing the two sides to produce different firing rhythms.
    onset = ((0, 1, 2, 3), (0, .79, 2, 2.85), (0, .5, 2, 3))[firing]
    lag = (.12, .23, .52)[firing]
    if firing == 2 and side:
        onset = (.5, 1, 2, 3)
    freq = 1.19 + side*.07
    for i in range(4*STEP):
        v = 0
        for n, angle in enumerate(onset):
            t = (i/STEP-angle-lag*side) % 4
            ring = exp(-3.7*t)*sin(TURN*freq*t)
            edge = exp(-8*t)*sin(TURN*3.25*t)
            v += (1,.78,1.05,.9)[n]*(2.4*ring+.62*edge)
        yield tanh(v)


def texture(air):
    # Periodic filtered noise in the intake and at the tailpipe. Use
    # different prime lengths and clock rates so they drift independently.
    rng = Random(988+air)
    data = [rng.uniform(-1, 1) for _ in range(1297 if air else 1259)]
    for i, x in enumerate(data):
        t = TURN*i/len(data)
        low = sum(data[i-j] for j in range(7))*.3
        if air:
            yield (.7+.3*sin(7*t))*(.38*x+.91*low)
        else:
            yield (.7+.3*sin(11*t))*(x-.85*low+.3*sin(23*t))


def whine(gear):
    for i in range(STEP):
        t = TURN*i/STEP
        if gear:
            yield sin(2*t)+.41*sin(4*t)+.24*sin(7*t)
        else:
            yield sin(4*t)+.21*sin(8*t)+.17*sin(3*t)


def render():
    clips = [pipe(f,s) for f in range(3) for s in range(2)]
    clips += [texture(True), texture(False), whine(False), whine(True)]
    offsets, bank = [0], []
    for clip in clips:
        samples = list(clip)
        dc = sum(samples)/len(samples)
        scale = 100/max(abs(x-dc) for x in samples)
        signed = [round((x-dc)*scale) for x in samples]
        # End address holds a copy of the first sample for interpolation.
        bank.extend(signed + [signed[0]])
        offsets.append(len(bank))
    return offsets, bank


if __name__ == '__main__':
    starts, samples = render()
    with Path('build/gusbank.h').open('w') as out:
        out.write('static const unsigned loop_start[] = {'+
                  ', '.join(map(str, starts))+'};\n')
        out.write('static const signed char GUS_FAR loops[] = {\n')
        for i in range(0,len(samples),24):
            out.write(','.join(map(str,samples[i:i+24]))+',\n')
        out.write('};\n')
