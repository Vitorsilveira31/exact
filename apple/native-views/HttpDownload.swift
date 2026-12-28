import Foundation

// An `exact:http` hop whose reply goes to an app file (LLP 1185.002 D4). The worker writes the
// file as the bytes arrive. The app's `fs.write` grant selects this source; without one,
// Links.swift has an empty installer.
func installIbexDownload(_ worker: UnsafeMutableRawPointer) {
  guard let data = requestFiles().root("data") else { return }
  let folder = Data((data.base + data.under).utf8)
  folder.withUnsafeBytes { bytes in
    exact_http_download_install(
      worker, bytes.bindMemory(to: UInt8.self).baseAddress, bytes.count,
      { head, headLen, body, bodyLen, out, event in
        let text = String(
          decoding: UnsafeBufferPointer(start: head, count: headLen), as: UTF8.self)
        let data = Data(UnsafeBufferPointer(start: body, count: bodyLen))
        let config = URLSessionConfiguration.ephemeral
        // This starts again whenever bytes move. The system ends a transfer after seven days.
        config.timeoutIntervalForRequest = 60
        let hop = HttpHop(out: out, event: event!)
        let task = hop.start(head: text.components(separatedBy: "\n"), body: data, config)
        return task.map { Unmanaged.passRetained($0).toOpaque() }
      })
  }
}
