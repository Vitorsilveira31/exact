import AppKit

/// What the session and the surfaces of one check have heard, in place of the C functions.
struct Heard {
  var posts: [(String, String)] = []
  var sent: [OpaquePointer: [String]] = [:]
  var args: [OpaquePointer: String] = [:]
}
nonisolated(unsafe) var heard = Heard()
nonisolated(unsafe) private var given: [UInt8] = []

/// The arguments of a canvas are its node's number.
func exact_session_surface_args(
  _ session: OpaquePointer, _ node: UInt32, _ generation: UInt32,
  _ length: UnsafeMutablePointer<Int>, _ pans: UnsafeMutablePointer<UInt32>
) -> UnsafePointer<UInt8>? {
  given = Array("\(node)".utf8)
  length.pointee = given.count
  return given.withUnsafeBufferPointer { $0.baseAddress }
}
func exact_world_set_args(_ handle: OpaquePointer, _ args: UnsafePointer<UInt8>, _ length: Int) {
  heard.args[handle] = String(
    decoding: UnsafeBufferPointer(start: args, count: length), as: UTF8.self)
}
func exact_world_take_message(
  _ handle: OpaquePointer, _ buffer: UnsafeMutablePointer<UInt8>?, _ room: Int,
  _ length: UnsafeMutablePointer<Int>
) -> Bool {
  guard let text = heard.sent[handle]?.popLast() else { return false }
  length.pointee = text.utf8.count
  _ = UnsafeMutableBufferPointer(start: buffer, count: room).update(fromContentsOf: text.utf8)
  return true
}
struct ExactWorldRows {
  var top: Float = 0
  var height: Float = 0
  var selected = 0
  var selected_len = 0
}
/// What the views told a screen reader, in place of `NSAccessibility.post`.
nonisolated(unsafe) var noted: [NSAccessibility.Notification] = []
func note(element: Any, notification: NSAccessibility.Notification) { noted.append(notification) }
func exact_world_read(_ handle: OpaquePointer, _ active: Bool) {}
func exact_world_take_description(
  _ handle: OpaquePointer, _ buffer: UnsafeMutablePointer<UInt8>?, _ room: Int,
  _ length: UnsafeMutablePointer<Int>, _ rows: UnsafeMutablePointer<ExactWorldRows>
) -> Bool { false }

nonisolated(unsafe) private var post: ([UInt8], [UInt8]) = ([], [])
func exact_session_take_surface_message(
  _ session: OpaquePointer, _ name: UnsafeMutablePointer<UnsafePointer<UInt8>?>,
  _ nameLength: UnsafeMutablePointer<Int>, _ text: UnsafeMutablePointer<UnsafePointer<UInt8>?>,
  _ textLength: UnsafeMutablePointer<Int>
) -> Bool {
  guard let (target, said) = heard.posts.popLast() else { return false }
  post = (Array(target.utf8), Array(said.utf8))
  name.pointee = post.0.withUnsafeBufferPointer { $0.baseAddress }
  text.pointee = post.1.withUnsafeBufferPointer { $0.baseAddress }
  (nameLength.pointee, textLength.pointee) = (post.0.count, post.1.count)
  return true
}
