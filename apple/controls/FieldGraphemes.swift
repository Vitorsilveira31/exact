/// Walk whole Characters in the original insertion. A truncated string would already
/// treat the first half of a flag as a complete character.
func graphemePrefix(_ text: String, _ room: Int, _ events: UInt32) -> String? {
  guard events & 32 != 0 else { return nil }
  let cut = String.Index(utf16Offset: room, in: text)
  var end = text.startIndex
  while end < cut {
    let next = text.index(after: end)
    if next > cut { break }
    end = next
  }
  return String(text[..<end])
}
