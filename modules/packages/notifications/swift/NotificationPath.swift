import ExactModules
import Foundation

public func exactValidateReminderPath(_ raw: String) throws -> String {
  guard raw.hasPrefix("/"), !raw.hasPrefix("//"), raw.utf8.count <= 2048,
    !raw.contains("\\"),
    raw.rangeOfCharacter(from: .whitespacesAndNewlines.union(.controlCharacters)) == nil,
    let path = raw.split(maxSplits: 1, whereSeparator: { $0 == "?" || $0 == "#" }).first,
    !exactHasDotSegmentTraversal(String(path))
  else {
    throw ModuleCallError.invalidArgument(
      field: "tapUrl", detail: "Use a declared app path such as /imports/42.")
  }
  return raw
}

func exactHasDotSegmentTraversal(_ path: String) -> Bool {
  for rawSeg in path.split(separator: "/", omittingEmptySubsequences: false) {
    let seg = String(rawSeg)
    if seg == "." || seg == ".." {
      return true
    }
    guard let decoded = seg.removingPercentEncoding else {
      return true
    }
    if decoded == "." || decoded == ".." || decoded.contains("/") || decoded.contains("\\") {
      return true
    }
  }
  return false
}
