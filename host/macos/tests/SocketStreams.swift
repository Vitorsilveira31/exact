import Foundation

let origin = CommandLine.arguments[1]
let view = SessionView()
let paths = CommandLine.arguments[2].split(separator: ",").map(String.init)
for (at, path) in paths.enumerated() {
  let id = UInt64(at + 1)
  var request = "\(origin)/\(path)\0Authorization\0Bearer t\0"
  if path.hasSuffix("protocol") { request += "Sec-WebSocket-Protocol\0prices\0" }
  if path == "retired" { engine.retired = id }
  if path.hasPrefix("slow") { engine.slow = id }
  if path == "stalled" { engine.stalled = id }
  engine.commands.append((0, id, 600, 0, request))
}
engine.opened = { id in
  if paths[Int(id) - 1] == "feed" { engine.commands.append((3, id, 0, 0, "subscribe")) }
}
drainEventStreams(view)
RunLoop.main.run(until: Date(timeIntervalSinceNow: 2.4))
for (at, path) in paths.enumerated() {
  print(path + ":", engine.heard[UInt64(at + 1), default: []].joined(separator: ", "))
}
closeEventStreams(view)
RunLoop.main.run(until: Date(timeIntervalSinceNow: 1))
