#!/usr/bin/env python3
"""Create a public NFSRAW1 example with relative position and time.

The input is a private original recording. Only the output may be shared.
This utility is intended for short, valid-fix recordings from this project.
"""
import argparse
import json
import math
import struct
from pathlib import Path

MAGIC = b"NFSRAW1\n"
WEEK_MS = 604_800_000
SIZES = (20, 104, 20, 16)


def sanitize(source: bytes, public_id: int) -> bytes:
    if source[:8] != MAGIC or len(source) < 12:
        raise ValueError("Invalid NFSRAW1 recording")
    size = struct.unpack_from("<I", source, 8)[0]
    if not 0 < size <= 20_000:
        raise ValueError("Invalid metadata length")
    meta = json.loads(source[12:12 + size])
    counts = [meta[key] for key in ("imuCount", "gpsCount", "clockCount", "eventCount")]
    if meta["format"] != 1 or any(n < 0 for n in counts):
        raise ValueError("Unsupported recording")
    if len(source) != 12 + size + sum(n * s for n, s in zip(counts, SIZES)):
        raise ValueError("Incomplete recording")
    if counts[1] < 1 or counts[2] < 1:
        raise ValueError("A public example must have GNSS and clock records")

    payload = bytearray(source[12 + size:])
    gps_start = counts[0] * SIZES[0]
    clock_start = gps_start + counts[1] * SIZES[1]
    event_start = clock_start + counts[2] * SIZES[2]
    host_origin = meta["startHostUs"]
    tick_origin = struct.unpack_from("<I", payload, clock_start + 16)[0]
    first_pvt = gps_start + 8
    first_tow = struct.unpack_from("<I", payload, first_pvt)[0]
    lon0, lat0, height0, msl0 = struct.unpack_from("<iiii", payload, first_pvt + 24)
    lat_rad = math.radians(lat0 * 1e-7)
    equatorial_radius = 6_378_137.0
    eccentricity_squared = 0.00669437999014
    w = 1 - eccentricity_squared * math.sin(lat_rad) ** 2
    # Transfer the original local metre offsets to a synthetic equatorial origin.
    east_ratio = math.cos(lat_rad) / math.sqrt(w)
    north_ratio = 1 / w ** 1.5

    def host(offset):
        value = struct.unpack_from("<Q", payload, offset)[0]
        struct.pack_into("<Q", payload, offset, value - host_origin + 1_000_000)

    def ticks(offset):
        value = struct.unpack_from("<I", payload, offset)[0]
        struct.pack_into("<I", payload, offset, (value - tick_origin + 1_000_000) % (1 << 32))

    for i in range(counts[0]):
        offset = i * 20
        host(offset)
        if payload[offset + 12] >> 3 == 4:
            ticks(offset + 13)

    for i in range(counts[1]):
        offset = gps_start + i * 104
        host(offset)
        pvt = offset + 8
        if not (payload[pvt + 21] & 1) or payload[pvt + 20] not in (2, 3):
            raise ValueError("This example sanitizer expects valid fixes throughout")
        tow = struct.unpack_from("<I", payload, pvt)[0]
        struct.pack_into("<I", payload, pvt, (tow - first_tow) % WEEK_MS + 100_000)
        # Remove calendar UTC, UTC validity, time accuracy, time fractional offset,
        # and confirmed-time flags. GNSS epoch spacing is preserved above.
        payload[pvt + 4:pvt + 20] = bytes(16)
        payload[pvt + 22] = 0
        lon, lat, height, msl = struct.unpack_from("<iiii", payload, pvt + 24)
        struct.pack_into("<iiii", payload, pvt + 24,
                         round((lon - lon0) * east_ratio), round((lat - lat0) * north_ratio),
                         height - height0, msl - msl0)

    for i in range(counts[2]):
        offset = clock_start + i * 20
        host(offset)
        host(offset + 8)
        ticks(offset + 16)

    for i in range(counts[3]):
        host(event_start + i * 16)

    capture_fields = (
        "repKind", "targetMetres", "targetLow", "targetHigh", "available", "active",
        "hasData", "elapsedMs", "accelSamples", "gyroSamples", "timestampSamples",
        "gnssSamples", "clockChecks", "fifoOverruns", "clips", "unknownTags",
        "lostMarkers", "markerCount", "bench",
    )
    capture = {key: meta["capture"][key] for key in capture_fields}
    capture.update(id=public_id, notes="Sanitized public example", reason="Stopped")
    header = {
        "format": 1, "bootId": "00000000", "startHostUs": 1_000_000,
        "endHostUs": meta["endHostUs"] - host_origin + 1_000_000,
        **{key: n for key, n in zip(("imuCount", "gpsCount", "clockCount", "eventCount"), counts)},
        "freqFine": meta["freqFine"], "capture": capture,
    }
    encoded = json.dumps(header, separators=(",", ":")).encode()
    return MAGIC + struct.pack("<I", len(encoded)) + encoded + payload


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--id", type=int, required=True, help="New public recording ID")
    args = parser.parse_args()
    if args.input.resolve() == args.output.resolve():
        parser.error("Input and output must differ")
    args.output.write_bytes(sanitize(args.input.read_bytes(), args.id))


if __name__ == "__main__":
    main()
