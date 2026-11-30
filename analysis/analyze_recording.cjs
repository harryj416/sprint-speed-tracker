#!/usr/bin/env node
// Offline command-line entry point for the same analysis used by the phone UI.
const fs = require("node:fs");
const analysis = require("../firmware/GpsMonitor/workout-core.js");

const filename = process.argv[2];
if (!filename || process.argv.length > 3) {
    console.error("Usage: node analysis/analyze_recording.cjs recording.nfs");
    process.exit(2);
}
try {
    const bytes = fs.readFileSync(filename);
    const data = analysis.parse(bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength));
    const result = analysis.analyze(data);
    const imu = analysis.timedImu(data);
    process.stdout.write(JSON.stringify({
        metadata: data.meta,
        directionDegrees: result.directionDeg ?? null,
        clockFit: result.clock ?? null,
        result: result.result,
        warnings: result.warnings,
        imu: imu.samples,
        points: result.points.map(({t, raw, usable, estimated, north, east, down, sacc}) =>
            ({t, raw: usable ? raw : null, estimated, north, east, down, sacc, usable})),
    }));
} catch (error) {
    console.error(error.message);
    process.exitCode = 1;
}
