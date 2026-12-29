import ExactAppModules
import Foundation
import SQLite3

import struct ExactModules.CallContext

private final class WordStore {
  private var db: OpaquePointer?

  init(_ account: String) {
    precondition(sqlite3_open(":memory:", &db) == SQLITE_OK)
    let seed =
      account == "A" ? "INSERT INTO words VALUES(7,'A')" : "INSERT INTO words VALUES(7,'B')"
    let sql = "CREATE TABLE words(id INTEGER PRIMARY KEY, word TEXT); " + seed
    precondition(sqlite3_exec(db, sql, nil, nil, nil) == SQLITE_OK)
  }

  deinit { sqlite3_close(db) }

  func read() -> String {
    var query: OpaquePointer?
    let sql = "SELECT word FROM words WHERE id=7"
    precondition(sqlite3_prepare_v2(db, sql, -1, &query, nil) == SQLITE_OK)
    defer { sqlite3_finalize(query) }
    precondition(sqlite3_step(query) == SQLITE_ROW)
    return String(cString: sqlite3_column_text(query, 0))
  }
}

final class WordsModule: ExactModule {
  private var store: WordStore!
  private var output: AsyncStream<String>.Continuation?
  private var pending: [CheckedContinuation<Void, Never>] = []
  private var listener: NSObjectProtocol?
  private var retired = false
  private var waiting: CheckedContinuation<Void, Never>?
  private var finished = 0
  private weak var next: WordsModule?

  func words(context: CallContext, args: LocalWords_WordsStreamInput) -> AsyncStream<String> {
    precondition(output == nil)
    store = WordStore(args.account)
    return AsyncStream { continuation in
      output = continuation
      continuation.yield("Row 7: " + store.read())
    }
  }

  private func hold() async {
    await withCheckedContinuation { continuation in
      pending.append(continuation)
      if pending.count == 2 {
        listener = NotificationCenter.default.addObserver(
          forName: Notification.Name("ReleaseWords"), object: nil, queue: nil
        ) { [self] notice in
          let receiver = notice.object as! WordsModule
          MainActor.assumeIsolated {
            precondition(self.retired)
            self.next = receiver
            NotificationCenter.default.removeObserver(self.listener!)
            for work in self.pending { work.resume() }
            self.pending.removeAll()
          }
        }
        output?.yield("Holding two calls")
      }
    }
  }

  private func finishedCall() {
    finished += 1
    if finished == 2 { next?.waiting?.resume() }
  }

  func readWord(context: CallContext, args: LocalWords_ReadWordArgs) async throws -> String {
    await hold()
    defer { finishedCall() }
    return store.read()
  }

  func editWord(context: CallContext, args: LocalWords_EditWordArgs) async throws {
    await hold()
    defer { finishedCall() }
    try Task.checkCancellation()
    preconditionFailure("A retired edit started")
  }

  func releaseWork(context: CallContext, args: LocalWords_ReleaseWorkArgs) async throws {
    await withCheckedContinuation { continuation in
      waiting = continuation
      NotificationCenter.default.post(name: Notification.Name("ReleaseWords"), object: self)
    }
    waiting = nil
    output?.yield("Released: " + store.read())
  }

  override func destroy() {
    retired = true
    output?.finish()
  }
}
