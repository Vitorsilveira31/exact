import Foundation

final class OpenPresentation {
  enum End {
    case presented
    case refused(String)
  }
  var end: End?
}

final class Listener {
  var connection = 1
  let pipe = Pipe()
  var client: Int32 { pipe.fileHandleForReading.fileDescriptor }
  var buffer = Data()
  var automation = false
  func argument(_ key: String) -> String? { key == "--host-socket" && !automation ? nil : key }
  func act(_ bytes: Data) { answers.append(bytes == Data([42])) }
  func request(_ bytes: [UInt8]) {
    pipe.fileHandleForWriting.write(Data(bytes))
    pipe.fileHandleForWriting.closeFile()
    receive()
  }
  var host: Listener { self }
  var session = 1
  var frame: OpenPresentation?
  var answers = [Bool]()
  var pending: (() -> Void)?
  var edits = 0
  func settled(_ done: @escaping () -> Void) { pending = done }
  func exact_host_edit(_: Int, _ bytes: UnsafePointer<UInt8>?, _ length: Int) -> Bool {
    edits += 1
    return length == 1 && bytes?.pointee == 42
  }
  func takeOpening(_ attempt: OpenPresentation) { frame = attempt }
  func send(_ reply: [String: Bool]) { answers.append(reply["applied"]!) }
  func disconnect() { connection += 1 }
  // receiveEdit
  func run(_ leave: Int, _ accept: Bool) -> Bool {
    request([0, 0, 0, 1, 42])
    if leave == 1 { receive() }
    pending?()
    if leave == 1 { return edits == 0 && answers.isEmpty }
    guard answers.isEmpty, let frame else { return false }
    if leave == 2 { receive() }
    frame.end = accept ? .presented : .refused("frame refused")
    pending?()
    return answers == (leave == 2 ? [] : [accept]) && connection == 2
  }
}

for leave in 0...2 {
  for accept in [false, true] {
    precondition(Listener().run(leave, accept))
  }
}

let short = Listener()
short.request([0, 0, 0, 2, 42])
short.receive()
precondition(short.connection == 2 && short.pending == nil)

let both = Listener()
both.automation = true
both.request([42, 10])
both.pending?()
precondition(both.answers == [true])
