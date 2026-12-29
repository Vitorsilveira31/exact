import Foundation

/// `CarrierProtocol.swift` for an app that signs in.
extension AccountOriginTasks {
  func urlSession(
    _ session: URLSession, task: URLSessionTask, didFinishCollecting metrics: URLSessionTaskMetrics
  ) {
    let id = task.taskIdentifier
    flight.withLock {
      let named = $0.pending[id]?.response?.named(by: metrics)
      $0.pending[id]?.response = named
    }
  }
}
