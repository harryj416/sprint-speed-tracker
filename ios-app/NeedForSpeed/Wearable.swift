import Foundation
import SwiftUI

enum RepKind: String, Decodable {
    case free, acceleration, fly

    var title: String {
        switch self {
        case .free: "Free recording"
        case .acceleration: "Standing start"
        case .fly: "Fly sprint"
        }
    }
}

struct WearableStatus: Decodable {
    let bootId: String
    let fix: Bool
    let measuredHz: Double?
    let satellites: Int?
    let selectedSpeed: Double?
    let runActive: Bool
    let runHasResult: Bool
    let elapsedMs: Int
    let distanceM: Double
    let missingMs: Int
    let flyState: String
    let flyDistance: Double
    let flyTarget: Double
    let acceleration: Acceleration?
    let capture: Capture
    let imu: IMU

    struct Capture: Decodable {
        let id: UInt32
        let repKind: RepKind
        let active: Bool
        let available: Bool
        let hasData: Bool
        let elapsedMs: Int
        let accelSamples: Int
        let gyroSamples: Int
        let gnssSamples: Int
        let reason: String
    }

    struct Acceleration: Decodable {
        let state: String
        let distance: Double
        let target: Double
    }

    struct IMU: Decodable {
        let fresh: Bool
        let readHz: Double?
        let accelG: [Double?]?
        let gyroDps: [Double?]?
    }

    var recordingID: String { "\(bootId)-\(capture.id)" }
    var readyToRecord: Bool {
        fix && selectedSpeed != nil && (measuredHz ?? 0) >= 8 && imu.fresh && capture.available
    }
}

struct RawRecording: Identifiable {
    struct Header: Decodable {
        let format: Int
        let bootId: String
        let capture: WearableStatus.Capture
        let imuCount: Int
        let gpsCount: Int
        let clockCount: Int
        let eventCount: Int

        var id: String { "\(bootId)-\(capture.id)" }
    }

    let header: Header
    let url: URL
    let savedAt: Date

    var id: String { header.id }

    static func validate(_ bytes: Data) throws -> Header {
        guard bytes.count >= 12, bytes.prefix(8) == Data("NFSRAW1\n".utf8) else {
            throw WearableError.invalidRecording
        }
        let headerSize = bytes.dropFirst(8).prefix(4).enumerated().reduce(0) { result, byte in
            result | (Int(byte.element) << (8 * byte.offset))
        }
        guard (1...20_000).contains(headerSize), bytes.count >= 12 + headerSize else {
            throw WearableError.invalidRecording
        }

        let header = try JSONDecoder().decode(Header.self, from: bytes.dropFirst(12).prefix(headerSize))
        guard header.format == 1, (1...8).contains(header.bootId.count),
              header.bootId.utf8.allSatisfy({ (48...57).contains($0) || (97...102).contains($0) }),
              !header.capture.active, header.capture.hasData,
              (0...175_000).contains(header.imuCount), (0...2_000).contains(header.gpsCount),
              (0...2_000).contains(header.clockCount), (0...128).contains(header.eventCount),
              12 + headerSize + 20 * header.imuCount + 104 * header.gpsCount
                + 20 * header.clockCount + 16 * header.eventCount == bytes.count else {
            throw WearableError.invalidRecording
        }
        return header
    }
}

enum WearableError: LocalizedError {
    case http(String), invalidRecording, recordingChanged, saveFirst

    var errorDescription: String? {
        switch self {
        case .http(let message): message
        case .invalidRecording: "The recording download was incomplete or unreadable. Try Save recording again."
        case .recordingChanged: "The wearable recording changed during transfer. Reconnect and try saving again."
        case .saveFirst: "Save the recording on the wearable before starting another rep."
        }
    }
}

@MainActor
final class Wearable: ObservableObject {
    @Published private(set) var status: WearableStatus?
    @Published private(set) var monitoring = UserDefaults.standard.bool(forKey: "wearable.connected")
    @Published private(set) var busy = false
    @Published private(set) var recordings: [RawRecording] = []
    @Published private(set) var memos: [String: String] = [:]
    @Published private(set) var error: String?
    @Published private(set) var connectionFailed = false
    @Published private(set) var libraryError: String?

    static let address = URL(string: "http://192.168.4.1")!
    private let session: URLSession
    private let directory: URL
    private var revision = 0
    private var failedSave: String?

    init(directory: URL? = nil, session: URLSession? = nil) {
        let config = URLSessionConfiguration.ephemeral
        config.timeoutIntervalForRequest = 4
        config.timeoutIntervalForResource = 35
        config.requestCachePolicy = .reloadIgnoringLocalCacheData
        self.session = session ?? URLSession(configuration: config)
        self.directory = directory ?? URL.applicationSupportDirectory.appending(path: "Raw recordings")
        loadLibrary()
    }

    var connectionLabel: String {
        if status != nil { return "Connected" }
        return monitoring && !connectionFailed ? "Connecting" : "Offline"
    }

    func connect() {
        connectionFailed = false
        monitoring = true
    }

    func isSaved(_ status: WearableStatus) -> Bool {
        recordings.contains { $0.id == status.recordingID }
    }

    func monitor() async {
        while !Task.isCancelled {
            if !busy {
                let requestRevision = revision
                do {
                    let current = try await readStatus()
                    guard !Task.isCancelled else { return }
                    if requestRevision == revision {
                        status = current
                        connectionFailed = false
                        UserDefaults.standard.set(true, forKey: "wearable.connected")
                        if current.capture.hasData && !current.capture.active &&
                            !isSaved(current) && failedSave != current.recordingID {
                            await saveRecording()
                        }
                    }
                } catch {
                    if !Task.isCancelled && requestRevision == revision {
                        status = nil
                        connectionFailed = true
                    }
                }
            }
            try? await Task.sleep(for: .milliseconds(status?.capture.active == true ? 400 : 1000))
        }
    }

    func startRecording(_ kind: RepKind, distance: Double, low: Double, high: Double) async {
        await perform {
            let current = try await readStatus()
            status = current
            guard !current.capture.active else { throw WearableError.http("A recording is already running.") }
            if current.capture.hasData {
                guard isSaved(current) else { throw WearableError.saveFirst }
                // Revalidate the saved file before releasing the ESP's copy.
                guard let copy = recordings.first(where: { $0.id == current.recordingID }),
                      let header = try? RawRecording.validate(Data(contentsOf: copy.url)),
                      header.id == current.recordingID else { throw WearableError.saveFirst }
            }
            let path = kind == .fly ? "/fly/start" : "/capture/start"
            var fields = ["metres": String(distance)]
            if current.capture.hasData { fields["replace"] = "1" }
            if kind == .fly {
                fields["low"] = String(low)
                fields["high"] = String(high)
            } else {
                fields["kind"] = kind.rawValue
            }
            status = try await command(path, fields: fields)
            failedSave = nil
        }
    }

    func stopAndSave() async {
        await perform {
            let stopped = try await command("/capture/stop")
            status = stopped
            if stopped.capture.hasData { try await download(stopped) }
        }
    }

    func saveRecording() async {
        await perform {
            let current = try await readStatus()
            status = current
            guard !current.capture.active && current.capture.hasData else {
                throw WearableError.http("Stop the recording before saving.")
            }
            try await download(current)
        }
    }

    func startTimer(mode: String) async {
        await perform {
            status = try await command("/mode", fields: ["value": mode])
            status = try await command("/start")
        }
    }

    func stopTimer() async {
        await perform { status = try await command("/stop") }
    }

    private func perform(_ action: () async throws -> Void) async {
        guard !busy else { return }
        busy = true
        revision += 1
        error = nil
        defer { busy = false }
        do { try await action() }
        catch {
            if !Task.isCancelled { self.error = error.localizedDescription }
        }
    }

    private func download(_ current: WearableStatus) async throws {
        do {
            let bytes = try await request("/capture/binary")
            let header = try RawRecording.validate(bytes)
            guard header.id == current.recordingID else { throw WearableError.recordingChanged }
            try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
            let url = directory.appending(path: "NeedForSpeed-\(header.id).nfs")
            try bytes.write(to: url, options: .atomic)
            recordings.removeAll { $0.id == header.id }
            let recording = RawRecording(header: header, url: url, savedAt: .now)
            recordings.insert(recording, at: 0)
            loadMemo(for: recording)
            failedSave = nil
        } catch {
            if !Task.isCancelled { failedSave = current.recordingID }
            throw error
        }
    }

    func importRecording(_ source: URL) throws {
        let scoped = source.startAccessingSecurityScopedResource()
        defer { if scoped { source.stopAccessingSecurityScopedResource() } }
        let bytes = try Data(contentsOf: source)
        let header = try RawRecording.validate(bytes)
        if let existing = recordings.first(where: { $0.id == header.id }) {
            guard try Data(contentsOf: existing.url) == bytes else { throw WearableError.recordingChanged }
            return
        }
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
        let url = directory.appending(path: "NeedForSpeed-\(header.id).nfs")
        // An existing unreadable file should remain available for recovery.
        if FileManager.default.fileExists(atPath: url.path) {
            guard try Data(contentsOf: url) == bytes else { throw WearableError.recordingChanged }
        } else {
            try bytes.write(to: url, options: .atomic)
        }
        let recording = RawRecording(header: header, url: url, savedAt: .now)
        recordings.insert(recording, at: 0)
        loadMemo(for: recording)
    }

    func memoURL(for recording: RawRecording) -> URL {
        recording.url.deletingPathExtension().appendingPathExtension("memo.txt")
    }

    func memo(for recording: RawRecording) -> String {
        memos[recording.id] ?? ""
    }

    func saveMemo(_ text: String, for recording: RawRecording) throws {
        try text.write(to: memoURL(for: recording), atomically: true, encoding: .utf8)
        memos[recording.id] = text
    }

    func shareItems(for recording: RawRecording) -> [URL] {
        if !memo(for: recording).trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
            return [recording.url, memoURL(for: recording)]
        }
        return [recording.url]
    }

    private func loadMemo(for recording: RawRecording) {
        let url = memoURL(for: recording)
        guard FileManager.default.fileExists(atPath: url.path) else { return }
        do {
            memos[recording.id] = try String(contentsOf: url, encoding: .utf8)
        } catch {
            libraryError = "Some saved memos couldn’t be read."
        }
    }

    private func loadLibrary() {
        do {
            try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
            let files = try FileManager.default.contentsOfDirectory(
                at: directory, includingPropertiesForKeys: [.contentModificationDateKey]
            )
            for file in files where file.pathExtension == "nfs" {
                do {
                    let header = try RawRecording.validate(Data(contentsOf: file, options: .mappedIfSafe))
                    let date = try file.resourceValues(forKeys: [.contentModificationDateKey]).contentModificationDate
                    let recording = RawRecording(header: header, url: file, savedAt: date ?? .distantPast)
                    recordings.append(recording)
                    loadMemo(for: recording)
                } catch {
                    libraryError = "Some saved files couldn’t be read."
                }
            }
            recordings.sort { $0.savedAt > $1.savedAt }
        } catch {
            libraryError = "Couldn’t open the workout library."
        }
    }

    private func readStatus() async throws -> WearableStatus {
        try JSONDecoder().decode(WearableStatus.self, from: await request("/status"))
    }

    private func command(_ path: String, fields: [String: String] = [:]) async throws -> WearableStatus {
        try JSONDecoder().decode(WearableStatus.self, from: await request(path, fields: fields))
    }

    private func request(_ path: String, fields: [String: String]? = nil) async throws -> Data {
        var request = URLRequest(url: URL(string: path, relativeTo: Self.address)!.absoluteURL)
        if let fields {
            var body = URLComponents()
            body.queryItems = fields.map { URLQueryItem(name: $0.key, value: $0.value) }
            request.httpMethod = "POST"
            request.setValue("application/x-www-form-urlencoded", forHTTPHeaderField: "Content-Type")
            request.httpBody = body.percentEncodedQuery?.replacingOccurrences(of: "+", with: "%2B").data(using: .utf8)
        }
        let (bytes, response) = try await session.data(for: request)
        guard let http = response as? HTTPURLResponse else { throw URLError(.badServerResponse) }
        guard (200...299).contains(http.statusCode) else {
            throw WearableError.http(String(decoding: bytes.prefix(500), as: UTF8.self))
        }
        return bytes
    }
}
