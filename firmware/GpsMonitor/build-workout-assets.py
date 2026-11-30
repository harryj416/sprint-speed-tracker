#!/usr/bin/env python3
"""Regenerate ESP program-memory assets after editing the phone JavaScript."""
from pathlib import Path
import gzip
root = Path(__file__).resolve().parent
header = "#pragma once\n"
for variable, name in [("WORKOUT_CORE", "workout-core.js"), ("WORKOUT_APP", "workout.js")]:
    source = (root / name).read_text()
    if ')NFSJS"' in source:
        raise ValueError("JavaScript contains the C++ raw-string delimiter")
    header += 'const char ' + variable + '[] PROGMEM=R"NFSJS(' + source + ')NFSJS";\n'
(root / "workout_assets.h").write_text(header)
compressed = gzip.compress((root / "tradingview-5.0.8.js").read_bytes(), mtime=0)
(root / "tradingview_asset.h").write_text(
    "#pragma once\n// TradingView Lightweight Charts 5.0.8, Apache-2.0. See THIRD_PARTY_NOTICES.md.\n"
    + "const unsigned char TRADINGVIEW_JS[] PROGMEM={\n"
    + ",".join(str(byte) for byte in compressed) + "\n};\n"
)
print("Rebuilt workout assets and offline TradingView bundle")
