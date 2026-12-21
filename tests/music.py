"""Measure one complete loop of the original music on the unmodified ROM.

The cartridge outputs mono on both sides. Work on one channel at the capture
rate, without normalizing the recording before checking its digital peak.
"""
import json
from pathlib import Path
import subprocess
import sys

import numpy as np
from scipy import signal


RATE = 32768
SAMPLES_PER_PACKET = 32 * (RATE // 8192)


def compare(target, recording):
    # The boot time differs by model. Locate the music once, using the
    # introduction. Never realign individual notes or stretch the track.
    intro = target[:6 * RATE]
    delay = int(np.argmax(signal.correlate(recording[:8 * RATE], intro,
                                           mode='valid', method='fft')))
    clip = recording[delay:delay + len(target)]
    # The final packet may have up to 31 samples of zero padding at 8192 Hz.
    packets = (len(target) + SAMPLES_PER_PACKET - 1) // SAMPLES_PER_PACKET
    loop = delay + packets * SAMPLES_PER_PACKET
    if len(recording) < loop + RATE:
        sys.exit('Missing the first second after the loop point')

    # A quiet passage exposes a once-per-sample alternation that is
    # easy to miss in a single song-wide score. Measure AC, since a
    # constant four-bit DAC code can yield a nonzero recording baseline.
    rest = slice(round(.60 * RATE), round(.80 * RATE))
    if target[rest].std() >= intro.std() * .003:
        sys.exit('The reference no longer has the expected rest')
    rest_ratio = clip[rest].std() / max(1, clip[:len(intro)].std())

    # Use the same filter on both signals. Fit just one amplitude and
    # offset, leaving quantization, timing and distortion in the residual.
    band = signal.butter(6, [80, 3700], btype='bandpass', fs=RATE, output='sos')
    x, y = signal.sosfilt(band, np.stack((target, clip)))
    x -= x.mean()
    y -= y.mean()
    projected = x * ((x * y).sum() / (x * x).sum())
    return {
        'rate': RATE,
        'seconds': len(target) / RATE,
        'start_sample': delay,
        'correlation': float(np.corrcoef(target, clip)[0, 1]),
        'band_correlation': float(np.corrcoef(x, y)[0, 1]),
        'band_signal_to_error_db': float(20 * np.log10(
            projected.std() / (y - projected).std())),
        'rest_ac_ratio': float(rest_ratio),
        'loop_correlation': float(np.corrcoef(
            target[:RATE], recording[loop:loop + RATE])[0, 1]),
        'peak_i16': int(np.abs(clip).max()),
    }


def main():
    reference, path, model = sys.argv[1:]
    track = Path(reference) / 'src/resources/assets/sounds/bgm.mp3'
    raw = subprocess.check_output(['ffmpeg', '-v', 'error', '-i', str(track),
                                   '-ar', str(RATE), '-ac', '1', '-f', 's16le', '-'])
    target = np.frombuffer(raw, '<i2').astype('float64')
    recording = np.fromfile(path, '<i2')[::2].astype('float64')
    result = dict(model=model, **compare(target, recording))
    print(json.dumps(result, indent=2))
    if not (result['rest_ac_ratio'] < .005 and result['peak_i16'] < 32767 and
            result['band_correlation'] > .94 and result['loop_correlation'] > .85):
        sys.exit('Music regression on ' + model)


if __name__ == '__main__':
    main()
