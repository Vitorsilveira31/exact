import UIKit

// The first publication can fail because session creation already failed.
final class Startup {
  let refusal: StaticString
  let acceptsMetrics: Bool
  var reads = 0
  var measurement: PublishedButtons?

  init(refusal: StaticString = "", acceptsMetrics: Bool = true) {
    self.refusal = refusal
    self.acceptsMetrics = acceptsMetrics
  }

  var raw: UnsafeMutableRawPointer { Unmanaged.passUnretained(self).toOpaque() }

  static func from(_ raw: UnsafeMutableRawPointer) -> Startup {
    Unmanaged<Startup>.fromOpaque(raw).takeUnretainedValue()
  }
}

@MainActor
func checkButtonStartup() {
  func check(_ refusal: StaticString, accepts: Bool, expected: String?) {
    let startup = Startup(refusal: refusal, acceptsMetrics: accepts)
    let view = SessionView()
    view.traitOverrides.displayScale = 2
    do {
      try ButtonEnvironment.install(view, startup.raw, false)
      precondition(expected == nil)
    } catch let error as NSError {
      precondition(error.domain == expected, "Unexpected startup error: \(error.domain)")
    }
    precondition(startup.reads == (accepts ? 0 : 1))
    precondition((startup.measurement != nil) == accepts, "unexpected snapshot after publication")
  }
  check("plan rejected", accepts: false, expected: "plan rejected")
  check(
    "", accepts: false, expected: "Could not capture native button measurements for this session")
  check("unrelated", accepts: true, expected: nil)
}

final class SessionView: UIView {
  var session: UnsafeMutableRawPointer?
  func symbolImage(_ key: String) -> UIImage? { nil }
  func take() {}
  func refuse(_ message: String) { fatalError(message) }
}

struct ExactSceneMetrics {
  var width, height, baseline: Float
}

let admittedButtons = [ButtonFace(style: 4, size: 3): ["1×"]]
let admittedButtonSymbols: [(String, String)] = []

typealias Measure = (
  UnsafeMutableRawPointer?, UInt32, UInt32, UnsafePointer<UInt8>?, Int, Int32, Int32, Int32,
  UnsafeMutablePointer<ExactSceneMetrics>?
) -> Void

final class PublishedButtons: @unchecked Sendable {
  let context: UnsafeMutableRawPointer
  let measure: Measure
  let release: (UnsafeMutableRawPointer?) -> Void

  init(
    _ context: UnsafeMutableRawPointer, _ measure: @escaping Measure,
    _ release: @escaping (UnsafeMutableRawPointer?) -> Void
  ) {
    self.context = context
    self.measure = measure
    self.release = release
  }

  deinit { release(context) }

  func read(_ key: UInt32) async -> ExactSceneMetrics {
    await withCheckedContinuation { result in
      DispatchQueue.global(qos: .userInitiated).async {
        precondition(!Thread.isMainThread)
        var metrics = ExactSceneMetrics(width: .nan, height: .nan, baseline: .nan)
        var title = "1×"
        title.withUTF8 {
          self.measure(self.context, 4, key, $0.baseAddress, $0.count, 0, 0, -1, &metrics)
        }
        result.resume(returning: metrics)
      }
    }
  }
}

func publishButtonMetrics<Symbol>(
  _ raw: UnsafeMutableRawPointer, _ generation: UInt64, _ context: UnsafeMutableRawPointer,
  _ measure: @escaping Measure, _ symbol: Symbol,
  _ release: @escaping (UnsafeMutableRawPointer?) -> Void
) -> Bool {
  let startup = Startup.from(raw)
  guard startup.acceptsMetrics else {
    release(context)
    return false
  }
  startup.measurement = PublishedButtons(context, measure, release)
  return true
}

func exact_session_open(_ raw: UnsafeMutableRawPointer, _ bytes: UnsafePointer<UInt8>, _ count: Int)
  -> Bool
{
  fatalError("unexpected open")
}

func exact_session_error(_ raw: UnsafeMutableRawPointer, _ length: UnsafeMutablePointer<Int>)
  -> UnsafePointer<UInt8>
{
  let startup = Startup.from(raw)
  startup.reads += 1
  length.pointee = startup.refusal.utf8CodeUnitCount
  return startup.refusal.utf8Start
}

func stringBytes(_ read: (UnsafeMutablePointer<Int>) -> UnsafePointer<UInt8>?) -> String {
  var count = 0
  return String(decoding: UnsafeBufferPointer(start: read(&count), count: count), as: UTF8.self)
}

@MainActor func refreshMeasuredFaces(_: SessionView) {}
