"""Regression checks for the 26K WAV detector. No emulator or captures needed."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
import wave

import numpy as np

import pc98pcm as pcm


class Detector(unittest.TestCase):
    def setUp(self):
        self.signal = np.zeros((pcm.RATE, 2), dtype=np.int32)

    def test_group_across_channels_and_gap(self):
        # A one-sample impulse produces three second-difference hits.
        # The next leading edge lands exactly 96 samples after the last.
        self.signal[100, 1] = 1200
        self.signal[198, 0] = -1200
        self.signal[297, 1] = 1200
        stats, starts = pcm.measure(self.signal)
        self.assertEqual(stats['large'], 2)
        self.assertEqual(starts.tolist(), [99, 296])

    def test_slope_threshold(self):
        self.signal[20, 1] = -511
        self.signal[500, 1] = 512
        stats, starts = pcm.measure(self.signal)
        self.assertEqual(stats['bend'], 1024)
        self.assertEqual(starts.tolist(), [500])
        self.assertEqual(stats['bend768'], 2)

    def test_step_threshold_without_sharp_bend(self):
        self.signal[10:17, 0] = np.cumsum([512, 1024, 1536, 2048, 1536, 1024, 512])
        self.signal[17:, 0] = self.signal[16, 0]
        stats, starts = pcm.measure(self.signal)
        self.assertLess(stats['bend'], 1024)
        self.assertEqual(starts.tolist(), [13])

    def test_signed_wav_and_clipping(self):
        with TemporaryDirectory() as directory:
            path = Path(directory) / 'levels.wav'
            self.signal[100:102, 1] = [-32768, 32767]
            with wave.open(str(path), 'wb') as stream:
                stream.setparams((2, 2, pcm.RATE, 0, 'NONE', 'PCM'))
                stream.writeframes(self.signal.astype('<i2').tobytes())
            values, _, errors = pcm.check(pcm.read(path), 'clean', None)
            self.assertEqual(values['step'], 65535)
            self.assertEqual(values['clipped'], 2)
            self.assertIn('clipping', errors)

    def test_silence_and_incomplete_audio_cannot_pass(self):
        self.assertFalse(pcm.check(self.signal, 'silent', None)[2])
        self.assertTrue(pcm.check(self.signal, 'clean', None)[2])
        self.signal[:, 0] = 500
        self.assertTrue(pcm.check(self.signal, 'clean', None)[2])
        self.assertTrue(pcm.check(self.signal, 'silent', None)[2])
        self.signal[:, 1] = 500
        self.assertIn('incomplete capture', pcm.check(self.signal, 'clean', 'demo')[2])
        self.assertTrue(pcm.check(self.signal, 'spikes', None)[2])
        self.signal[50, 1] += 3000
        self.assertFalse(pcm.check(self.signal, 'spikes', None)[2])
        self.assertTrue(pcm.check(self.signal, 'clean', None)[2])


if __name__ == '__main__':
    unittest.main()
