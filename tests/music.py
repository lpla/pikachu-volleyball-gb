"""Compare six seconds of BGM in a SameBoy recording to the local reference.
Optional test only. Requires FFmpeg, NumPy and SciPy.
"""
import json
from pathlib import Path
import subprocess
import sys
import numpy as np
from scipy import signal

rate = 32768
track = Path(sys.argv[1]) / 'src/resources/assets/sounds/bgm.mp3'
raw = subprocess.check_output(['ffmpeg', '-v', 'error', '-i', str(track),
                               '-ar', str(rate), '-ac', '1', '-f', 's16le', '-'])
target = np.frombuffer(raw, '<i2').astype('float64')[:rate*6]
recording = np.fromfile(sys.argv[2], '<i2').astype('float64')[::2]
delay = int(np.argmax(abs(signal.correlate(recording, target, mode='valid', method='fft'))))
clip = recording[delay:delay+len(target)]
filtered = signal.sosfilt(signal.butter(6,3700,fs=rate,output='sos'),
                          np.stack([target, clip]),axis=-1)
result = {
    'model': 'DMG-B',
    'rate': rate,
    'seconds': 6,
    'start_sample': delay,
    'correlation': float(np.corrcoef(target, clip)[0,1]),
    'correlation_3700_hz': float(np.corrcoef(filtered)[0,1]),
    'peak_i16': int(max(abs(clip))),
}
print(json.dumps(result, indent=2))
if result['correlation_3700_hz'] < .89 or result['peak_i16'] >= 32767:
    sys.exit('Music regression')
