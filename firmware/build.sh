#!/bin/sh
set -eu
here="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
sketch="$here/GpsMonitor"
cli="${ARDUINO_CLI:-arduino-cli}"
fqbn='esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB'

if [ ! -f "$sketch/config.h" ]; then
    cp "$sketch/config.example" "$sketch/config.h"
    echo "Created local config.h from example; choose a unique Wi-Fi passphrase before flashing."
fi
python3 "$sketch/build-workout-assets.py"
"$cli" compile --fqbn "$fqbn" --output-dir "$here/build" "$@" "$sketch"
