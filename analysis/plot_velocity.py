#!/usr/bin/env python3
"""Reproduce a velocity-versus-time plot using the original offline estimator."""
import argparse
import json
from pathlib import Path
import subprocess

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("recording", type=Path, nargs="?", default=ROOT / "data/sample/rep-02.nfs")
    parser.add_argument("--start", type=float, default=None, help="First time to display, seconds")
    parser.add_argument("--end", type=float, default=None, help="Last time to display, seconds")
    parser.add_argument("--output", type=Path, default=ROOT / "docs/images/velocity-vs-time.png")
    args = parser.parse_args()
    decoded = json.loads(subprocess.check_output([
        "node", str(HERE / "analyze_recording.cjs"), str(args.recording)
    ], text=True))
    points = decoded["points"]
    if len(points) < 2:
        parser.error("Recording has too few GNSS samples")

    def series(key):
        times, speeds = [], []
        for i, p in enumerate(points):
            if i and p["t"] - points[i - 1]["t"] > 0.30001:
                times.append((p["t"] + points[i - 1]["t"]) / 2)
                speeds.append(float("nan"))
            times.append(p["t"])
            speeds.append(p[key] if p.get(key) is not None else float("nan"))
        return times, speeds

    fig, ax = plt.subplots(figsize=(8.8, 4.6), layout="constrained")
    ax.plot(*series("raw"), color="#526d82", linewidth=1.2, label="Raw horizontal GNSS")
    ax.plot(*series("estimated"), color="#087c67", linewidth=1.7, label="Offline projected Kalman / RTS estimate")
    ax.set(title="Recorded sprint velocity", xlabel="Time since recording start (s)", ylabel="Velocity (m/s)")
    ax.grid(alpha=0.22)
    ax.spines[["top", "right"]].set_visible(False)
    ax.legend(loc="best", frameon=False)
    ax.set_xlim(left=args.start, right=args.end)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(args.output, dpi=160, metadata={"Software": "Sprint Speed Tracker analysis"})
    plt.close(fig)
    print(f"Saved {args.output}")


if __name__ == "__main__":
    main()
