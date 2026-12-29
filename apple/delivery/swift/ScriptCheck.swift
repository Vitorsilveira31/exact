func deliveryScriptRefusal(_: Data, _ script: () -> Data?) -> String? {
  guard let bytes = script(), !bytes.isEmpty else { return "missing app.ibc" }
  var error = [UInt8](repeating: 0, count: 1024)
  let loads = bytes.withUnsafeBytes {
    exact_ibex_update_loads(
      $0.bindMemory(to: UInt8.self).baseAddress, $0.count, &error, error.count)
  }
  if loads { return nil }
  let detail = String(decoding: error.prefix { $0 != 0 }, as: UTF8.self)
  return "cannot load the update's app.ts: \(detail)"
}
