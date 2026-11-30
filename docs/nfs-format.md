# NFSRAW1 recording format

The firmware exports a compact, little-endian binary recording to preserve the original GNSS navigation solution and IMU FIFO stream. Raw captures may contain locations, timestamps and personal notes. Do not publish originals without reviewing them.

## File layout

1. Eight-byte magic string `NFSRAW1\n`.
2. Unsigned 32-bit metadata length in bytes.
3. UTF-8 JSON metadata (format = 1), including host start/end time, block counts, sensor frequency trim, capture settings and quality counters.
4. Record blocks in this order. Each has a fixed **serialized** size; these are not C++ in-memory struct sizes.

| Block / count field | Size | Fields, in order |
|---|---:|---|
| IMU / `imuCount` | 20 B | ESP receipt time (u64 µs), FIFO sequence (u32), seven raw FIFO bytes, padding byte |
| GNSS / `gpsCount` | 104 B | ESP receipt time (u64 µs), 92-byte UBX-NAV-PVT payload, UART backlog (u32) |
| Clock / `clockCount` | 20 B | ESP time before read (u64 µs), time after read (u64 µs), IMU timestamp counter (u32) |
| Event / `eventCount` | 16 B | ESP timestamp (u64 µs), event code (u32), event detail (u32) |

Total file length is checked against the metadata and record counts before decoding or saving. GNSS velocity components are signed mm/s, latitude/longitude are signed 1e-7 degrees, altitude is mm and `iTOW` is a GNSS measurement epoch in ms. The entire 92-byte NAV-PVT payload is retained on the device; this is a navigation solution, not individual satellite observations.

## IMU decoding and timing

The FIFO tag's upper five bits identify the record type: 1 gyro, 2 accelerometer, 4 timestamp. Bits 2:1 are the timing slot. Axis records contain three little-endian signed 16-bit counts. At the configured ranges, multiply accelerometer counts by 0.000488 g and gyro counts by 0.070 deg/s. Sensor timestamp records contain a u32 tick counter, nominally 21.75 µs/tick.

Use the clock-read brackets to estimate the mapping from unwrapped IMU ticks to the ESP clock. The GNSS epoch sequence supplies GNSS time differences; the ESP receipt timestamp includes transport and receiver delay. Clock-fit residuals do not measure the receiver's absolute solution latency.

The shared parser and estimator are in `firmware/GpsMonitor/workout-core.js`. The iOS app bundles a copy for offline review. The command-line interface is `analysis/analyze_recording.cjs`.

Public samples have synthetic geographic coordinates and rebased clocks; see [sample provenance](../data/sample/README.md).
