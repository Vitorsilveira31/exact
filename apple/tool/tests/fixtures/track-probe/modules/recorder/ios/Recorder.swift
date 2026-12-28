import CoreLocation
import ExactAppModules
import ExactModules
import Foundation

final class RecorderModule: ExactModule {
  private let track = Track()

  /// Rejoin a recording that was in progress when the process ended.
  func launch() {
    guard UserDefaults.standard.bool(forKey: Track.recording) else { return }
    if track.manager.authorizationStatus == .authorizedWhenInUse {
      track.record()
    } else {
      track.stop()
    }
  }

  func start(context call: CallContext, args: LocalRecorder_StartArgs) async throws -> String {
    try await context.present(call) { _, reply in
      let manager = self.track.manager
      manager.delegate = self.track
      switch manager.authorizationStatus {
      case .notDetermined:
        self.track.prompt = reply
        manager.requestWhenInUseAuthorization()
      case .authorizedWhenInUse:
        self.track.record()
        reply.send("Recording")
      default:
        throw ModuleCallError.grantDenied(capability: "geolocation")
      }
      return { self.track.stop() }
    }
  }

  func stop(context: CallContext, args: LocalRecorder_StopArgs) async throws -> String {
    track.stop()
    return "Stopped"
  }

  func samples(context: CallContext) -> AsyncStream<String> {
    track.samples.stream
  }

  override func destroy() {
    track.stop()
    track.samples.continuation.finish()
  }
}

@MainActor
private final class Track: NSObject, @preconcurrency CLLocationManagerDelegate {
  static let recording = "TrackProbe.recording"
  let manager = CLLocationManager()
  var prompt: ExactSDKReply<String>?
  let samples = AsyncStream<String>.makeStream(bufferingPolicy: .bufferingNewest(32))

  // iOS starts the app again for updates that a background activity session holds.
  // https://developer.apple.com/documentation/corelocation/clbackgroundactivitysession
  private var activity: CLBackgroundActivitySession?
  private var updates: Task<Void, Never>?

  func record() {
    UserDefaults.standard.set(true, forKey: Self.recording)
    manager.delegate = self
    activity = activity ?? CLBackgroundActivitySession()
    updates?.cancel()
    updates = Task {
      do {
        for try await update in CLLocationUpdate.liveUpdates(.fitness) {
          guard !Task.isCancelled else { return }
          guard let location = update.location else { continue }
          let time = String(location.timestamp.timeIntervalSince1970)
          print("TrackProbe sample", time)
          samples.continuation.yield(time)
        }
      } catch {
        if !Task.isCancelled { stop() }
      }
    }
  }

  func stop() {
    UserDefaults.standard.removeObject(forKey: Self.recording)
    updates?.cancel()
    updates = nil
    activity?.invalidate()
    activity = nil
    manager.delegate = nil
    prompt?.fail(ModuleCallError.grantDenied(capability: "geolocation"))
    prompt = nil
  }

  func locationManagerDidChangeAuthorization(_ manager: CLLocationManager) {
    switch manager.authorizationStatus {
    case .notDetermined where prompt != nil: break
    case .authorizedWhenInUse:
      prompt?.send("Press Start to record.")
      prompt = nil
    default: stop()
    }
  }
}
