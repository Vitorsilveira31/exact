/// The app reads no HTML from a paste.
struct PasteHTML: Sendable {
  @MainActor @inline(__always) static func read<T>(
    _: PasteBoard, plain _: Bool, _ contents: () -> T
  ) -> (T, Self) {
    (contents(), Self())
  }
  @inline(__always) var request: UInt64 { 0 }
  @inline(__always) func payload(_ text: String) -> String { text }
}
