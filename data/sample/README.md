# Public sample recordings

Two real outdoor sternum-mounted sprint recordings. These are sanitized copies, in the same binary format as the wearable's exports.

- `rep-01.nfs` — 49.728 s, 497 GNSS epochs, 11,859 accelerometer and 11,859 gyro samples.
- `rep-02.nfs` — 58.891 s, 589 GNSS epochs, 14,044 accelerometer and 14,044 gyro samples.

The files retain the recorded velocity components, sensor readings, quality estimates and relative timing. To protect the recording location and identity, latitude/longitude were relocated to a synthetic equatorial origin using local metre offsets, altitude was made relative, UTC fields were cleared, measurement/host/sensor clocks were rebased, and session identifiers and notes were replaced. The relocated position path is approximate (coordinate quantization and a local tangent-plane approximation); do not interpret it as a real geographic location. No speed or inertial sample was fabricated.

Both captures had valid GNSS fixes at all epochs and reported zero FIFO overruns or clipping. Neither contains an independently timed reference run or confirmed fly-gate boundaries.

See the [binary format documentation](../../docs/nfs-format.md). Keep private originals outside the repository; `analysis/sanitize_sample.py` documents the transformations used here.
