"""Run with python3 tests/effects.py. No sound device or DOS build needed."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import effects


def power(samples):
    return sum(x*x for x in samples) / len(samples)


def bursts(samples, threshold):
    # Compare the spacing of attacks in 8 ms windows, independent of phase.
    starts = []
    loud = False
    for i in range(0, len(samples), 64):
        above = power(samples[i:i+64]) > threshold**2
        if above and not loud:
            starts.append(i)
        loud = above
    return [b-a for a, b in zip(starts, starts[1:])]


def check():
    offsets, pcm = effects.render()
    assert (offsets, pcm) == effects.render()
    assert effects.RATE == 8000
    assert offsets == [0, 0, 3040, 3680, 4192, 5696, 7200]
    assert offsets[-1] == len(pcm)
    clips = []
    for a, b in zip(offsets[1:], offsets[2:]):
        samples = [x-128 for x in pcm[a:b]]
        assert samples[0] == samples[-1] == 0
        assert max(map(abs, samples)) <= 60
        assert abs(sum(samples)) < len(samples)  # DC below one DAC step
        assert 7**2 < power(samples) < 20**2
        clips.append(samples)

    crank, shift, pop, hiss, flutter = clips
    strokes = bursts(crank, 15)
    assert len(strokes) >= 3 and strokes[-1] < strokes[0]
    assert power(shift[144:240]) > 2*power(shift[72:144])
    assert power(pop[:128]) > 10*power(pop[-128:])
    assert not bursts(hiss, 8)
    gaps = bursts(flutter, 8)
    assert len(gaps) == 3 and gaps[0] < gaps[1] < gaps[2]
    print("Sound Blaster DMA layout, levels and effect envelopes passed.")


if __name__ == '__main__':
    check()
