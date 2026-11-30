# Sprint Speed Tracker

A chest-mounted sprint tracker built around an ESP32-S3, a 10 Hz GNSS receiver and a high-rate six-axis IMU. It records synchronized sensor data, provides live sprint and distance estimates, and transfers complete recordings over local Wi-Fi to a web interface or native SwiftUI iPhone app for offline analysis. The goal is a validated, stride-aware estimate of forward centre-of-mass velocity.

<!-- Replace with a photo of the assembled wearable before publishing if desired. -->
*Prototype photo placeholder — ESP32, GNSS patch antenna and IMU on a sternum mount.*

## Hardware

- ESP32-S3 N16R8 development board (16 MB flash, 8 MB PSRAM, USB-C).
- Beitian BE-280 GNSS module with ceramic patch antenna (UBX-NAV-PVT, configured at 10 Hz).
- ST LSM6DSV six-axis IMU breakout (accelerometer ±16 g, gyroscope ±2000°/s; nominal 240 Hz each).
- Chest strap, soldered wiring, 5 V USB-C power supply.

**Wiring:** BE-280 VCC → 5 V, GND → GND, TX → GPIO16, RX → GPIO17. LSM6DSV 3V3 → 3.3 V, GND → GND, SCL → GPIO5 (SPI clock), SDA → GPIO4 (MOSI), SA0 → GPIO6 (MISO), CS → GPIO7, INT1 → GPIO8. The IMU uses SPI mode 3 at 1 MHz.

## System architecture

```mermaid
flowchart LR
    GPS["BE-280 GNSS · 10 Hz"] -->|"UART / NAV-PVT"| ESP["ESP32-S3"]
    IMU["LSM6DSV IMU · ~239 Hz"] -->|"SPI / FIFO + timestamps"| ESP
    ESP --> RAM["PSRAM · synchronized raw capture"]
    ESP -->|"Local Wi-Fi"| Phone["SwiftUI iPhone app / browser"]
    RAM -->|"NFSRAW1 file"| Phone
    Phone --> Review["Offline Kalman / RTS analysis, charts, track replay"]
```

**GNSS and IMU processing.** The ESP32 uses raw, responsive or smoothed GNSS velocity for live distance and sprint gates. It records complete GNSS navigation packets and raw IMU FIFO records with sensor timestamps and clock anchors. In post-processing, the shared JavaScript analysis estimates the running direction from reliable GNSS north/east components, runs a per-axis velocity/acceleration Kalman filter and Rauch–Tung–Striebel backward smoother, and projects velocity onto the straight-run axis. The IMU contributes to stationary detection, movement-onset refinement and future stride analysis.

The Kalman/RTS estimate is computed **offline on the phone or computer**. Full GNSS–IMU velocity fusion, stride-phase compensation and validated COM estimation are future work.

The native iOS app supports recording, local storage, offline review, interactive charts and schematic track alignment, plus rep memos and dictation. Live audio cues are implemented in the ESP-hosted web interface.

## Preliminary results

- **200 m field test:** integrated distance was reported as 201.3 m (+1.3 m, +0.65% relative to the nominal 200 m distance). This is a single field comparison with no independently timed video or survey reference.
- **Two real captures:** 1,086 valid GNSS epochs exactly 100 ms apart and 25,903 samples each of accelerometer and gyro (~238.5 Hz); no reported FIFO overruns or clipping.
- **Step frequency:** approximately 3.46 Hz and 3.97 Hz estimated from recurring IMU magnitude peaks. Spectral cross-checks show rhythms near 3.5 and 4.0 Hz. Foot-contact timing is not independently verified.

![Velocity versus time from a real sanitized recording: raw GNSS and offline estimated forward velocity](docs/images/velocity-vs-time.png)

**Future work:** GNSS–IMU velocity fusion, stride-phase and chest-motion compensation, independent speed/distance/start-time validation against timing gates or synchronized high-frame-rate video. No validated absolute velocity accuracy or timing accuracy is claimed.

## Build and run

Install [Arduino CLI](https://arduino.github.io/arduino-cli/latest/installation/) and Python 3.11–3.12. The firmware uses Espressif Arduino core **3.3.12**, with no additional Arduino libraries.

```sh
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.3.12 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
cp firmware/GpsMonitor/config.example firmware/GpsMonitor/config.h
# Edit config.h and replace the example Wi-Fi password with your own.
./firmware/build.sh
arduino-cli board list
```

Flash by replacing `PORT` with the detected USB serial port:

```sh
arduino-cli upload --port PORT \
  --fqbn esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB \
  --input-dir firmware/build firmware/GpsMonitor
```

Connect to the wearable's configured Wi-Fi (default SSID `NeedForSpeed`) and open `http://192.168.4.1`. Wait for an outdoor GNSS fix and fresh IMU data, record, then stop and save before removing power.

**iOS:** open `ios-app/NeedForSpeed.xcodeproj` in Xcode 16.1 or later (iOS 18.1+). Select your own unique bundle identifier and signing team in Signing & Capabilities, choose your iPhone and Run. Join the wearable's Wi-Fi and allow Local Network access when prompted. Library also imports the public `.nfs` samples without an ESP connection. Microphone and speech permissions are requested on use of dictation.

**Reproduce the plot:** Node.js 18+ and the pinned Python analysis dependencies.

```sh
python3 -m venv .venv
source .venv/bin/activate
pip install -r analysis/requirements.txt
python3 analysis/plot_velocity.py data/sample/rep-02.nfs --start 24 --end 44 --output docs/images/velocity-vs-time.png
python3 analysis/step_frequency.py data/sample/rep-02.nfs
```

## Repository layout

- `firmware/` — sensor drivers, synchronized capture, live estimation, embedded web UI, build script and tests.
- `ios-app/` — SwiftUI companion app.
- `analysis/` — offline parser/estimator entry point, plotting, cadence cross-check and sample sanitization.
- `data/sample/` — two real recordings with identifying location, time and session fields removed.
- `docs/` — [binary format](docs/nfs-format.md) and reproducible plot.

## License

Original project code: MIT (see [LICENSE](LICENSE)). Bundled TradingView Lightweight Charts is Apache-2.0, with its attribution and [third-party notices](firmware/GpsMonitor/THIRD_PARTY_NOTICES.md) preserved.
