"""Generate the direct firmware's non-musical 441 Hz speaker check."""
import argparse
import math
from pathlib import Path
import struct

OUTPUT = Path(__file__).resolve().parents[1] / "main" / "tone.raw"
RATE = 44100
FRAMES = 6 * RATE
FADE = RATE // 4


def tone():
    # 100 samples per period at 44.1 kHz. The RAOP sender applies its own
    # two-second fade-in and divides by four, leaving a peak of -30 dBFS.
    period = [round(4096 * math.sin(math.tau * i / 100)) for i in range(100)]
    pcm = bytearray()
    for i in range(FRAMES):
        sample = round(period[i % 100] * min(FADE, FRAMES - 1 - i) / FADE)
        pcm.extend(struct.pack("<hh", sample, sample))
    return pcm


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="verify without writing")
    if parser.parse_args().check:
        if OUTPUT.read_bytes() != tone():
            raise SystemExit("tone.raw does not match the 441 Hz test signal")
    else:
        OUTPUT.write_bytes(tone())
