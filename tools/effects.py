"""Bake short original 8-bit, 8 kHz mechanical effects for the SB DSP."""
from math import exp, sin, pi
from pathlib import Path
from random import Random

def render():
    noise = Random(88)
    pcm, offsets = [], [0, 0]
    for kind, length in enumerate((3040, 640, 512, 1504, 1504)):
        lp = 0
        for n in range(length):
            t = n/8000
            r = noise.random()*2-1
            lp += 0.36*(r-lp)
            if kind == 0:
                phase = 2*pi*(61*t+57*t*t)
                strike = exp(-((t*12) % 1)*7)
                s = (0.3*sin(phase + 1.6*sin(phase*3)) + strike*(0.6*r+0.6*sin(phase*5)))
            elif kind == 1:
                s = exp(-t*65)*(sin(2*pi*(181*t-810*t*t))+0.45*r)
                if n>220:
                    s += 0.52*exp(-(n-220)/95)*(sin(2*pi*511*t)+r*0.5)
            elif kind == 2:
                s = exp(-t*58)*(1.07*lp+0.62*sin(2*pi*(130*t-830*t*t))+0.47*r)
            else:
                s = exp(-t*12)*(r-lp)*1.15
                if kind == 4:
                    s *= 0.55+0.45*sin(2*pi*22*t)
            s *= min(1, n/12, (length-1-n)/100)
            pcm.append(128+max(-60,min(60,round(46*s))))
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
