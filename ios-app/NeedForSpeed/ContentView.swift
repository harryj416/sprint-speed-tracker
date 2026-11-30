import SwiftUI
import UniformTypeIdentifiers

private let canvasColor = Color(red: 0.055, green: 0.065, blue: 0.067)
private let surface = Color(red: 0.095, green: 0.112, blue: 0.111)
private let line = Color.white.opacity(0.12)
private let muted = Color(red: 0.65, green: 0.69, blue: 0.68)
private let lime = Color(red: 0.80, green: 0.96, blue: 0.48)
private let ink = Color(red: 0.075, green: 0.104, blue: 0.040)

struct ContentView: View {
    @State private var tab: AppTab = .train
    @StateObject private var wearable = Wearable()
    @Environment(\.scenePhase) private var scenePhase

    var body: some View {
        TabView(selection: $tab) {
            NavigationStack {
                TrainingView(openDevice: { tab = .device })
                    .navigationDestination(for: Tool.self) { SetupView(tool: $0) }
            }
            .tabItem { Label("Train", systemImage: "figure.run") }
            .tag(AppTab.train)

            NavigationStack { LibraryView() }
                .tabItem { Label("Library", systemImage: "square.stack") }
                .tag(AppTab.library)

            NavigationStack {
                DeviceView()
                    .navigationDestination(for: Tool.self) { SetupView(tool: $0) }
            }
            .tabItem { Label("Device", systemImage: "sensor") }
            .tag(AppTab.device)
        }
        .environmentObject(wearable)
        .task(id: wearable.monitoring && scenePhase != .background) {
            if wearable.monitoring && scenePhase != .background { await wearable.monitor() }
        }
        .tint(lime)
        .preferredColorScheme(.dark)
    }
}

private enum AppTab: Hashable {
    case train, library, device
}

private enum Tool: Hashable {
    case fly, acceleration, free, timer, audio, diagnostics

    var title: String {
        switch self {
        case .fly: "Fly sprint"
        case .acceleration: "Standing start"
        case .free: "Free recording"
        case .timer: "Distance timer"
        case .audio: "Speed audio"
        case .diagnostics: "Motion diagnostics"
        }
    }

    var subtitle: String {
        switch self {
        case .fly: "Run up, hit your speed zone, hold it."
        case .acceleration: "Accelerate from rest to a set distance."
        case .free: "Record GNSS and motion at your own pace."
        case .timer: "Measure distance between Start and Stop."
        case .audio: "Speed tone, Chord Lock and indoor demo."
        case .diagnostics: "Accelerometer, gyroscope and velocity zero."
        }
    }

    var symbol: String {
        switch self {
        case .fly: "bolt.fill"
        case .acceleration: "figure.run"
        case .free: "record.circle"
        case .timer: "stopwatch"
        case .audio: "waveform"
        case .diagnostics: "gyroscope"
        }
    }
}

private struct TrainingView: View {
    @EnvironmentObject private var wearable: Wearable
    let openDevice: () -> Void

    var body: some View {
        Screen {
            HStack {
                Text("NEED FOR SPEED")
                    .font(.system(.caption, design: .monospaced, weight: .semibold))
                    .tracking(2)
                    .foregroundStyle(lime)
                Spacer()
                Button(action: openDevice) {
                    Label(wearable.connectionLabel, systemImage: wearable.status == nil ? "circle.dotted" : "circle.fill")
                        .font(.caption.weight(.medium))
                        .foregroundStyle(muted)
                        .padding(.horizontal, 10)
                        .padding(.vertical, 7)
                        .background(surface, in: Capsule())
                        .overlay(Capsule().strokeBorder(line))
                }
                .buttonStyle(.plain)
                .accessibilityLabel("Device \(wearable.connectionLabel.lowercased())")
                .accessibilityHint("Opens the Device tab")
            }

            PageHeading("Train", subtitle: "Choose a rep or open a training tool.")

            NavigationLink(value: Tool.fly) {
                VStack(alignment: .leading, spacing: 12) {
                    HStack {
                        Image(systemName: Tool.fly.symbol)
                            .font(.title3.weight(.semibold))
                            .accessibilityHidden(true)
                        Spacer()
                        Image(systemName: "arrow.up.right")
                            .font(.body.weight(.semibold))
                            .accessibilityHidden(true)
                    }
                    Text(Tool.fly.title)
                        .font(.title.weight(.bold))
                    Text(Tool.fly.subtitle)
                        .font(.subheadline)
                }
                .padding(18)
                .foregroundStyle(ink)
                .background(lime, in: RoundedRectangle(cornerRadius: 19))
                .contentShape(RoundedRectangle(cornerRadius: 19))
            }
            .buttonStyle(.plain)
            .accessibilityElement(children: .combine)

            VStack(spacing: 0) {
                ToolLink(tool: .acceleration)
                Divider().overlay(line).padding(.leading, 54)
                ToolLink(tool: .free)
            }

            VStack(alignment: .leading, spacing: 2) {
                SectionLabel("Live tools")
                ToolLink(tool: .timer)
                Divider().overlay(line).padding(.leading, 54)
                ToolLink(tool: .audio)
            }
        }
        .toolbar(.hidden, for: .navigationBar)
    }
}

private struct LibraryView: View {
    @EnvironmentObject private var wearable: Wearable
    @State private var importing = false
    @State private var importError: String?

    var body: some View {
        Screen {
            HStack(alignment: .center) {
                PageHeading("Library", subtitle: "Saved workouts and rep review.")
                Spacer()
                Button { importing = true } label: {
                    Image(systemName: "square.and.arrow.down")
                        .font(.title3)
                        .padding(10)
                        .background(surface, in: RoundedRectangle(cornerRadius: 10))
                }
                .accessibilityLabel("Import raw recording")
            }
            if let importError {
                Text(importError).font(.footnote).foregroundStyle(.orange)
            }

            if let error = wearable.libraryError {
                Text(error).font(.footnote).foregroundStyle(.orange)
            }

            if wearable.recordings.isEmpty {
                FeatureRow(title: "No workouts yet", subtitle: "Record a rep or import an earlier .nfs file.", symbol: "square.stack")
            }

            ForEach(wearable.recordings) { recording in
                NavigationLink {
                    RecordingView(recording: recording)
                } label: {
                    FeatureRow(
                        title: memoPreview(recording),
                        subtitle: recording.header.capture.repKind.title + " · " + recording.savedAt.formatted(date: .abbreviated, time: .shortened),
                        symbol: "waveform",
                        navigates: true
                    )
                }
                .buttonStyle(.plain)
            }
        }
        .toolbar(.hidden, for: .navigationBar)
        .fileImporter(isPresented: $importing, allowedContentTypes: [.data], allowsMultipleSelection: true) { result in
            do {
                let files = try result.get()
                importError = nil
                for file in files {
                    do { try wearable.importRecording(file) }
                    catch { importError = "\(file.lastPathComponent): \(error.localizedDescription)" }
                }
            } catch { importError = error.localizedDescription }
        }
    }

    private func memoPreview(_ recording: RawRecording) -> String {
        let text = wearable.memo(for: recording).split(whereSeparator: \.isWhitespace).joined(separator: " ")
        if text.isEmpty { return recording.header.capture.repKind.title }
        return text.count > 112 ? String(text.prefix(112)) + "…" : text
    }
}

private struct MemoButton: View {
    @EnvironmentObject private var wearable: Wearable
    @State private var editing = false
    let recording: RawRecording

    var body: some View {
        let memo = wearable.memo(for: recording)
        Button { editing = true } label: {
            HStack(spacing: 10) {
                Image(systemName: "square.and.pencil").foregroundStyle(lime)
                VStack(alignment: .leading, spacing: 3) {
                    Text(memo.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty ? "Add memo" : memo)
                        .lineLimit(2)
                        .font(.subheadline)
                        .foregroundStyle(.primary)
                    if !memo.isEmpty {
                        Text("Edit memo").font(.caption).foregroundStyle(muted)
                    }
                }
                Spacer()
                Image(systemName: "chevron.right").font(.caption).foregroundStyle(muted)
            }
            .padding(11)
            .background(surface, in: RoundedRectangle(cornerRadius: 11))
        }
        .buttonStyle(.plain)
        .sheet(isPresented: $editing) {
            RepMemoEditor(recording: recording, memo: wearable.memo(for: recording))
                .interactiveDismissDisabled()
        }
    }
}

private struct RecordingView: View {
    @EnvironmentObject private var wearable: Wearable
    let recording: RawRecording
    @State private var showsDetails = false

    var body: some View {
        VStack(spacing: 0) {
            MemoButton(recording: recording)
                .padding(.horizontal, 20)
                .padding(.vertical, 6)
            RecordingReview(recording: recording)
        }
            .background(canvasColor)
            .navigationTitle(recording.header.capture.repKind.title)
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItemGroup(placement: .topBarTrailing) {
                    Button { showsDetails = true } label: {
                        Image(systemName: "info.circle")
                    }
                    .accessibilityLabel("Recording information")
                    ShareLink(items: wearable.shareItems(for: recording)) { Image(systemName: "square.and.arrow.up") }
                        .accessibilityLabel("Share recording and memo")
                }
            }
            .sheet(isPresented: $showsDetails) {
                NavigationStack {
                    let capture = recording.header.capture
                    List {
                        LabeledContent("Saved", value: recording.savedAt.formatted(date: .abbreviated, time: .shortened))
                        LabeledContent("Duration", value: (Double(capture.elapsedMs) / 1000).formatted(.number.precision(.fractionLength(1))) + " s")
                        LabeledContent("GNSS", value: capture.gnssSamples.formatted())
                        LabeledContent("Accelerometer", value: capture.accelSamples.formatted())
                        LabeledContent("Gyroscope", value: capture.gyroSamples.formatted())
                        LabeledContent("Clock checks", value: recording.header.clockCount.formatted())
                        ShareLink(items: wearable.shareItems(for: recording)) { Label("Share recording and memo", systemImage: "square.and.arrow.up") }
                    }
                    .navigationTitle("Recording")
                    .navigationBarTitleDisplayMode(.inline)
                    .toolbar { Button("Done") { showsDetails = false } }
                }
                .presentationDetents([.medium, .large])
            }
    }
}

private struct DeviceView: View {
    @EnvironmentObject private var wearable: Wearable

    var body: some View {
        Screen {
            PageHeading("Device", subtitle: "Your wearable and sensor tools.")

            VStack(alignment: .leading, spacing: 12) {
                Label(wearable.connectionLabel, systemImage: wearable.status == nil ? "circle.dotted" : "circle.fill")
                    .font(.caption.weight(.semibold))
                    .foregroundStyle(wearable.status == nil ? muted : lime)
                Text("NeedForSpeed")
                    .font(.title3.weight(.semibold))
                if let status = wearable.status {
                    LabeledContent("GNSS", value: status.fix ? "Fix acquired" : "Waiting for fix")
                    LabeledContent("Motion sensor", value: status.imu.fresh ? "Receiving" : "Waiting for readings")
                    if let hz = status.measuredHz {
                        LabeledContent("GNSS rate", value: hz.formatted(.number.precision(.fractionLength(1))) + " Hz")
                    }
                    if let satellites = status.satellites {
                        LabeledContent("Satellites", value: satellites.formatted())
                    }
                } else {
                    ConnectHint()
                }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
            .padding(20)
            .background(surface, in: RoundedRectangle(cornerRadius: 19))

            if let status = wearable.status, status.capture.active || status.capture.hasData {
                CaptureControls(kind: nil)
            }

            ToolLink(tool: .diagnostics)
        }
        .toolbar(.hidden, for: .navigationBar)
    }
}

private struct ConnectHint: View {
    @EnvironmentObject private var wearable: Wearable

    var body: some View {
        Text("Join NeedForSpeed in iPhone Wi-Fi settings, then connect here.")
            .font(.subheadline)
            .foregroundStyle(muted)
        if wearable.connectionFailed {
            Text("If you already joined, enable Local Network in Settings → Apps → NeedForSpeed.")
                .font(.footnote)
                .foregroundStyle(muted)
        }
        Button(wearable.monitoring ? "Retry connection" : "Connect") { wearable.connect() }
            .buttonStyle(.borderedProminent)
            .foregroundStyle(ink)
            .disabled(wearable.connectionLabel == "Connecting")
    }
}

private struct CaptureControls: View {
    @EnvironmentObject private var wearable: Wearable
    let kind: RepKind?
    var distance = 10.0
    var low = 6.0
    var high = 7.0

    private var validSettings: Bool {
        guard let kind else { return false }
        return kind == .fly ? (5...1000).contains(distance) && (0.5...20).contains(low)
            && (0.5...20).contains(high) && high > low : (1...1000).contains(distance)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            if let status = wearable.status {
                if status.capture.active {
                    Text(recordingStatus(status)).font(.headline)
                    let seconds = Double(status.capture.elapsedMs) / 1000
                    Text("\(seconds, format: .number.precision(.fractionLength(1))) s · \(status.capture.accelSamples) accel · \(status.capture.gnssSamples) GNSS")
                        .font(.subheadline.monospacedDigit())
                        .foregroundStyle(muted)
                    captureButton("Stop & save") { await wearable.stopAndSave() }
                } else if status.capture.hasData && !wearable.isSaved(status) {
                    Text("Recording ready to save").font(.headline)
                    captureButton("Save recording") { await wearable.saveRecording() }
                } else {
                    if status.capture.hasData {
                        Label("Saved on this iPhone", systemImage: "checkmark.circle").foregroundStyle(lime)
                            .font(.subheadline)
                        if let recording = wearable.recordings.first(where: { $0.id == status.recordingID }) {
                            MemoButton(recording: recording)
                        }
                    }
                    if let kind {
                        if !status.readyToRecord {
                            Text("Recording needs a fresh outdoor GNSS fix and motion readings.")
                                .font(.footnote).foregroundStyle(muted)
                        }
                        captureButton("Start recording", enabled: status.readyToRecord && validSettings && !status.runActive) {
                            await wearable.startRecording(kind, distance: distance, low: low, high: high)
                        }
                    }
                }
                if wearable.busy { ProgressView() }
            } else {
                ConnectHint()
            }
            if let error = wearable.error {
                Text(error).font(.footnote).foregroundStyle(.orange)
            }
        }
    }

    private func captureButton(_ title: String, enabled: Bool = true, action: @escaping () async -> Void) -> some View {
        Button(title) { Task { await action() } }
            .buttonStyle(.borderedProminent)
            .foregroundStyle(ink)
            .disabled(wearable.busy || !enabled)
    }

    private func recordingStatus(_ status: WearableStatus) -> String {
        switch status.capture.repKind {
        case .free: return "Recording"
        case .acceleration:
            switch status.acceleration?.state {
            case "still": return "Stand still to arm"
            case "armed": return "Ready"
            case "running": return progress(status.acceleration?.distance ?? 0, status.acceleration?.target ?? 0)
            case "complete": return "Distance reached"
            default: return "Recording standing start"
            }
        case .fly:
            switch status.flyState {
            case "armed": return "Run up to target speed"
            case "flying": return progress(status.flyDistance, status.flyTarget)
            case "complete": return "Distance reached"
            default: return "Recording fly sprint"
            }
        }
    }

    private func progress(_ distance: Double, _ target: Double) -> String {
        distance.formatted(.number.precision(.fractionLength(1))) + " / " + target.formatted() + " m"
    }
}

private struct SetupView: View {
    @EnvironmentObject private var wearable: Wearable
    let tool: Tool

    @AppStorage("fly.distance") private var flyDistance = 30.0
    @AppStorage("fly.lowerSpeed") private var lowerSpeed = 8.0
    @AppStorage("fly.upperSpeed") private var upperSpeed = 8.6
    @AppStorage("acceleration.distance") private var accelerationDistance = 10.0
    @AppStorage("feedback.estimate") private var estimate = SpeedEstimate.responsive
    @AppStorage("feedback.sound") private var sound = FeedbackSound.chord
    @AppStorage("feedback.target") private var soundTarget = 8.0
    @AppStorage("feedback.band") private var soundBand = 0.1
    @AppStorage("feedback.volume") private var volume = 0.3

    var body: some View {
        Screen {
            PageHeading(tool.title, subtitle: tool.subtitle)

            switch tool {
            case .fly:
                settings("Rep setup") {
                    NumberSetting("Distance", value: $flyDistance, unit: "m", range: 5...1000)
                    Divider().overlay(line)
                    NumberSetting("Minimum speed", value: $lowerSpeed, unit: "m/s", range: 0.5...20)
                    Divider().overlay(line)
                    NumberSetting("Maximum speed", value: $upperSpeed, unit: "m/s", range: 0.5...20)
                }
                if lowerSpeed >= upperSpeed {
                    Text("Maximum speed must be above minimum speed.")
                        .font(.footnote)
                        .foregroundStyle(.orange)
                }
                Text("Track the run-up and distance on screen. Use the web interface for audio cues.")
                    .font(.footnote)
                    .foregroundStyle(muted)
                CaptureControls(kind: .fly, distance: flyDistance, low: lowerSpeed, high: upperSpeed)
            case .acceleration:
                settings("Rep setup") {
                    NumberSetting("Distance", value: $accelerationDistance, unit: "m", range: 1...1000)
                }
                Text("Stand still until Ready, then launch when you choose.")
                    .font(.subheadline)
                    .foregroundStyle(muted)
                CaptureControls(kind: .acceleration, distance: accelerationDistance)
            case .free:
                settings("Capture") {
                    FeatureRow(title: "GNSS + motion", subtitle: "Timed position, velocity, accelerometer and gyro samples.", symbol: "record.circle")
                }
                CaptureControls(kind: .free)
            case .timer:
                settings("Live speed") { estimatePicker.disabled(wearable.status?.runActive == true) }
                timerControls
            case .audio:
                settings("Sound setup") {
                    Picker("Sound", selection: $sound) {
                        ForEach(FeedbackSound.allCases, id: \.self) { Text($0.rawValue) }
                    }
                    .tint(lime)
                    if sound == .chord {
                        Divider().overlay(line)
                        NumberSetting("Target speed", value: $soundTarget, unit: "m/s", range: 0.5...15)
                        Divider().overlay(line)
                        NumberSetting("Target band ±", value: $soundBand, unit: "m/s", range: 0...0.5)
                    }
                    Divider().overlay(line)
                    VStack(alignment: .leading, spacing: 4) {
                        Text("Volume")
                        Slider(value: $volume, in: 0...1) { Text("Volume") }
                    }
                }
                settings("Live speed") { estimatePicker }
                Link("Open audio in the web interface", destination: Wearable.address)
            case .diagnostics:
                if let imu = wearable.status?.imu {
                    settings("Motion sensor") {
                        LabeledContent("Status", value: imu.fresh ? "Receiving" : "Waiting for readings")
                        if imu.fresh {
                            LabeledContent("Accelerometer (g)", value: axes(imu.accelG))
                            LabeledContent("Gyroscope (°/s)", value: axes(imu.gyroDps))
                        }
                    }
                } else {
                    ConnectHint()
                }
            }
        }
        .navigationBarTitleDisplayMode(.inline)
        .toolbarBackground(canvasColor, for: .navigationBar)
    }

    @ViewBuilder private var timerControls: some View {
        if let status = wearable.status {
            if let speed = status.selectedSpeed {
                LabeledContent("Speed", value: speed.formatted(.number.precision(.fractionLength(2))) + " m/s")
            }
            if status.runActive || status.runHasResult {
                LabeledContent("Distance", value: status.distanceM.formatted(.number.precision(.fractionLength(2))) + " m")
                LabeledContent("Elapsed", value: (Double(status.elapsedMs) / 1000).formatted(.number.precision(.fractionLength(1))) + " s")
                if status.missingMs > 300 {
                    Text("Some time was excluded because GNSS readings were missing.").font(.footnote).foregroundStyle(muted)
                }
            }
            Button(status.runActive ? "Stop timer" : "Start timer") {
                Task {
                    if status.runActive { await wearable.stopTimer() }
                    else { await wearable.startTimer(mode: estimate.commandValue) }
                }
            }
            .buttonStyle(.borderedProminent)
            .foregroundStyle(ink)
            .disabled(wearable.busy || (!status.runActive && (status.capture.active || status.selectedSpeed == nil)))
            if let error = wearable.error { Text(error).font(.footnote).foregroundStyle(.orange) }
        } else {
            ConnectHint()
        }
    }

    private func axes(_ values: [Double?]?) -> String {
        values?.map { $0?.formatted(.number.precision(.fractionLength(2))) ?? "—" }.joined(separator: " / ") ?? "—"
    }

    private var estimatePicker: some View {
        Picker("Estimate", selection: $estimate) {
            ForEach(SpeedEstimate.allCases, id: \.self) { Text($0.rawValue) }
        }
        .tint(lime)
    }

    private func settings<Content: View>(_ title: String, @ViewBuilder content: () -> Content) -> some View {
        VStack(alignment: .leading, spacing: 8) {
            SectionLabel(title)
            VStack(alignment: .leading, spacing: 10, content: content)
                .padding(14)
                .frame(maxWidth: .infinity, alignment: .leading)
                .background(surface, in: RoundedRectangle(cornerRadius: 15))
        }
    }
}

private enum SpeedEstimate: String, CaseIterable {
    case raw = "Raw GNSS"
    case responsive = "Responsive"
    case smooth = "Smoothed"

    var commandValue: String {
        switch self {
        case .raw: "raw"
        case .responsive: "responsive"
        case .smooth: "smoothed"
        }
    }
}

private enum FeedbackSound: String, CaseIterable {
    case chord = "Chord Lock"
    case tone = "Speed tone"
    case demo = "Indoor demo"
}

private struct NumberSetting: View {
    let title: String
    @Binding var value: Double
    let unit: String
    let range: ClosedRange<Double>
    @FocusState private var editing: Bool

    init(_ title: String, value: Binding<Double>, unit: String, range: ClosedRange<Double>) {
        self.title = title
        self._value = value
        self.unit = unit
        self.range = range
    }

    var body: some View {
        HStack {
            Text(title)
            Spacer(minLength: 12)
            TextField(title, value: $value, format: .number.precision(.fractionLength(0...2)))
                .keyboardType(.numbersAndPunctuation)
                .submitLabel(.done)
                .focused($editing)
                .onSubmit { editing = false }
                .multilineTextAlignment(.trailing)
                .monospacedDigit()
                .foregroundStyle(lime)
                .frame(width: 76)
                .accessibilityLabel(title)
            Text(unit)
                .foregroundStyle(muted)
        }
        .onChange(of: editing) { _, isEditing in
            guard !isEditing else { return }
            value = min(range.upperBound, max(range.lowerBound, value))
        }
    }
}

private struct Screen<Content: View>: View {
    @ViewBuilder let content: Content

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 19) { content }
                .frame(maxWidth: 600)
                .padding(.horizontal, 22)
                .padding(.top, 16)
                .padding(.bottom, 24)
                .frame(maxWidth: .infinity)
        }
        .scrollDismissesKeyboard(.interactively)
        .background(canvasColor.ignoresSafeArea())
        .toolbarBackground(canvasColor, for: .tabBar)
        .toolbarBackground(.visible, for: .tabBar)
    }
}

private struct PageHeading: View {
    let title: String
    let subtitle: String

    init(_ title: String, subtitle: String) {
        self.title = title
        self.subtitle = subtitle
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 5) {
            Text(title)
                .font(.largeTitle.bold())
                .accessibilityAddTraits(.isHeader)
            Text(subtitle)
                .font(.subheadline)
                .foregroundStyle(muted)
        }
    }
}

private struct SectionLabel: View {
    let title: String

    init(_ title: String) { self.title = title }

    var body: some View {
        Text(title.uppercased())
            .font(.system(.caption2, design: .monospaced, weight: .semibold))
            .tracking(1.3)
            .foregroundStyle(muted)
            .accessibilityAddTraits(.isHeader)
    }
}

private struct ToolLink: View {
    let tool: Tool

    var body: some View {
        NavigationLink(value: tool) {
            FeatureRow(title: tool.title, subtitle: tool.subtitle, symbol: tool.symbol, navigates: true)
        }
        .buttonStyle(.plain)
    }
}

private struct FeatureRow: View {
    let title: String
    let subtitle: String
    let symbol: String
    var navigates = false

    var body: some View {
        HStack(spacing: 13) {
            Image(systemName: symbol)
                .font(.body.weight(.medium))
                .foregroundStyle(lime)
                .frame(width: 40, height: 40)
                .background(surface, in: RoundedRectangle(cornerRadius: 11))
                .accessibilityHidden(true)
            VStack(alignment: .leading, spacing: 3) {
                Text(title).font(.subheadline.weight(.semibold))
                Text(subtitle).font(.caption).foregroundStyle(muted)
            }
            Spacer(minLength: 6)
            if navigates {
                Image(systemName: "chevron.right")
                    .font(.caption2.weight(.semibold))
                    .foregroundStyle(muted)
                    .accessibilityHidden(true)
            }
        }
        .padding(.vertical, 8)
        .frame(minHeight: 54)
        .contentShape(Rectangle())
        .accessibilityElement(children: .combine)
    }
}

#Preview {
    ContentView()
}
