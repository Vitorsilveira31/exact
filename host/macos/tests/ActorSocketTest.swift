import Foundation

typealias Event =
  @convention(c) (
    UnsafeRawPointer?, UInt8, UInt16, UnsafePointer<UInt8>?, Int
  ) -> Void

// Play the worker at the same boundary that the app installs.
// swift-format-ignore: AlwaysUseLowerCamelCase
func exact_actor_socket_install(
  _ worker: UnsafeMutableRawPointer,
  _ open: (UnsafePointer<UInt8>?, Int, UnsafeRawPointer?, Event?) -> UnsafeMutableRawPointer?,
  _ control: (UnsafeMutableRawPointer?, UInt8, UInt16, UnsafePointer<UInt8>?, Int) -> Void
) {
  let signal = Unmanaged<DispatchSemaphore>.fromOpaque(worker).takeUnretainedValue()
  func wait() {
    if signal.wait(timeout: .now() + 15) != .success { exit(2) }
  }
  let url = CommandLine.arguments[1]
  let head = Array((url + "\nv1\nv2").utf8)
  let socket = open(head, head.count, worker) { out, kind, code, bytes, count in
    let signal = Unmanaged<DispatchSemaphore>.fromOpaque(out!).takeUnretainedValue()
    let text = { String(decoding: UnsafeBufferPointer(start: bytes, count: count), as: UTF8.self) }
    switch kind {
    case 0: print("open", text())
    case 1, 2: print("message", kind, count, bytes!.pointee)
    case 4: print("close", code, text())
    case 5: print("failed")
    case 6: print("released")
    default: return
    }
    signal.signal()
  }
  wait()
  if url.hasSuffix("/reply") {
    wait()
    wait()
    control(socket, 3, 3001, Array("bye".utf8), 3)
  } else if url.hasSuffix("/reset") {
    for _ in 0..<8 { wait() }
    control(socket, 3, 1000, nil, 0)
  } else if url.hasSuffix("/drop") {
    control(socket, 3, 1000, nil, 0)
  }
  if !url.hasSuffix("/reset") { wait() }
  control(socket, 4, 0, nil, 0)
  if url.hasSuffix("/reset") { wait() }
  wait()
}

@main
struct Client {
  static func main() {
    let signal = DispatchSemaphore(value: 0)
    withExtendedLifetime(signal) {
      installIbexSockets(Unmanaged.passUnretained(signal).toOpaque())
    }
  }
}
