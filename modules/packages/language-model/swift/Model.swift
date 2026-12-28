import ExactAppModules

final class ExactLanguageModelModule: ExactModule {
  var requests: [UInt64: Task<Void, Never>] = [:]

  override func destroy() {
    for task in requests.values { task.cancel() }
    requests.removeAll()
  }
}
