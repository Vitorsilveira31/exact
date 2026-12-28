import Foundation

// The HTTP-only build has no WebSocket reader.
func webSocket(_: EventStreams, _: UInt64, _: Duration) -> StreamConnection? { nil }

var attempts: [UInt64: Int] = [:]
var reentered = false
var stop: [() -> Void] = []
let address = "ws://127.0.0.1/feed"
let http = "http://127.0.0.1/feed"
let started = ContinuousClock.now

// swift-format-ignore: AlwaysUseLowerCamelCase
func exact_account_view_connect(
  _: UnsafeMutableRawPointer, _ id: UInt64, _ raw: UnsafeMutableRawPointer,
  _ callback: @escaping (UnsafeMutableRawPointer?, UnsafePointer<UInt8>?, Int) -> Void
) -> UInt32 {
  attempts[id, default: 0] += 1
  if id == 3 { return 2 }
  if id == 4 {
    precondition(.now - started >= .milliseconds(50))
    if attempts[id] == 1 { return 1 }
  }
  // For the second request, seed a bad address in the door's answer.
  let url = id == 4 ? CommandLine.arguments[1] : address
  let fields = Array("\(url)\0X-Token\0t-account\0Accept\0text/event-stream\0".utf8)
  callback(raw, fields, fields.count)
  if engine.heard[id] != nil { reentered = true }
  stop.append { callback(raw, nil, 0) }
  return 0
}

let view = SessionView()
engine.commands = [
  (0, 1, 5000, 0, address + "\0"), (0, 2, 5000, 0, http + "\0"),
  (0, 3, 5000, 0, http + "\0"),
]
let loopback = CommandLine.arguments.count > 1
if loopback { engine.commands.append((0, 4, 5000, 50, CommandLine.arguments[1] + "\0")) }
drainEventStreams(view)
let deadline = Date(timeIntervalSinceNow: 10)
while Date() < deadline {
  if (1...3).allSatisfy({ engine.heard[UInt64($0)] != nil }),
    !loopback || engine.bodies[4] == "data: 1\n\ndata: 2\n\n"
  {
    break
  }
  RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.01))
}
for cancel in stop { cancel() }
closeEventStreams(view)
print("unsupported", attempts[1, default: 0], "reentered", reentered)
for id in 1...3 { print(engine.heard[UInt64(id)]?.map { $0.prefix(6) } ?? []) }
if loopback { print("retry", attempts[4, default: 0], engine.bodies[4]?.utf8.count ?? 0) }
