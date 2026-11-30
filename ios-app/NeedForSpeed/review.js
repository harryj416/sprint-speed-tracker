"use strict";

const $ = id => document.getElementById(id);
const EPOCH = 1700000000;
const finite = Number.isFinite;
const fmt = (number, digits = 2) => finite(number) ? number.toFixed(digits) : "—";
const clamp = (value, min, max) => Math.max(min, Math.min(max, value));
const colors = { raw: "#8abcf7", estimated: "#ccf57a", trend: "#e8b878", muted: "#a6b0ae", grid: "#2d3533" };

let analysis, points = [], locations = [], fittedPoints = [], fitSource = "estimated";
let start, end, cursor, minTime, maxTime;
let mode = "speed", chart, series = [], chartMode, settingCrosshair = false, graphRange;
let routeFit, fitKey = "", trackCoordinates, playing = false, previousFrame = 0;

// WebKit supplies the complete binary file as an argument, without changing the recording.
window.loadRecording = encoded => {
    try {
        const bytes = Uint8Array.from(atob(encoded), c => c.charCodeAt(0));
        const data = NFSAnalysis.parse(bytes.buffer);
        analysis = NFSAnalysis.analyze(data);
        points = analysis.points.map(p => ({ ...p, raw: p.usable ? p.raw : null }));
        if (points.length < 2) throw Error("This recording has too few GNSS samples for a route or speed graph.");

        minTime = points[0].t;
        maxTime = points.at(-1).t;
        start = minTime;
        end = maxTime;
        cursor = start;
        locations = localPositions(points);
        fitSource = points.some(p => finite(p.estimated)) ? "estimated" : "raw";
        if (fitSource === "raw") {
            $("estimatedVisible").checked = false;
            $("estimatedVisible").disabled = true;
            $("distanceSource").querySelector('[value="estimated"]').disabled = true;
        }
        updateFit();
        $("peak").textContent = fmt(Math.max(...points.map(p => p.raw ?? -Infinity)));
        const result = analysis.result;
        $("repSummary").textContent = result?.complete
            ? "Estimated " + analysis.config.metres + " m · " + fmt(result.elapsed) + " s"
            : (analysis.config.kind === "free" ? "Free recording" : "No completed target-distance estimate");
        $("timed").hidden = !result?.complete;
        $("quality").textContent = data.gps.length + " GNSS epochs · " + data.meta.capture.accelSamples
            + " accelerometer and " + data.meta.capture.gyroSamples + " gyro samples."
            + (analysis.warnings?.length ? " " + analysis.warnings.join(". ") + "." : "");
        $("loading").hidden = true;
        $("review").hidden = false;
        updateSelection();
        makeChart();
        zoomTo(start, end);
        return true;
    } catch (error) {
        window.showReviewError(error.message || "Could not decode this recording.");
        return false;
    }
};

window.showReviewError = message => {
    $("loading").textContent = message;
    $("loading").hidden = false;
    $("review").hidden = true;
};

function updateFit() {
    const interval = Number($("fitWindow").value);
    const values = NFSAnalysis.smoothFit(points, fitSource, interval);
    fittedPoints = points.map((p, i) => ({ ...p, trend: values[i].value }));
    $("fitSeconds").textContent = fmt(interval, 1) + " s · from " + fitSource + " speed";
}

function updateSelection() {
    start = clamp(start, minTime, maxTime - .01);
    end = clamp(end, start + .01, maxTime);
    cursor = clamp(cursor, start, end);
    for (const id of ["intervalStart", "intervalEnd", "cursor"]) {
        $(id).min = fmt(id === "cursor" ? start : minTime);
        $(id).max = fmt(id === "cursor" ? end : maxTime);
    }
    $("intervalStart").value = fmt(start);
    $("intervalEnd").value = fmt(end);
    $("aTime").textContent = fmt(start) + " s";
    $("bTime").textContent = fmt(end) + " s";
    const key = $("distanceSource").value;
    const stats = NFSAnalysis.rangeStats(key === "trend" ? fittedPoints : points, start, end, key);
    $("distance").textContent = stats.covered ? fmt(stats.distance) : "—";
    $("selectionStats").textContent = fmt(end - start) + " s · "
        + (stats.covered ? "Mean " + fmt(stats.average) + " m/s" : "Distance unavailable")
        + (stats.gap ? " · " + fmt(stats.covered) + " s covered" : "");
    $("notice").textContent = key === "estimated"
        ? "Forward-axis distance assumes a straight running direction."
        : "Distance is integrated over usable samples. Missing intervals are excluded.";
    fitKey = "";
    updateCursor();
}

function nearest(list, t) {
    return list.reduce((best, point) => Math.abs(point.t - t) < Math.abs(best.t - t) ? point : best);
}

function updateCursor() {
    $("cursor").value = fmt(cursor);
    $("time").textContent = fmt(cursor - start) + " s from A";
    const p = nearest(fittedPoints, cursor);
    $("point").textContent = "Sample " + fmt(p.t) + " s · " + fmt(p.raw) + " m/s raw"
        + (finite(p.estimated) ? " · " + fmt(p.estimated) + " estimated" : "");
    if (mode === "track") drawTrack();
    else if (chart && !settingCrosshair) {
        const available = series.find(s => s.visible && s.rows.some(q => finite(q.value)));
        if (available) {
            const q = nearest(available.rows, cursor);
            settingCrosshair = true;
            const range = chart.timeScale().getVisibleRange();
            if (finite(q.value) && range && EPOCH + q.t >= range.from && EPOCH + q.t <= range.to) {
                chart.setCrosshairPosition(q.value, EPOCH + q.t, available.line);
            }
            else chart.clearCrosshairPosition();
            settingCrosshair = false;
        }
    }
}

function chartRows(rows, key) {
    return rows.map(p => ({ t: p.t, value: p[key] }));
}

function loadSeriesData(rows) {
    const data = [];
    let previous;
    for (const p of rows) {
        if (previous && p.t - previous.t > .30001) data.push({ time: EPOCH + (p.t + previous.t) / 2 });
        data.push(finite(p.value) ? { time: EPOCH + p.t, value: p.value } : { time: EPOCH + p.t });
        previous = p;
    }
    return data;
}

function makeChart() {
    if (chart) return;
    const L = LightweightCharts;
    chart = L.createChart($("chart"), {
        width: $("chart").clientWidth, height: 290,
        layout: { background: { type: "solid", color: "#0e1111" }, textColor: colors.muted, attributionLogo: true },
        grid: { vertLines: { color: colors.grid }, horzLines: { color: colors.grid } },
        crosshair: { mode: L.CrosshairMode.Normal },
        rightPriceScale: { borderColor: colors.grid },
        timeScale: { timeVisible: true, secondsVisible: true, fixLeftEdge: true, fixRightEdge: true,
            tickMarkFormatter: t => fmt(t - EPOCH, 1) + " s" },
        localization: { timeFormatter: t => fmt(t - EPOCH) + " s", priceFormatter: v => fmt(v) + " m/s" },
        handleScroll: { mouseWheel: true, pressedMouseMove: true, horzTouchDrag: true, vertTouchDrag: false },
        handleScale: { mouseWheel: true, pinch: true, axisPressedMouseMove: { time: true, price: true } }
    });
    chart.subscribeCrosshairMove(param => {
        if (settingCrosshair || typeof param.time !== "number") return;
        cursor = clamp(param.time - EPOCH, start, end);
        settingCrosshair = true;
        updateCursor();
        settingCrosshair = false;
    });
    showChartSeries();

}

function showChartSeries() {
    if (!chart || mode === "track") return;
    const range = chart.timeScale().getVisibleRange() ?? graphRange;
    settingCrosshair = true;
    chart.clearCrosshairPosition();
    const defs = mode === "speed" ? [
        { name: "raw", rows: chartRows(fittedPoints, "raw"), visible: $("rawVisible").checked },
        { name: "estimated", rows: chartRows(fittedPoints, "estimated"), visible: $("estimatedVisible").checked },
        { name: "trend", rows: chartRows(fittedPoints, "trend"), visible: $("fitVisible").checked || $("distanceSource").value === "trend" }
    ] : comparisonSeries();
    if (chartMode !== mode) {
        series.forEach(s => chart.removeSeries(s.line));
        series = defs.map(d => ({
            ...d,
            line: chart.addSeries(LightweightCharts.LineSeries, {
                color: colors[d.name], lineWidth: 2, priceLineVisible: false, lastValueVisible: false
            })
        }));
        chartMode = mode;
    }
    settingCrosshair = true;
    series.forEach((s, i) => {
        const rows = defs[i].rows;
        const needsData = !s.loaded || s.rows.length !== rows.length || s.rows.some((p, j) => p.t !== rows[j].t || p.value !== rows[j].value);
        s.rows = rows;
        s.visible = defs[i].visible;
        if (needsData) {
            s.line.setData(loadSeriesData(rows));
            s.loaded = true;
        }
        s.line.applyOptions({ visible: s.visible });
    });
    if (range) chart.timeScale().setVisibleRange(range);
    else zoomTo(start, end);
    settingCrosshair = false;
    updateCursor();
}

new ResizeObserver(() => {
    const width = $("chart").clientWidth;
    if (!chart || !width) return;
    const current = chart.timeScale().getVisibleRange();
    chart.resize(width, 290);
    if (current) chart.timeScale().setVisibleRange(current);
}).observe($("chart"));

function zoomTo(a, b) {
    if (b <= a) return;
    graphRange = { from: EPOCH + a, to: EPOCH + b };
    if (chart) chart.timeScale().setVisibleRange(graphRange);
}

function zoom(factor) {
    const range = chart?.timeScale().getVisibleRange();
    if (!range) return;
    const mid = (range.from + range.to) / 2 - EPOCH;
    const half = (range.to - range.from) * factor / 2;
    zoomTo(Math.max(minTime, mid - half), Math.min(maxTime, mid + half));
}

// Short-route WGS84 local coordinates. The first valid fix is the common origin.
function localPositions(rows) {
    const valid = p => p.valid && finite(p.lat) && finite(p.lon) && Math.abs(p.lat) <= 90 && Math.abs(p.lon) <= 180;
    const origin = rows.find(valid);
    if (!origin) return rows.map(p => ({ ...p, positionValid: false }));
    const lat = origin.lat * Math.PI / 180, sin = Math.sin(lat);
    const a = 6378137, e2 = .00669437999014, w = 1 - e2 * sin * sin;
    const eastScale = a / Math.sqrt(w) * Math.cos(lat) * Math.PI / 180;
    const northScale = a * (1 - e2) / Math.pow(w, 1.5) * Math.PI / 180;
    let segment = 0, previous;
    return rows.map(p => {
        const positionValid = valid(p);
        if (!previous || !positionValid || !previous.positionValid || p.t - previous.t > .30001) segment++;
        const row = {
            ...p, positionValid, segment, n: p.north, e: p.east,
            x: (((p.lon - origin.lon + 540) % 360) - 180) * eastScale,
            y: (p.lat - origin.lat) * northScale
        };
        previous = row;
        return row;
    });
}

function comparisonSeries() {
    const count = Number($("compareWindow").value);
    const pos = [], vel = [];
    for (let i = count; i < locations.length; i++) {
        const interval = locations.slice(i - count, i + 1), a = interval[0], b = interval.at(-1);
        const dt = b.t - a.t, t = (a.t + b.t) / 2;
        let dx = 0, dy = 0;
        const valid = dt > 0 && interval.every((p, j) => p.positionValid && p.usable && (!j || p.t - interval[j - 1].t <= .30001));
        if (valid) {
            for (let j = 1; j < interval.length; j++) {
                const p = interval[j - 1], q = interval[j], step = q.t - p.t;
                dx += (p.e + q.e) * step / 2;
                dy += (p.n + q.n) * step / 2;
            }
        }
        pos.push({ t, value: valid ? Math.hypot(b.x - a.x, b.y - a.y) / dt : null });
        vel.push({ t, value: valid ? Math.hypot(dx, dy) / dt : null });
    }
    return [{ name: "raw", visible: true, rows: pos }, { name: "trend", visible: true, rows: vel }];
}

function locationAt(t) {
    const index = locations.findIndex(p => p.t >= t);
    if (index < 0) return null;
    const q = locations[index];
    if (Math.abs(q.t - t) < .00001) return q.positionValid ? q : null;
    const p = locations[index - 1];
    if (!p?.positionValid || !q.positionValid || q.t - p.t > .30001) return null;
    const weight = (t - p.t) / (q.t - p.t);
    const value = { ...p, t, usable: p.usable && q.usable };
    for (const key of ["x", "y", "e", "n", "speed", "raw"]) {
        value[key] = finite(p[key]) && finite(q[key]) ? p[key] + (q[key] - p[key]) * weight : null;
    }
    return value;
}

function prepareRoute() {
    const key = [start, end, $("routeMode").value, $("trackStart").value, $("trackDirection").value].join(":");
    if (key === fitKey) return routeFit;
    fitKey = key;
    const rows = [locationAt(start), ...locations.filter(p => p.t > start && p.t < end && p.positionValid), locationAt(end)].filter(Boolean);
    const origin = rows[0];
    if (!origin || rows.length < 2) return routeFit = null;
    const trackMode = $("routeMode").value === "track";
    const moved = rows.some(p => Math.hypot(p.x - origin.x, p.y - origin.y) > 1);
    const fit = trackMode && moved
        ? TrackModel.fit(rows, origin, Number($("trackStart").value) || 0, Number($("trackDirection").value))
        : null;
    const transform = fit?.transform ?? (p => ({ x: p.x - origin.x, y: p.y - origin.y }));
    const raw = rows.map(p => ({ ...p, ...transform(p) }));
    const clean = rows.every((p, i) => p.usable && (!i || p.t - rows[i - 1].t <= .30001 && p.segment === rows[i - 1].segment));
    let dx = 0, dy = 0;
    const integrated = clean ? rows.map((p, i) => {
        if (i) {
            const prev = rows[i - 1], dt = p.t - prev.t;
            dx += (prev.e + p.e) * dt / 2;
            dy += (prev.n + p.n) * dt / 2;
        }
        return { t: p.t, ...transform({ x: origin.x + dx, y: origin.y + dy }) };
    }) : [];
    const progress = fit && clean ? TrackModel.progress(raw, fit.start, fit.direction) : [];
    routeFit = { raw, integrated, fit, transform, origin, progress, moved, trackMode, clean };
    return routeFit;
}

function drawTrack() {
    const svg = $("route"), route = prepareRoute();
    svg.replaceChildren();
    trackCoordinates = null;
    const NS = "http://www.w3.org/2000/svg";
    function element(tag, attrs, text) {
        const child = document.createElementNS(NS, tag);
        for (const [key, value] of Object.entries(attrs)) child.setAttribute(key, value);
        if (text != null) child.textContent = text;
        svg.appendChild(child);
        return child;
    }
    if (!route) {
        $("trackNote").textContent = "No usable position path in this interval.";
        return;
    }
    const oval = route.fit ? Array.from({ length: 401 }, (_, i) => TrackModel.point(i)) : [];
    const all = [...oval, ...route.raw, ...route.integrated];
    const xs = all.map(p => p.x), ys = all.map(p => p.y);
    const minX = Math.min(...xs), maxX = Math.max(...xs), minY = Math.min(...ys), maxY = Math.max(...ys);
    const mx = (minX + maxX) / 2, my = (minY + maxY) / 2;
    const scale = Math.min(510 / Math.max(15, maxX - minX + 10), 260 / Math.max(15, maxY - minY + 10));
    const x = val => 300 + (val - mx) * scale, y = val => 168 - (val - my) * scale;
    if (route.fit) trackCoordinates = { x: px => (px - 300) / scale + mx, y: py => (168 - py) / scale + my };
    const path = (rows, gaps = false) => rows.map((p, i) => {
        const move = !i || (gaps && (p.t - rows[i - 1].t > .30001 || p.segment !== rows[i - 1].segment));
        return (move ? "M" : "L") + x(p.x) + "," + y(p.y);
    }).join(" ");
    if (oval.length) {
        element("path", { d: path(oval) + " Z", stroke: "#45514e", "stroke-width": 7, fill: "none" });
        for (let s = 0; s < 400; s += 50) {
            const p = TrackModel.point(s);
            element("text", { x: x(p.x), y: y(p.y) + (p.y >= 0 ? -13 : 23), fill: colors.muted,
                "text-anchor": "middle", "font-size": 18 }, s + " m");
        }
    }
    element("path", { d: path(route.raw, true), stroke: colors.raw, fill: "none", "stroke-width": 3.5 });
    if (route.integrated.length) {
        element("path", { d: path(route.integrated), stroke: colors.trend, fill: "none",
            "stroke-width": 2.5, "stroke-dasharray": "6 5" });
    }
    const a = route.raw[0];
    element("circle", { cx: x(a.x), cy: y(a.y), r: 7, fill: colors.estimated });
    element("text", { x: x(a.x), y: y(a.y) + (a.y >= 0 ? 24 : -16), fill: colors.estimated,
        "text-anchor": "middle", "font-size": 18 }, "Start");
    const location = locationAt(cursor);
    if (location) {
        const p = route.transform(location);
        element("circle", { cx: x(p.x), cy: y(p.y), r: 8, fill: colors.raw, stroke: "#0e1111", "stroke-width": 2 });
    }
    if (route.integrated.length) {
        const p = nearest(route.integrated, cursor);
        element("circle", { cx: x(p.x), cy: y(p.y), r: 5, fill: colors.trend });
    }
    // A scale bar makes the geometric fit inspectable even if the track doesn't match.
    const metres = scale > 15 ? 2 : scale > 7 ? 5 : 10;
    element("line", { x1: 36, x2: 36 + metres * scale, y1: 321, y2: 321, stroke: colors.muted, "stroke-width": 2 });
    element("text", { x: 36 + metres * scale / 2, y: 316, fill: colors.muted, "text-anchor": "middle", "font-size": 17 }, metres + " m");
    const details = route.fit ? "Schematic fit · " + fmt(route.fit.rms, 2) + " m RMS from oval. Rigid rotation; actual distance preserved."
        : route.trackMode ? "Too little motion to align the track. Showing the original route." : "Original route · north is up.";
    $("trackNote").textContent = details + (route.origin.t > start + .015 ? " Start anchored to the first available fix." : "")
        + (!route.clean ? " Integrated path unavailable across gaps." : "");
    if (route.progress.length && location) {
        $("point").textContent += " · " + fmt(nearest(route.progress, cursor).trackMetres, 1) + " m along oval (estimated)";
    }
}

function switchMode(next) {
    if (chart && mode !== next) {
        graphRange = { from: EPOCH + start, to: EPOCH + end };
        settingCrosshair = true;
        chart.clearCrosshairPosition();
        chart.remove();
        chart = null;
        series = [];
        chartMode = null;
        settingCrosshair = false;
    }
    mode = next;
    for (const button of document.querySelectorAll("[data-mode]")) button.setAttribute("aria-selected", button.dataset.mode === mode);
    $("graphPanel").hidden = mode === "track";
    $("trackPanel").hidden = mode !== "track";
    $("speedSettings").hidden = mode !== "speed";
    $("compareSettings").hidden = mode !== "compare";
    if (mode === "track") drawTrack();
    else { makeChart(); zoomTo(start, end); }
    updateCursor();
}

function setSelection(a, b, reset = true) {
    start = a;
    end = b;
    if (reset) cursor = start;
    updateSelection();
    if (reset) zoomTo(start, end);
}

for (const button of document.querySelectorAll("[data-mode]")) button.onclick = () => switchMode(button.dataset.mode);
$("intervalStart").oninput = () => setSelection(Math.min(Number($("intervalStart").value), end - .01), end, false);
$("intervalEnd").oninput = () => setSelection(start, Math.max(start + .01, Number($("intervalEnd").value)), false);
$("cursor").oninput = () => { cursor = Number($("cursor").value); updateCursor(); };
$("useCursorAsStart").onclick = () => setSelection(Math.min(cursor, end - .01), end);
$("full").onclick = () => setSelection(minTime, maxTime);
$("timed").onclick = () => setSelection(analysis.result.start, analysis.result.finish);
$("fast").onclick = () => {
    let best = -Infinity, bestStart = minTime, bestEnd = Math.min(minTime + 8, maxTime);
    for (const p of points) {
        if (p.t + 8 > maxTime) break;
        const stats = NFSAnalysis.rangeStats(points, p.t, p.t + 8, "raw");
        if (!stats.gap && stats.distance > best) {
            best = stats.distance; bestStart = p.t; bestEnd = p.t + 8;
        }
    }
    setSelection(bestStart, bestEnd);
};
$("zoomIn").onclick = () => zoom(.65);
$("zoomOut").onclick = () => zoom(1 / .65);
$("zoomSelection").onclick = () => zoomTo(start, end);
$("zoomFull").onclick = () => zoomTo(minTime, maxTime);
for (const id of ["rawVisible", "estimatedVisible", "fitVisible", "distanceSource"]) {
    $(id).onchange = () => {
        $("fitSettings").hidden = !$("fitVisible").checked && $("distanceSource").value !== "trend";
        showChartSeries();
        updateSelection();
    };
}
$("fitWindow").oninput = () => { updateFit(); showChartSeries(); updateSelection(); };
$("compareWindow").onchange = showChartSeries;
for (const id of ["routeMode", "trackDirection", "trackStart"]) $(id).onchange = () => {
    const schematic = $("routeMode").value === "track";
    $("directionLabel").hidden = !schematic;
    $("trackStartControl").hidden = !schematic;
    $("trackStart").value = fmt(TrackModel.wrap(Number($("trackStart").value) || 0), 1);
    fitKey = "";
    updateCursor();
};
$("route").addEventListener("click", event => {
    if (!trackCoordinates) return;
    const svg = $("route"), coordinates = svg.createSVGPoint();
    coordinates.x = event.clientX;
    coordinates.y = event.clientY;
    const matrix = svg.getScreenCTM();
    if (!matrix) return;
    const mapped = coordinates.matrixTransform(matrix.inverse());
    const p = TrackModel.project(trackCoordinates.x(mapped.x), trackCoordinates.y(mapped.y));
    if (p.distance > 10) return;
    $("trackStart").value = fmt(p.s, 1);
    fitKey = "";
    updateCursor();
});
$("play").onclick = () => {
    playing = !playing;
    if (playing) {
        if (cursor >= end) cursor = start;
        previousFrame = performance.now();
        requestAnimationFrame(frame);
    }
    $("play").textContent = playing ? "Pause" : "Play";
};

function frame(now) {
    if (!playing) return;
    if (now - previousFrame >= 40) {
        cursor = Math.min(end, cursor + (now - previousFrame) / 1000);
        previousFrame = now;
        updateCursor();
    }
    if (cursor < end) requestAnimationFrame(frame);
    else {
        playing = false;
        $("play").textContent = "Play";
    }
}
