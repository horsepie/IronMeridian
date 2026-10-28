#!/usr/bin/env python3
"""Procedural sound effect generator for Iron Meridian.

Synthesizes Robotron/Defender/ZX Spectrum-style arcade SFX using pure Python.
Square waves, noise bursts, fast attacks, and lo-fi bitcrunch for a crisp,
retro arcade character. Outputs 16-bit mono 22050 Hz WAV files.

Sounds generated:
  shoot_1, shoot_2     - Laser "pew" (square wave sweep + noise burst)
  explosion_1, explosion_2 - Sub-bass square + harsh noise crunch
  pickup_1, pickup_2   - Square wave ascending arpeggio chime
  hit_1, hit_2         - Square wave impact click with body
  debris_hit_1, debris_hit_2 - Gritty square wave dust/gravel impact
"""

import math
import struct
import wave
import os
import random

SAMPLE_RATE = 22050
BITS = 16
CHANNELS = 1


def clamp_sample(v):
    """Clamp a float to 16-bit signed PCM range."""
    if v > 32767:
        return 32767
    if v < -32768:
        return -32768
    return int(v)


def bitcrush(samples, bits):
    """Reduce effective bit depth for lo-fi ZX Spectrum character."""
    if bits >= 16:
        return samples
    levels = 2 ** bits
    step = 2.0 / levels
    out = []
    for s in samples:
        q = round((s + 1.0) / step) * step - 1.0
        out.append(max(-1.0, min(1.0, q)))
    return out


def write_wav(path, samples):
    """Write a list of float samples (-1.0 to 1.0) as 16-bit mono WAV."""
    pcm = b"".join(struct.pack("<h", clamp_sample(s * 32767.0)) for s in samples)
    with wave.open(path, "wb") as w:
        w.setnchannels(CHANNELS)
        w.setsampwidth(BITS // 8)
        w.setframerate(SAMPLE_RATE)
        w.writeframes(pcm)


def noise(seed, length_samples):
    """Generate white noise using a simple LCG."""
    state = seed
    out = []
    for _ in range(length_samples):
        state = (state * 1103515245 + 12345) & 0x7fffffff
        out.append((state / 0x7fffffff) * 2.0 - 1.0)
    return out


def lin_env(length_samples, attack_frac, release_frac):
    """Linear attack-release envelope."""
    attack = max(1, int(length_samples * attack_frac))
    release_start = int(length_samples * (1.0 - release_frac))
    out = []
    for i in range(length_samples):
        if i < attack:
            out.append(i / attack)
        elif i < release_start:
            out.append(1.0)
        else:
            out.append(max(0.0, 1.0 - (i - release_start) / max(1, length_samples - release_start)))
    return out


def square_wave(freq, length_samples):
    """Square wave at given frequency."""
    out = []
    for i in range(length_samples):
        phase = (freq * i / SAMPLE_RATE) % 1.0
        out.append(1.0 if phase < 0.5 else -1.0)
    return out


def mix(*tracks):
    """Sum multiple tracks sample-by-sample."""
    length = max(len(t) for t in tracks)
    out = [0.0] * length
    for track in tracks:
        for i in range(len(track)):
            out[i] += track[i]
    return out


def apply_env(samples, env):
    """Multiply samples by envelope."""
    n = min(len(samples), len(env))
    return [samples[i] * env[i] for i in range(n)] + samples[n:]


def generate_shoot(pitch_offset):
    """Laser shot: square wave frequency sweep + sharp noise burst.
    
    Fast attack, quick decay - crisp "pew" with Robotron character.
    """
    dur = 0.09
    n = int(SAMPLE_RATE * dur)
    start_freq = 1200.0 + pitch_offset * 300.0
    end_freq = 300.0 + pitch_offset * 150.0
    samples = []
    for i in range(n):
        t = i / n
        freq = start_freq + (end_freq - start_freq) * (t ** 0.7)
        phase = (freq * i / SAMPLE_RATE) % 1.0
        tone = 1.0 if phase < 0.5 else -1.0
        tone *= 0.5
        # Sharp noise burst at the start
        nz = noise(42 + i, n)[i] * 0.25 if i < n // 4 else 0.0
        samples.append((tone + nz) * (1.0 - t * 0.5))
    env = lin_env(n, 0.02, 0.5)
    return bitcrush(apply_env(samples, env), 12)


def generate_explosion(rumble_freq, noise_amount):
    """Explosion: square wave sub-bass + harsh noise crunch.
    
    Crunchy, destructive sound with fast onset and slow decay.
    """
    dur = 0.45
    n = int(SAMPLE_RATE * dur)
    nz = noise(777, n)
    rumble = square_wave(rumble_freq, n)
    samples = []
    for i in range(n):
        # Harsh noise dominates, rumble adds body
        samples.append((nz[i] * noise_amount + rumble[i] * 0.35) * math.exp(-i / n * 2.0))
    env = lin_env(n, 0.01, 0.85)
    return bitcrush(apply_env(samples, env), 10)


def generate_pickup(base_freq):
    """Pickup: square wave ascending arpeggio chime.
    
    Bright, crisp, three-note ascending sequence.
    """
    dur = 0.35
    n = int(SAMPLE_RATE * dur)
    third = n // 3
    samples = [0.0] * n
    freqs = [base_freq, base_freq * 1.25, base_freq * 1.5]
    for note, f in enumerate(freqs):
        start = note * third
        end = min((note + 1) * third, n)
        note_len = end - start
        sq = square_wave(f, note_len)
        for i in range(start, end):
            j = i - start
            t = j / note_len
            samples[i] += sq[j] * 0.4 * math.exp(-t * 4.0)
    env = lin_env(n, 0.03, 0.5)
    return bitcrush(apply_env(samples, env), 12)


def generate_hit(body_freq, noise_mix):
    """Impact: square wave click with body resonance.
    
    Short, punchy impact - crisp and immediate.
    """
    dur = 0.06
    n = int(SAMPLE_RATE * dur)
    nz = noise(333, n)
    body = square_wave(body_freq, n)
    samples = []
    for i in range(n):
        samples.append((body[i] * 0.5 + nz[i] * noise_mix * 0.3) * math.exp(-i / n * 10.0))
    env = lin_env(n, 0.01, 0.3)
    return bitcrush(apply_env(samples, env), 12)


def generate_debris_hit(dullness):
    """Light debris impact: gritty square wave click.
    
    Muted, dusty sound - lower frequency, less noise.
    """
    dur = 0.045
    n = int(SAMPLE_RATE * dur)
    nz = noise(666, n)
    low = square_wave(120.0 + dullness * 60.0, n)
    samples = []
    for i in range(n):
        samples.append((nz[i] * 0.4 + low[i] * 0.3) * math.exp(-i / n * 14.0))
    env = lin_env(n, 0.01, 0.3)
    return bitcrush(apply_env(samples, env), 10)


def main():
    sounds_dir = os.path.join(os.path.dirname(__file__), "..", "assets", "sounds")
    sounds_dir = os.path.abspath(sounds_dir)
    os.makedirs(sounds_dir, exist_ok=True)

    specs = {
        "shoot_1.wav": generate_shoot(0.0),
        "shoot_2.wav": generate_shoot(0.3),
        "explosion_1.wav": generate_explosion(55.0, 1.0),
        "explosion_2.wav": generate_explosion(85.0, 0.85),
        "pickup_1.wav": generate_pickup(440.0),
        "pickup_2.wav": generate_pickup(520.0),
        "hit_1.wav": generate_hit(280.0, 0.5),
        "hit_2.wav": generate_hit(420.0, 0.35),
        "debris_hit_1.wav": generate_debris_hit(0.0),
        "debris_hit_2.wav": generate_debris_hit(0.5),
    }

    for name, samples in specs.items():
        path = os.path.join(sounds_dir, name)
        write_wav(path, samples)
        print(f"Generated {path} ({len(samples)} samples, {len(samples)/SAMPLE_RATE:.2f}s)")


if __name__ == "__main__":
    main()
