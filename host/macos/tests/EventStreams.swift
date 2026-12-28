import Foundation

let origin = CommandLine.arguments[1]
let view = SessionView()
for (at, path) in ["two", "beat", "moved", "flood", "held", "late", "stalled"].enumerated() {
  let request = "\(origin)/\(path)\0X-Token\0t-\(path)\0Accept\0text/event-stream\0"
  engine.commands.append((0, UInt64(at + 1), 600, path == "late" ? 500 : 0, request))
}
engine.stalled = 7
engine.commands.append((0, 8, 600, 0, "\(CommandLine.arguments[2])\0Accept\0text/event-stream\0"))
drainEventStreams(view)
RunLoop.main.run(until: Date(timeIntervalSinceNow: 3.5))
closeEventStreams(view)
for id in engine.heard.keys.sorted() {
  print(id, engine.heard[id]!.joined(separator: ", "), engine.bodies[id, default: ""].utf8.count)
}
print("two", engine.bodies[1, default: ""].split(separator: "\n"))
print("in order", engine.bodies[4] == (0..<20_000).map { "data: \($0)\n\n" }.joined())
print("largest", engine.largest)
