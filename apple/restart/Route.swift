import Foundation

// The engine returns the restart alone, with one word per Unicode scalar.
func restartRoute(_ commands: ArraySlice<(UInt32, UInt32)>) -> String? {
  guard let (kind, length) = commands.first, kind == 114, commands.count - 1 == length else {
    return nil
  }
  var path = ""
  for (tag, value) in commands.dropFirst() {
    guard tag == 115, let scalar = Unicode.Scalar(value) else { return nil }
    path.unicodeScalars.append(scalar)
  }
  return path
}

// Queue deletion behind the last write from the retiring session.
@MainActor func afterClearingAnswers(
  _ cache: (DispatchQueue, URL)?, _ finish: @escaping @MainActor (Bool) -> Void
) {
  guard let (queue, url) = cache else { return finish(true) }
  queue.async {
    do {
      try FileManager.default.removeItem(at: url)
    } catch CocoaError.fileNoSuchFile {
    } catch {
      DispatchQueue.main.async { finish(false) }
      return
    }
    DispatchQueue.main.async { finish(true) }
  }
}
