import Foundation

/// Only an app with a `live` read links this. Apple does not document that the metrics come
/// before the completion. If they come later, the reply has no name and counts as HTTP/1.1.
extension URLCarrier {
  public func urlSession(
    _ session: URLSession, task: URLSessionTask, didFinishCollecting metrics: URLSessionTaskMetrics
  ) {
    let id = task.taskIdentifier
    responses[id] = responses[id]?.named(by: metrics)
  }
}
