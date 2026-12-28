/// What a spinner in a native button says it waits for: the words after the name that stands for
/// it, `BUTTON_SPINNER` in the kernel schema. Nil for a symbol.
func spinnerWords(_ source: String) -> String? {
  let name = "-exact-progress"
  guard source.hasPrefix(name) else { return nil }
  return String(source.dropFirst(name.count + 1))
}
