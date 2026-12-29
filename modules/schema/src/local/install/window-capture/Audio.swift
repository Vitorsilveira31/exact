import CoreMedia
import ExactAppModules
import ExactModules
import ScreenCaptureKit

extension WindowCaptureModule {
  func windowAudioScope(
    context: CallContext, args: LocalWindowCapture_WindowAudioScopeArgs
  ) async throws -> WindowAudioScope {
    WindowAudio.scope
  }
}

final class WindowAudio: NSObject, SCStreamOutput, Sendable {
  static let scope = WindowAudioScope.application

  struct Sample {
    let buffer: CMSampleBuffer
    var captureTime: CMTime { buffer.presentationTimeStamp }
  }

  private let active: @Sendable () -> Bool
  private let receive: @Sendable (Sample) -> Void

  init(active: @escaping @Sendable () -> Bool, receive: @escaping @Sendable (Sample) -> Void) {
    self.active = active
    self.receive = receive
  }

  @MainActor @available(macOS 15.2, *)
  func attach(to stream: SCStream, filter: SCContentFilter) -> Bool {
    guard filter.style == .window, filter.includedWindows.count == 1,
      filter.includedWindows.first?.owningApplication != nil
    else { return false }
    do {
      try stream.addStreamOutput(
        self, type: .audio, sampleHandlerQueue: DispatchQueue(label: "window-capture.audio"))
      return true
    } catch {
      return false
    }
  }

  func stream(
    _ stream: SCStream, didOutputSampleBuffer sample: CMSampleBuffer, of type: SCStreamOutputType
  ) {
    guard type == .audio, sample.isValid, sample.dataReadiness == .ready,
      sample.formatDescription?.mediaType == .audio, sample.numSamples > 0,
      sample.presentationTimeStamp.isNumeric, active()
    else { return }
    receive(Sample(buffer: sample))
  }
}
