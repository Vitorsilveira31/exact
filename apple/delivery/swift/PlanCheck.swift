func deliverySessionRefusal(_ plan: Data) -> String? {
  var message = [UInt8](repeating: 0, count: 1024)
  let count = plan.withUnsafeBytes { bytes in
    var kinds = deliveryCanvasKinds
    return kinds.withUTF8 {
      exact_apple_check_update(
        bytes.bindMemory(to: UInt8.self).baseAddress, bytes.count, $0.baseAddress, $0.count,
        &message, message.count)
    }
  }
  return count == 0 ? nil : String(decoding: message.prefix(count), as: UTF8.self)
}
