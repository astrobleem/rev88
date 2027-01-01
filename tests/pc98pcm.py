"""Check raw DOSBox-X DX-CAPTURE /A WAVs from the native PC-98 F7 build."""
import argparse
from pathlib import Path
import wave

import numpy as np

RATE = 48000
GAP = RATE // 500  # Merge the two edges of a click and nearby ringing (2 ms).


def read(path):
    with wave.open(str(path), 'rb') as wav:
        if (wav.getframerate(), wav.getsampwidth(), wav.getnchannels(),
                wav.getcomptype()) != (RATE, 2, 2, 'NONE'):
            raise ValueError('expected a 48 kHz stereo signed 16-bit PCM WAV')
        size = wav.getnframes()
        buf = wav.readframes(size)
    if len(buf) != 4 * size or size < RATE:
        raise ValueError('short or truncated capture')
    # Widen before differencing. Never average stereo channels or normalize.
    return np.frombuffer(buf, dtype='<i2').reshape(-1, 2).astype(np.int32)


def groups(hits):
    i = np.flatnonzero(hits)
    return i[np.r_[True, np.diff(i) > GAP]] if i.size else i


def measure(x):
    """All channels, counting simultaneous edges once. Times use the center
    sample for a second difference and the later sample for a first difference.
    """
    d = np.diff(x, axis=0)
    step = np.abs(d).max(axis=1)
    bend = np.abs(np.diff(d, axis=0)).max(axis=1)
    flags = step >= 2048
    flags[:-1] |= bend >= 1024
    return {
        'frames': len(x),
        'peak': int(np.abs(x).max()),
        'rms': round(float(np.sqrt(np.mean(np.square(x, dtype=np.float64)))), 2),
        'clipped': int(np.count_nonzero((x == -32768) | (x == 32767))),
        'step': int(step.max()),
        'bend': int(bend.max()),
        'large': len(groups(flags)),
        'bend768': len(groups(bend >= 768)),
        'bend512': len(groups(bend >= 512)),
    }, groups(flags) + 1


def check(x, expected, case):
    values, starts = measure(x)
    failures = []
    if case and len(x) < (14 if case == 'demo' else 23) * RATE:
        failures.append('incomplete capture')
    if expected == 'silent':
        if values['peak']:
            failures.append('nonzero muted audio')
    else:
        if values['clipped']:
            failures.append('clipping')
        if np.any(np.sqrt(np.mean(np.square(x, dtype=np.float64), axis=0)) < 250):
            failures.append('missing or unexpectedly quiet channel')
        if case:
            # Verify activity throughout the test, including the end of the pull.
            for t in range(1, 13 if case == 'demo' else 22):
                block = x[t*RATE:(t+1)*RATE]
                if len(block) < RATE or np.any(np.abs(block).max(axis=0) < 500):
                    failures.append('missing audio at %d s' % t)
                    break
        if case == 'profile' and len(x) >= 23 * RATE:
            # Default V8 idle, held soft limiter, then Turbo Six. Allow
            # dominant harmonics to differ between normal and grit builds.
            for start, end, lo, hi in ((1.4, 4.9, 30, 100), (7.7, 10.6, 195, 650),
                                       (19.4, 20.55, 85, 380)):
                y = x[round(RATE*start):round(RATE*end), 0]
                hz = np.argmax(np.abs(np.fft.rfft(y * np.hanning(len(y))))) * RATE / len(y)
                if not lo <= hz <= hi:
                    failures.append('check scripted inputs at %g s (%.1f Hz)' % (start, hz))
        if (expected == 'clean' and len(starts)) or (expected == 'spikes' and not len(starts)):
            failures.append('unexpected large-event count')
    return values, starts, failures


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('wavs', type=Path, nargs='+')
    parser.add_argument('--case', choices=['demo', 'profile'])
    parser.add_argument('--expect', choices=['clean', 'silent', 'spikes'], default='clean')
    parser.add_argument('--times', action='store_true')
    args = parser.parse_args()
    failed = False
    for path in args.wavs:
        try:
            values, starts, failures = check(read(path), args.expect, args.case)
        except (OSError, wave.Error, ValueError, EOFError) as exc:
            print(path, 'FAIL', exc)
            failed = True
            continue
        print(path, ' '.join('%s=%s' % pair for pair in values.items()),
              'FAIL ' + ', '.join(failures) if failures else 'PASS')
        if args.times and len(starts):
            print('seconds', ' '.join('%.6f' % (i / RATE) for i in starts))
        failed |= bool(failures)
    return int(failed)


if __name__ == '__main__':
    raise SystemExit(main())
