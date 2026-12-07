"""Makes the notification sounds of Megazillo's firmware (zilloscope_speaker in megazillo-waveshare.yaml): short chimes
synthesized here, so that they are ours to publish. 16-bit mono WAV at 16 kHz, a few kilobytes each. Each starts
with 0.4 s of silence: the amplifier, switched on as the player starts, takes that long to wake, and a file built into
the firmware starts at once (a URL has its download first).

    python3 make_sounds.py
"""
import math
import struct
import wave
from pathlib import Path

RATE = 16000
LEAD = 0.4  # s of silence first, for the amplifier

# (frequency in Hz, start in s, length in s) for each note of a sound
SOUNDS = {
    "info": [(1046.5, 0.0, 0.35)],                                        # one soft C6
    "warning": [(880.0, 0.0, 0.18), (880.0, 0.22, 0.25)],                 # two A5
    "alert": [(1318.5, 0.0, 0.16), (1046.5, 0.16, 0.16), (1318.5, 0.32, 0.3)],  # E6 C6 E6
}


def render(notes, volume=0.5):
    length = LEAD + max(start + duration for _, start, duration in notes) + 0.05
    samples = [0.0] * int(length * RATE)
    for frequency, start, duration in notes:
        first = int((LEAD + start) * RATE)
        for i in range(int(duration * RATE)):
            t = i / RATE
            envelope = min(1.0, t / 0.005) * math.exp(-5.0 * t / duration)  # a quick attack, a bell's decay
            samples[first + i] += volume * envelope * math.sin(2 * math.pi * frequency * t)
    return b"".join(struct.pack("<h", max(-32767, min(32767, round(s * 32767)))) for s in samples)


for name, notes in SOUNDS.items():
    with wave.open(str(Path(__file__).with_name(f"{name}.wav")), "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(render(notes))
