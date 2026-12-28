import AVFAudio
import UIKit

extension VoiceModule {
  var ready: Bool {
    Task { await exercise() }
    return true
  }

  private func exercise() async {
    let center = NotificationCenter.default
    let token = center.addObserver(forName: .init("VoiceInputWritten"), object: nil, queue: .main) {
      [weak self] _ in
      MainActor.assumeIsolated { self?.inputWritten = true }
    }
    defer { center.removeObserver(token) }
    let refusals = [
      ("Video", "camera"), ("Video", "microphone"), ("Record", "microphone"),
      ("Record", "recorder"),
    ]
    var stage = "Refuse"
    var codes: [String] = []
    let settings = UserDefaults.standard
    func resetInput() {
      settings.removeObject(forKey: "denyCapture")
      settings.removeObject(forKey: "rejectStart")
    }
    defer { resetInput() }
    let deadline = ContinuousClock.now + .seconds(22)
    while ContinuousClock.now < deadline {
      let views = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }
        .filter { $0.activationState == .foregroundActive }
        .compactMap(\.keyWindow).flatMap { $0.descendants }
      func button(_ label: String) -> UIButton? {
        views.compactMap { $0 as? UIButton }.first {
          $0.accessibilityLabel == label && $0.isEnabled
        }
      }
      func shows(_ text: String) -> Bool {
        views.contains { $0.accessibilityLabel == text || ($0 as? UILabel)?.text == text }
      }
      switch stage {
      case "Refuse":
        let (label, cause) = refusals[codes.count]
        if let start = button(label) {
          settings.set(cause, forKey: "denyCapture")
          settings.set(cause == "recorder", forKey: "rejectStart")
          start.sendActions(for: .touchUpInside)
          stage = "Failure \(codes.count + 1) "
        }
      case let prefix where prefix.hasPrefix("Failure"):
        let labels = views.compactMap { ($0 as? UILabel)?.text ?? $0.accessibilityLabel }
        if let reply = labels.first(where: { $0.hasPrefix(prefix) }) {
          codes.append(String(reply.dropFirst(prefix.count)))
          resetInput()
          stage = codes.count < refusals.count ? "Refuse" : "Record"
        }
      case "Record":
        if let record = button("Record") {
          record.sendActions(for: .touchUpInside)
          stage = "Stop"
        }
      case "Stop":
        if inputWritten, shows("Half"), let stop = button("Stop") {
          stop.sendActions(for: .touchUpInside)
          stage = "Recognize"
        }
      case "Recognize", "Retry":
        if shows("Silent"), let attempt = button("Recognize"),
          stage == "Recognize" || shows("Retry")
        {
          attempt.sendActions(for: .touchUpInside)
          stage = stage == "Recognize" ? "Retry" : "Recognized"
        }
      case "Recognized":
        if shows("Recognized"), let record = button("Record") {
          record.sendActions(for: .touchUpInside)
          stage = "Restart"
        }
      case "Restart":
        if shows("Half"), shows("Playing") {
          let audio = AVAudioSession.sharedInstance()
          guard audio.category == .playAndRecord, audio.categoryOptions.contains(.defaultToSpeaker)
          else {
            return report("Playback took the recorder's session: \(audio.category.rawValue)", codes)
          }
          center.post(name: .init("InterruptVoice"), object: nil)
          stage = "Interrupt"
        }
      case "Interrupt":
        if shows("Silent"), let observe = button("Observe") {
          observe.sendActions(for: .touchUpInside)
          stage = "Idle"
        }
      default:
        if shows("Idle") {
          report("Recognized", codes)
          return
        }
      }
      try? await Task.sleep(for: .milliseconds(100))
    }
    report("Waiting for " + stage, codes)
  }

  private func report(_ status: String, _ codes: [String]) {
    let data = try! JSONSerialization.data(withJSONObject: [
      "status": status, "bytes": count, "codes": codes,
    ])
    try! data.write(
      to: URL.documentsDirectory.appendingPathComponent("recording.json"), options: .atomic)
  }
}

extension UIView {
  fileprivate var descendants: [UIView] { [self] + subviews.flatMap(\.descendants) }
}
