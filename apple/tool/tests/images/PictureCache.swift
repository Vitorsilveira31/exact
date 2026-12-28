import UIKit

var release: (() -> Void)?
@discardableResult func exact_request_picture(
  _ request: UnsafeMutableRawPointer, _ context: UnsafeMutableRawPointer?,
  _ drop: @escaping (UnsafeMutableRawPointer?) -> Void
) -> Bool {
  if let context { release = { drop(context) } }
  return true
}

extension SourcePictures {
  func callbacks(_ name: String) -> Int {
    lock.withLock { stored[name]?.evictions.count ?? 0 }
  }
}

let loader = ImageLoader()
let pictures = loader.pictures
let png = UIGraphicsImageRenderer(size: CGSize(width: 24, height: 24)).pngData {
  $0.fill(CGRect(x: 0, y: 0, width: 24, height: 24))
}
let receive = pictures.receive(Unmanaged.passUnretained(loader).toOpaque())!
let record = try JSONSerialization.jsonObject(with: receive(png)!) as! [String: Any]
let name = record["src"] as! String
func load(_ side: Int, into reader: ImageLoader = loader, expecting count: Int) {
  var loaded = false
  reader.loadAsset(name, pixels: CGSize(width: side, height: side)) { result in
    guard case .success = result else { fatalError("decode failed") }
    loaded = true
  }
  let end = Date().addingTimeInterval(10)
  while !loaded && Date() < end { RunLoop.main.run(mode: .default, before: end) }
  precondition(loaded)
  let actual = pictures.callbacks(name)
  precondition(actual == count, "expected \(count) callbacks, found \(actual)")
}

loader.setDecodedLimit(1)
load(48, expecting: 0)
loader.setDecodedLimit(1024 * 1024)
for side in [48, 256, 48] {
  load(side, expecting: 1)
  loader.trimDecodedCache(to: 0)
  precondition(pictures.callbacks(name) == 0, "evicted size still registered")
}
load(48, expecting: 1)
autoreleasepool {
  let second = ImageLoader()
  second.pictures = pictures
  load(48, into: second, expecting: 2)
}
precondition(pictures.callbacks(name) == 1, "closed window still registered")
release!()
let end = Date().addingTimeInterval(10)
while loader.decodedBytes > 0 && Date() < end { RunLoop.main.run(mode: .default, before: end) }
precondition(loader.decodedBytes == 0 && pictures.expired(name))
