"""Build the short pressure responses used by the 386 exhaust mixer."""
from math import exp, pi, sin, tanh
from pathlib import Path

RATE = 12500


def response(size, bank, open_pipe):
    # Individual exhaust strokes, never a running motor or an RPM loop.
    # Longer runners and the opposite collector delay the reflected front.
    freq = (173, 132, 101, 78)[size]*(.92 if bank else 1.03)
    delay = (14 + 5*size + 9*bank) / RATE
    def front(t):
        if t < 0:
            return 0
        ring = sin(2*pi*(freq*t + .095*(1-exp(-820*t))))*exp(-218*t)
        bark = .37*sin(2*pi*(freq*3.1*t))*exp(-418*t)
        edge = (.20+.51*open_pipe)*sin(2*pi*(540+freq*2)*t)*exp(-1340*t)
        return ring + bark + edge

    data = []
    for i in range(160):
        t = i/RATE
        v = front(t) - .41*front(t-delay) + .31*front(t-2.15*delay)
        data.append(v * min(1,(159-i)/36))
    # Remove DC before quantizing so the baseline stays close to center.
    dc = sum(data) / len(data)
    return [round(76*(x-dc)) for x in data]


def table(f, kind, name, values):
    print('static const', kind, 'PCM_FAR', name, '= {', file=f)
    for i in range(0, len(values), 24):
        print(','.join(map(str, values[i:i+24]))+',', file=f)
    print('};', file=f)


if __name__ == '__main__':
    with Path('build/pulse.h').open('w') as out:
        pulses = [x for size in range(4) for bank in range(2)
                  for opened in range(2) for x in response(size,bank,opened)]
        assert min(pulses)>=-127 and max(pulses)<=127
        table(out, 'signed char', 'pressure[]', pulses)
        table(out, 'signed char', 'rotor[]',
              [round(90*sin(2*pi*i/256)+22*sin(6*pi*i/256)) for i in range(256)])
        table(out, 'unsigned char', 'shape[]',
              [128+round(109*tanh(x/194)) for x in range(-512,512)])
