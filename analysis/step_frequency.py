#!/usr/bin/env python3
"""Estimate the dominant IMU acceleration-magnitude rhythm during a sprint."""
import argparse
import json
from pathlib import Path
import subprocess

import numpy as np

HERE = Path(__file__).resolve().parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("recording", type=Path)
    parser.add_argument("--start", type=float, default=29)
    parser.add_argument("--end", type=float, default=35)
    args = parser.parse_args()
    result = json.loads(subprocess.check_output([
        "node", str(HERE / "analyze_recording.cjs"), str(args.recording)
    ], text=True))
    samples = [s for s in result["imu"] if s["kind"] == 2 and args.start <= s["t"] <= args.end]
    if len(samples) < 50:
        parser.error("Insufficient aligned accelerometer samples")
    t = np.array([s["t"] for s in samples])
    magnitude = np.linalg.norm(np.array([[s["x"], s["y"], s["z"]] for s in samples]), axis=1)
    dt = float(np.median(np.diff(t)))
    if dt <= 0 or np.max(np.diff(t)) > 0.03:
        parser.error("Irregular or missing IMU timing")
    uniform_t = np.arange(t[0], t[-1], dt)
    uniform = np.interp(uniform_t, t, magnitude)
    window = np.hanning(len(uniform))
    # Zero padding interpolates the spectrum; it does not improve time-window resolution.
    nfft = max(16384, 2 ** int(np.ceil(np.log2(len(uniform)))))
    power = np.abs(np.fft.rfft((uniform - np.average(uniform, weights=window)) * window, nfft)) ** 2
    frequency = np.fft.rfftfreq(nfft, dt)
    band = (frequency >= 2.0) & (frequency <= 5.0)
    peak = frequency[band][np.argmax(power[band])]
    print(f"Dominant rhythm: {peak:.2f} Hz; IMU {1 / dt:.2f} Hz; window {args.start:g}–{args.end:g} s")
    print("Acceleration-magnitude rhythm is a candidate step frequency, not verified foot-contact timing.")


if __name__ == "__main__":
    main()
