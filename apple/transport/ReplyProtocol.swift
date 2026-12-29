import Foundation

extension HTTPURLResponse {
  /// This response with the ALPN name of the protocol it came over as the header `:protocol`.
  /// The engine decides by it how many `live` reads the server holds (LLP 1016.004 D8).
  /// https://developer.apple.com/documentation/foundation/urlsessiontasktransactionmetrics/networkprotocolname
  func named(by metrics: URLSessionTaskMetrics) -> HTTPURLResponse {
    guard let url, var fields = allHeaderFields as? [String: String] else { return self }
    fields[":protocol"] = metrics.transactionMetrics.last?.networkProtocolName
    return HTTPURLResponse(
      url: url, statusCode: statusCode, httpVersion: nil, headerFields: fields) ?? self
  }
}
