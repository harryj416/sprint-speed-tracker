import SwiftUI
import Speech
import AVFoundation

@MainActor
final class MemoDictation: ObservableObject {
    enum Phase {
        case idle, requesting, listening, finishing
    }

    @Published private(set) var phase: Phase = .idle
    @Published private(set) var transcript = ""
    @Published private(set) var error: String?

    private let engine = AVAudioEngine()
    private let recognizer = SFSpeechRecognizer(locale: .current)
    private var request: SFSpeechAudioBufferRecognitionRequest?
    private var recognitionTask: SFSpeechRecognitionTask?
    private var finishTimeout: Task<Void, Never>?
    private var generation = UUID()
    private var tapInstalled = false
    private var sessionActive = false

    func start() async {
        guard phase == .idle else { return }
        let token = UUID()
        generation = token
        transcript = ""
        error = nil
        phase = .requesting

        guard let recognizer, recognizer.supportsOnDeviceRecognition else {
            fail("On-device dictation is unavailable for this language. You can type the memo instead.")
            return
        }

        let authorization = await withCheckedContinuation { continuation in
            SFSpeechRecognizer.requestAuthorization { continuation.resume(returning: $0) }
        }
        guard token == generation else { return }
        guard authorization == .authorized else {
            fail("Allow Speech Recognition in Settings to dictate a memo.")
            return
        }
        let microphoneAllowed = await withCheckedContinuation { continuation in
            AVAudioApplication.requestRecordPermission { continuation.resume(returning: $0) }
        }
        guard token == generation else { return }
        guard microphoneAllowed else {
            fail("Allow microphone access in Settings to dictate a memo.")
            return
        }
        guard recognizer.isAvailable else {
            fail("Dictation is temporarily unavailable. Try again or type your memo.")
            return
        }

        do {
            let session = AVAudioSession.sharedInstance()
            try session.setCategory(.record, mode: .measurement)
            try session.setActive(true)
            sessionActive = true

            let input = engine.inputNode
            let format = input.outputFormat(forBus: 0)
            guard format.sampleRate > 0, format.channelCount > 0 else {
                fail("The microphone is unavailable.")
                return
            }

            let request = SFSpeechAudioBufferRecognitionRequest()
            request.shouldReportPartialResults = true
            request.requiresOnDeviceRecognition = true
            request.taskHint = .dictation
            self.request = request
            input.installTap(onBus: 0, bufferSize: 1024, format: format) { buffer, _ in
                request.append(buffer)
            }
            tapInstalled = true
            recognitionTask = recognizer.recognitionTask(with: request) { [weak self] result, error in
                // A stopped or replaced session must never change another memo.
                Task { @MainActor [weak self] in
                    guard let self, self.generation == token else { return }
                    if let result {
                        self.transcript = result.bestTranscription.formattedString
                        if result.isFinal {
                            self.reset()
                            return
                        }
                    }
                    if let error {
                        self.fail(self.transcript.isEmpty ? error.localizedDescription : "Dictation ended. Review the text below.")
                    }
                }
            }
            engine.prepare()
            try engine.start()
            phase = .listening
        } catch {
            fail(error.localizedDescription)
        }
    }

    func finish() {
        guard phase == .listening else { return }
        phase = .finishing
        stopMicrophone()
        request?.endAudio()
        recognitionTask?.finish()
        // Allow the recognizer to deliver the last words after input stops.
        let token = generation
        finishTimeout = Task { @MainActor [weak self] in
            try? await Task.sleep(for: .seconds(2))
            guard !Task.isCancelled, let self, self.generation == token else { return }
            self.reset()
        }
    }

    func cancel() {
        reset()
    }

    private func fail(_ message: String) {
        reset()
        error = message
    }

    private func stopMicrophone() {
        engine.stop()
        if tapInstalled {
            engine.inputNode.removeTap(onBus: 0)
            tapInstalled = false
        }
        if sessionActive {
            try? AVAudioSession.sharedInstance().setActive(false, options: .notifyOthersOnDeactivation)
            sessionActive = false
        }
    }

    private func reset() {
        generation = UUID()
        finishTimeout?.cancel()
        finishTimeout = nil
        stopMicrophone()
        recognitionTask?.cancel()
        recognitionTask = nil
        request = nil
        phase = .idle
    }
}

struct RepMemoEditor: View {
    @EnvironmentObject private var wearable: Wearable
    @Environment(\.dismiss) private var dismiss
    @Environment(\.scenePhase) private var scenePhase
    @StateObject private var dictation = MemoDictation()
    @State private var draft: String
    @State private var prefix = ""
    @State private var saveError: String?
    @FocusState private var keyboardFocused: Bool
    let recording: RawRecording

    init(recording: RawRecording, memo: String) {
        self.recording = recording
        _draft = State(initialValue: memo)
    }

    var body: some View {
        NavigationStack {
            VStack(alignment: .leading, spacing: 14) {
                HStack {
                    Text(recording.header.capture.repKind.title)
                        .foregroundStyle(.secondary)
                    Spacer()
                    Button {
                        if dictation.phase == .listening {
                            dictation.finish()
                        } else if dictation.phase == .idle {
                            keyboardFocused = false
                            prefix = draft
                            Task { await dictation.start() }
                        }
                    } label: {
                        Image(systemName: dictation.phase == .listening ? "stop.circle.fill" : "mic.fill")
                            .font(.title3)
                            .frame(width: 44, height: 44)
                            .background(dictation.phase == .listening ? Color.red.opacity(0.25) : Color.secondary.opacity(0.13), in: Circle())
                    }
                    .disabled(dictation.phase == .requesting || dictation.phase == .finishing)
                    .accessibilityLabel(dictation.phase == .listening ? "Stop dictation" : "Dictate memo")
                }

                ZStack(alignment: .topLeading) {
                    if draft.isEmpty {
                        Text("e.g. Rep 3 · 30 m fly, lane 2, strong crosswind")
                            .foregroundStyle(.secondary)
                            .padding(.horizontal, 13)
                            .padding(.top, 15)
                            .allowsHitTesting(false)
                    }
                    TextEditor(text: $draft)
                        .scrollContentBackground(.hidden)
                        .padding(8)
                        .focused($keyboardFocused)
                        .disabled(dictation.phase != .idle)
                        .accessibilityLabel("Rep memo")
                }
                .frame(minHeight: 156, maxHeight: 220)
                .background(Color.secondary.opacity(0.12), in: RoundedRectangle(cornerRadius: 12))

                switch dictation.phase {
                case .idle:
                    Text("Tap the microphone to dictate, or type your note.")
                        .font(.footnote).foregroundStyle(.secondary)
                case .requesting:
                    Text("Preparing dictation…").font(.footnote).foregroundStyle(.secondary)
                case .listening:
                    Label("Listening · tap to stop", systemImage: "waveform")
                        .font(.footnote).foregroundStyle(.red)
                case .finishing:
                    Text("Finishing transcription…").font(.footnote).foregroundStyle(.secondary)
                }

                if let error = dictation.error ?? saveError {
                    Text(error).font(.footnote).foregroundStyle(.orange)
                }
                Spacer(minLength: 0)
            }
            .padding(20)
            .navigationTitle("Rep memo")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .cancellationAction) {
                    Button("Cancel") { dictation.cancel(); dismiss() }
                }
                ToolbarItem(placement: .confirmationAction) {
                    Button("Save") {
                        do {
                            try wearable.saveMemo(draft, for: recording)
                            dismiss()
                        } catch {
                            saveError = error.localizedDescription
                        }
                    }
                    .fontWeight(.semibold)
                    .disabled(dictation.phase != .idle)
                }
            }
            .onChange(of: dictation.transcript) { _, text in
                let separator = prefix.isEmpty || prefix.last?.isWhitespace == true ? "" : " "
                draft = text.isEmpty ? prefix : prefix + separator + text
            }
            .onReceive(NotificationCenter.default.publisher(for: AVAudioSession.interruptionNotification)) { _ in
                dictation.cancel()
            }
            .onChange(of: scenePhase) { _, phase in
                if phase == .background { dictation.cancel() }
            }
            .onDisappear { dictation.cancel() }
        }
    }
}
