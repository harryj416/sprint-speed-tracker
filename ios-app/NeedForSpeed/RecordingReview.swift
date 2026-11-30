import SwiftUI
import WebKit

struct RecordingReview: UIViewRepresentable {
    let recording: RawRecording

    func makeCoordinator() -> Coordinator { Coordinator(recording: recording) }

    func makeUIView(context: Context) -> WKWebView {
        let configuration = WKWebViewConfiguration()
        configuration.websiteDataStore = .nonPersistent()
        let view = WKWebView(frame: .zero, configuration: configuration)
        view.navigationDelegate = context.coordinator
        view.isOpaque = false
        view.backgroundColor = .clear
        view.scrollView.backgroundColor = .clear
        if let resource = Bundle.main.url(forResource: "review", withExtension: "html") {
            view.loadFileURL(resource, allowingReadAccessTo: resource.deletingLastPathComponent())
        } else {
            view.loadHTMLString("<p style='color:white'>Review resources are missing.</p>", baseURL: nil)
        }
        return view
    }

    func updateUIView(_ uiView: WKWebView, context: Context) {}

    final class Coordinator: NSObject, WKNavigationDelegate {
        let recording: RawRecording
        private var delivered = false

        init(recording: RawRecording) { self.recording = recording }

        func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
            guard !delivered else { return }
            delivered = true
            do {
                let bytes = try Data(contentsOf: recording.url)
                Task { @MainActor in
                    do {
                        _ = try await webView.callAsyncJavaScript(
                            "return window.loadRecording(encoded);",
                            arguments: ["encoded": bytes.base64EncodedString()],
                            in: nil, contentWorld: .page
                        )
                    } catch {
                        _ = try? await webView.evaluateJavaScript("window.showReviewError('Could not display the recording.')")
                    }
                }
            } catch {
                webView.evaluateJavaScript("window.showReviewError('Could not open the raw recording.')")
            }
        }
    }
}
