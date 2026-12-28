import ExactBackgroundAdapter
import Foundation

private let presses = DispatchQueue(label: "exact.activity.press", qos: .userInitiated)

/// Run the app source of `kind` for one press, after those before it (LLP 1126.001 WP13).
func pressActivity(_ kind: String, _ arguments: [String]) async {
  guard let source = exactActivityPresses[kind] else {
    NSLog("Exact: app.json names no `press` for the activity %@.", kind)
    return
  }
  let done = await exactRunWake("press \(kind)", on: presses) {
    exactRunActivityPress(source, $0, exactStringArguments(arguments))
  }
  if !done { NSLog("Exact: %@ did not finish the press of the activity %@.", source, kind) }
}

/// The arguments of an app source as the canonical `exact_plan::Value` list.
func exactStringArguments(_ texts: [String]) -> Data {
  let count = { (n: Int) in withUnsafeBytes(of: UInt32(n).littleEndian) { Data($0) } }
  return texts.reduce(Data([6]) + count(texts.count)) { bytes, text in
    bytes + [2] + count(text.utf8.count) + Data(text.utf8)
  }
}
