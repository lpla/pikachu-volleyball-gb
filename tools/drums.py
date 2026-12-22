"""Recover a small kit from the repeated hits of the supplied bgm.mp3.

A single slice would play bits of the melody during every rally. At the
same drum hit the accompaniment varies but the drum's phase repeats.
Align the attacks at the MP3 sample rate, then average complex spectra.
Only the asset converter uses NumPy and SciPy. A normal build reads
the packed bank directly.
"""

from pathlib import Path
import subprocess
import sys

import numpy as np
from scipy import signal

RATE = 44100
SIXTEENTH = RATE // 10
FIRST = round(0.042 * RATE)
SAMPLES = 8192
# Offsets in sixteenths from the initial G. Some repeated samples start
# 438 samples later (about 10 ms). The high-frequency transient provides
# the alignment mark even for a kick layered with a closed hat.
LATE = 438


def read_song(path):
    raw = subprocess.check_output(
        [
            "ffmpeg",
            "-v",
            "error",
            "-i",
            str(path),
            "-ac",
            "1",
            "-ar",
            str(RATE),
            "-f",
            "s16le",
            "-",
        ]
    )
    return np.frombuffer(raw, dtype="<i2").astype(float) / 32768


def recover(song, on_time, late, cutoff):
    starts = [FIRST + i * SIXTEENTH for i in on_time]
    starts += [FIRST + i * SIXTEENTH + LATE for i in late]
    clips = np.stack([song[i - 512 : i + 10 * SIXTEENTH + 512] for i in starts])
    window = {"nperseg": 1024, "noverlap": 768}
    f, _, spectra = signal.stft(clips, RATE, **window)
    mean = spectra.mean(axis=0)
    power = (np.abs(spectra) ** 2).mean(axis=0)
    # Independent notes leave about 1/N of their power in the mean.
    # Fade bins near this floor instead of applying an audible hard gate.
    coherence = abs(mean) ** 2 / (power + 1e-12)
    support = np.clip((coherence - 1 / len(starts)) * 2.5, 0, 1)
    support[f < cutoff] = 0
    _, hit = signal.istft(mean * support, RATE, **window)
    return hit[512 : 512 + 10 * SIXTEENTH]


def kit(song):
    # Different chords, both octaves of the bass, and the final refrain
    # keep any one pitched note from dominating the estimate.
    # fmt: off
    kick = recover(
        song,
        [55, 73, 89, 103, 121, 124, 135, 151, 167, 185, 201, 215,
         231, 233, 249, 311, 345],
        [71, 100, 137, 199, 204, 217, 247, 313, 343],
        0,
    )
    hat = recover(
        song,
        [56, 72, 104, 152, 168, 184, 232],
        [40, 88, 120, 200, 344],
        850,
    )
    backbeat = recover(
        song,
        [38, 42, 50, 62, 66, 74, 78, 86, 90, 98, 110, 118,
         130, 134, 146, 162, 174, 178, 190, 198, 202, 214, 226, 238,
         246, 250, 262, 274, 286, 294, 298, 310, 322, 330, 334, 342,
         346, 358, 366, 370, 378, 386, 394, 398, 410],
        [34, 46, 58, 70, 82, 94, 106, 126, 142, 150, 154, 166,
         170, 182, 186, 194, 230, 234, 242, 266, 278, 284, 290, 302,
         326, 338, 362, 382, 390, 402, 414],
        100,
    )
    crash = recover(
        song,
        [26, 32, 96, 128, 256, 352],
        [64, 272, 320, 384],
        0,
    )
    # fmt: on

    # Stop before the next downbeat. Use the same single hit for the
    # three snare strokes at 2.40, 2.47 and 2.54 seconds.
    def tail(x, end):
        return x * np.clip((end - np.arange(len(x)) / RATE) / 0.025, 0, 1)

    kick = tail(kick, 0.100)
    # Much of the hat is above the 4096 Hz cutoff. Keep its weaker
    # in-band transient above the quantization floor.
    hat = tail(hat, 0.095)
    backbeat = tail(backbeat, 0.165)
    snare = tail(backbeat - hat, 0.095)
    crash = kick + tail(crash - kick, 0.19)
    roll = (
        0.68 * snare
        + np.roll(snare, round(0.07 * RATE))
        + np.roll(snare, round(0.14 * RATE))
    )
    return [
        kick,
        kick + hat,
        backbeat,
        3 * hat,
        snare,
        crash,
        crash - kick + snare,
        crash + snare,
        roll,
    ]


def pack(hits):
    # Start on a page boundary. Eight short hits use three pages each.
    # The closing slot gets a fourth page for the longer snare roll.
    # Address bit 13 selects the half-volume copy used under an effect.
    bank = bytearray([0x88] * 8192)
    for slot, hit in enumerate(hits):
        wave = signal.resample_poly(hit, SAMPLES, RATE)[:2048]
        level = np.clip(np.rint(8 - 16 * wave), 0, 15).astype(np.uint8)
        packed = bytes(level[::2] * 16 + level[1::2]).rstrip(b"\x88")
        start = slot * 768
        limit = 1024 if slot == 8 else 768
        if not 0 < len(packed) < limit:
            raise ValueError(f"Check the tail of drum {slot}")
        bank[start : start + len(packed)] = packed
    half = bytes((value & 0xEE) >> 1 for value in bank)
    bank.extend(half)
    return bank


if __name__ == "__main__":
    mp3 = Path(sys.argv[1]) / "src/resources/assets/sounds/bgm.mp3"
    Path("build/drums.bin").write_bytes(pack(kit(read_song(mp3))))
