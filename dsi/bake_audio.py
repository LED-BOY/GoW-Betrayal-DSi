#!/usr/bin/env python3
"""Render the supplied K800i JAR's MIDI into mono PCM for the DSi."""

import argparse
from array import array
from pathlib import Path
import subprocess
import sys
import tempfile
import wave

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "psp"))
from bake_timgm import RATE, duration, hash_midi, midi_assets

MAX_PCM_BYTES = 2 * 1024 * 1024


def mono_pcm(wav_path, frames):
    with wave.open(str(wav_path), "rb") as wav:
        if wav.getframerate() != RATE or wav.getsampwidth() != 2 or wav.getnchannels() != 2:
            raise ValueError("Expected stereo 16-bit PCM from FluidSynth")
        stereo = array("h", wav.readframes(frames))
    if sys.byteorder != "little":
        stereo.byteswap()
    mono = array("h", ((left + right) // 2 for left, right in zip(stereo[::2], stereo[1::2])))
    # Match the MIDI boundary, and avoid sharp edges when the hardware restarts a clip.
    mono.extend([0] * (frames - len(mono)))
    fade = min(RATE // 200, len(mono) // 2)
    for i in range(fade):
        mono[i] = mono[i] * i // fade
        mono[-1 - i] = mono[-1 - i] * i // fade
    if not any(mono):
        raise ValueError("FluidSynth returned a silent render")
    if sys.byteorder != "little":
        mono.byteswap()
    return mono.tobytes()


def bake(jar, soundfont, game_folder, fluidsynth):
    tracks = list(midi_assets(jar))
    if len(tracks) != 11:
        raise ValueError("Expected the 11 MIDI tracks in the K800i build")
    cache = game_folder / "audio"
    cache.mkdir(parents=True, exist_ok=True)
    seen = set()
    with tempfile.TemporaryDirectory() as work:
        midi_path = Path(work) / "track.mid"
        wav_path = Path(work) / "track.wav"
        for bank, index, midi in tracks:
            frames = (duration(midi) + 1) & ~1  # Whole 32-bit sound-channel words.
            if not 0 < frames * 2 <= MAX_PCM_BYTES:
                raise ValueError(f"Track is too long for the DSi PCM buffer ({bank}:{index})")
            name = f"{hash_midi(midi):08x}-{len(midi)}.pcm"
            if name in seen:
                raise ValueError(f"Duplicate MIDI fingerprint in {bank}:{index}")
            seen.add(name)
            midi_path.write_bytes(midi)
            subprocess.run(
                [fluidsynth, "-n", "-i", "-q", "-g", "0.25", "-r", str(RATE), "-F",
                 str(wav_path), str(soundfont), str(midi_path)],
                check=True,
            )
            pcm = mono_pcm(wav_path, frames)
            tmp = cache / (name + ".tmp")
            tmp.write_bytes(pcm)
            tmp.replace(cache / name)
            print(f"{bank}:{index}  {frames / RATE:.2f} s  {name}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("jar", type=Path)
    parser.add_argument("soundfont", type=Path)
    parser.add_argument("game_folder", type=Path)
    parser.add_argument("--fluidsynth", default="fluidsynth")
    args = parser.parse_args()
    bake(args.jar, args.soundfont, args.game_folder, args.fluidsynth)
