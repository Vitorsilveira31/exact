let macosIsUniform = false
@MainActor func giveMacUniform(_ host: SessionView, _ source: String, _ image: CGImage) {}
func macTemplateIcon(_ name: String, _ points: CGFloat, tint: NSColor? = nil) -> NSImage? { nil }

extension MacImageLoader {
  @MainActor static func checkAppFiles() throws {
    let manager = FileManager.default
    let directory = ProcessInfo.processInfo.environment["EXACT_IMAGE_TEST_DIR"]
    let parent = directory.map { URL(fileURLWithPath: $0) } ?? manager.temporaryDirectory
    let base = parent.appendingPathComponent(UUID().uuidString)
    defer { try? manager.removeItem(at: base) }
    let loader = MacImageLoader()
    let id = "org.example.app"
    let support = base.appendingPathComponent("Library/Application Support/\(id)/data/d")
    let cache = base.appendingPathComponent("Library/Caches/\(id)/cache/d")
    let tmp = base.appendingPathComponent("tmp/\(id)/d")
    let outside = base.appendingPathComponent("outside")
    let png = try Data(contentsOf: URL(fileURLWithPath: "tests/mail/assets/sender.png"))
    for url in [support, cache, tmp, outside] {
      try manager.createDirectory(at: url, withIntermediateDirectories: true)
      try png.write(to: url.appendingPathComponent("a b.png"))
    }
    // Exercise a system alias even when the test directory has a canonical path.
    let alias = base.appendingPathComponent("alias")
    try manager.createSymbolicLink(
      at: alias, withDestinationURL: base.appendingPathComponent("tmp"))
    loader.appFiles = ExactAppFiles(home: base.path, mac: (id, alias.path))
    let pixels = CGSize(width: 10, height: 10)
    func load(_ name: String) -> Result<MacLoadedImage, Error> {
      var result: Result<MacLoadedImage, Error>?
      loader.loadBundledAsset(name, pixels: pixels, fit: 2) {
        result = $0
      }
      precondition(result != nil || loader.hasPendingLoads, "an app file read is not pending")
      let deadline = Date().addingTimeInterval(10)
      while result == nil && Date() < deadline {
        _ = RunLoop.main.run(mode: .default, before: deadline)
      }
      return result!
    }
    /// The picture that a new view shows in its first frame.
    func held(_ name: String) -> MacLoadedImage? {
      var image: MacLoadedImage?
      loader.loadBundledAsset(name, pixels: pixels, fit: 2) { image = try? $0.get() }
      return image
    }
    func refused(_ name: String, _ domain: String, _ code: Int) {
      guard case .failure(let error as NSError) = load(name), error.domain == domain,
        error.code == code
      else { preconditionFailure("\(name) was not refused with \(domain) \(code)") }
    }
    for invalid in ["", ".", "..", "a/b"] {
      let files = ExactAppFiles(home: base.path, mac: (invalid, alias.path))
      precondition(files.root("tmp") == nil, "invalid bundle identifier")
    }
    for root in ["data", "cache", "tmp"] {
      let name = "app:/\(root)/d/a b.png"
      guard case .success(let image) = load(name) else {
        preconditionFailure("could not load \(name)")
      }
      precondition(image.natural == CGSize(width: 40, height: 20) && !image.decodedOnMain)
      precondition(loader.appFiles.url(name)?.lastPathComponent == "a b.png")
      precondition(image.cgImage.width == 10 && image.cgImage.height == 5)
      precondition(held(name) === image, "an unchanged file was read again")
    }
    precondition(!loader.hasPendingLoads && loader.decoded.count == 3 && loader.session == nil)

    let name = "app:/data/d/a b.png"
    let path = support.appendingPathComponent("a b.png")
    try manager.createSymbolicLink(
      at: support.appendingPathComponent("inside.png"), withDestinationURL: path)
    refused("app:/data/d/inside.png", NSPOSIXErrorDomain, Int(ELOOP))
    refused("app:/data/d", NSCocoaErrorDomain, CocoaError.fileReadCorruptFile.rawValue)
    var shown: [CGSize?] = []
    let view = SceneImageView(nodeId: 4, frame: NSMakeRect(0, 0, 40, 20))
    view.configure(
      source: name, kind: 1, fit: 0, tint: nil, label: "", scale: 1, loader: loader
    ) { shown.append($0) }
    let exported: any ExactImageSource = view
    precondition(exported.originalImageData() == nil, "an image still loading has no bytes")
    let deadline = Date().addingTimeInterval(10)
    while shown.isEmpty && Date() < deadline {
      _ = RunLoop.main.run(mode: .default, before: deadline)
    }
    precondition(shown == [CGSize(width: 40, height: 20)] && view.currentImage != nil)
    precondition(exported.originalImageData() == png)
    func recycle(_ id: UInt32) {
      view.resetForRecycle(newId: id, bundledSource: name)
      precondition(view.currentImage == nil, "a recycled row kept a file the app can replace")
      view.configure(
        source: name, kind: 1, fit: 0, tint: nil, label: "", scale: 1, loader: loader,
        onNatural: nil)
    }
    recycle(8)
    precondition(view.currentImage != nil, "a recycled row was blank until its file was read")
    precondition(exported.originalImageData() == png)
    try png.write(to: path, options: .atomic)
    precondition(exported.originalImageData() == nil, "export read a replacement file")
    recycle(5)
    precondition(view.currentImage == nil, "a recycled row showed the file before this one")
    precondition(exported.originalImageData() == nil)
    // Export the original JPEG even when the view holds only a thumbnail.
    let photo = NSBitmapImageRep(
      bitmapDataPlanes: nil, pixelsWide: 256, pixelsHigh: 128, bitsPerSample: 8,
      samplesPerPixel: 3, hasAlpha: false, isPlanar: false, colorSpaceName: .deviceRGB,
      bytesPerRow: 0, bitsPerPixel: 0)!
    memset(photo.bitmapData!, 128, photo.bytesPerRow * photo.pixelsHigh)
    let jpeg = photo.representation(using: .jpeg, properties: [:])!
    let jpg = support.appendingPathComponent("full.jpg")
    try jpeg.write(to: jpg)
    func show() {
      view.configure(
        source: "app:/data/d/full.jpg", kind: 1, fit: 2, tint: nil, label: "", scale: 1,
        loader: loader, onNatural: nil)
      let finish = Date().addingTimeInterval(10)
      while view.currentImage == nil && Date() < finish {
        _ = RunLoop.main.run(mode: .default, before: finish)
      }
      precondition(view.currentImage?.width == 64 && exported.originalImageData() == jpeg)
    }
    show()
    // Keep changing a file until one read notices. Only the check after the read can.
    let busy = support.appendingPathComponent("busy.png")
    try Data(count: 8 << 20).write(to: busy)
    let writer = Thread {
      while !Thread.current.isCancelled {
        for mode in [0o600, 0o644] { chmod(busy.path, mode_t(mode)) }
      }
    }
    writer.start()
    let noticed = Date().addingTimeInterval(10)
    while try loader.appFiles.imageBytes("app:/data/d/busy.png", limit: ImagePixels.encodedLimit)
      .file != nil
    {
      precondition(Date() < noticed, "a file can change while it is read")
    }
    writer.cancel()
    view.configure(
      source: name, kind: 1, fit: 2, tint: nil, label: "", scale: 1, loader: loader, onNatural: nil)
    precondition(exported.originalImageData() == nil, "export read the picture before this one")
    show()
    view.configure(
      source: "sf/star", kind: 2, fit: 2, tint: nil, label: "", scale: 1, loader: loader,
      onNatural: nil)
    precondition(view.currentImage != nil)
    precondition(exported.originalImageData() == nil, "a symbol exported the last file")
    let aside = support.appendingPathComponent("aside.jpg")
    show()
    try manager.moveItem(at: jpg, to: aside)
    precondition(exported.originalImageData() == nil, "export read a moved file")
    try manager.createSymbolicLink(at: jpg, withDestinationURL: aside)
    precondition(exported.originalImageData() == nil, "export read through a link")
    try manager.removeItem(at: jpg)
    try manager.moveItem(at: aside, to: jpg)
    view.resetForRecycle(newId: 6, bundledSource: name)
    show()
    let edit = try FileHandle(forWritingTo: jpg)
    try edit.write(contentsOf: Data([0]))
    try edit.close()
    precondition(exported.originalImageData() == nil, "export read an in-place edit")

    let wide = CGContext(
      data: nil, width: 30, height: 10, bitsPerComponent: 8, bytesPerRow: 0,
      space: CGColorSpaceCreateDeviceRGB(),
      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!.makeImage()!
    let replacement = NSMutableData()
    let destination = CGImageDestinationCreateWithData(
      replacement, "public.png" as CFString, 1, nil)!
    CGImageDestinationAddImage(destination, wide, nil)
    precondition(CGImageDestinationFinalize(destination))
    // Write another picture of the same size into the same file, within the same second.
    let pair = [png, replacement as Data].map { $0 + Data(count: 4096 - $0.count) }
    let even = support.appendingPathComponent("even.png")
    var info = [stat(), stat()]
    repeat {
      try pair[0].write(to: even)
      stat(even.path, &info[0])
      let before = try load("app:/data/d/even.png").get()
      let edit = try FileHandle(forWritingTo: even)
      try edit.write(contentsOf: pair[1])
      try edit.close()
      stat(even.path, &info[1])
      precondition(held("app:/data/d/even.png") == nil, "a rewritten file stayed held")
      let after = try load("app:/data/d/even.png").get()
      precondition(before.natural.width == 40 && after.natural.width == 30)
    } while info[0].st_mtimespec.tv_sec != info[1].st_mtimespec.tv_sec
    precondition(info[0].st_ino == info[1].st_ino && info[0].st_size == info[1].st_size)

    // Reach the very file that is held through a link.
    let folder = support.appendingPathComponent("folder")
    try manager.createDirectory(at: folder, withIntermediateDirectories: true)
    try png.write(to: folder.appendingPathComponent("a.png"))
    let linked = "app:/data/d/folder/a.png"
    let direct = try load(linked).get()
    precondition(held(linked) === direct)
    let elsewhere = support.appendingPathComponent("elsewhere")
    try manager.moveItem(at: folder, to: elsewhere)
    try manager.createSymbolicLink(at: folder, withDestinationURL: elsewhere)
    precondition(held(linked) == nil, "held pixels were reached through a link")
    refused(linked, NSPOSIXErrorDomain, Int(ELOOP))

    // Finish the first read but keep its delivery queued until after the second request.
    var first: CGSize?
    loader.loadBundledAsset(name, pixels: pixels, fit: 2) { first = try! $0.get().natural }
    loader.diskQueue.sync {}
    try (replacement as Data).write(to: path, options: .atomic)
    let replaced = try load(name).get()
    precondition(first == CGSize(width: 40, height: 20))
    precondition(replaced.natural == CGSize(width: 30, height: 10), "a replaced file stayed cached")
    let large = try FileHandle(forWritingTo: path)
    try large.truncate(atOffset: 16 * 1024 * 1024 + 1)
    try large.close()
    refused(name, NSCocoaErrorDomain, CocoaError.fileReadCorruptFile.rawValue)
    precondition(loader.appFiles.url(name) != nil, "a player has the size limit of an image")
    try Data().write(to: path)
    refused(name, NSCocoaErrorDomain, CocoaError.fileReadCorruptFile.rawValue)
    try Data("invalid".utf8).write(to: path)
    refused(name, "image header cannot be decoded", 1)
    try manager.removeItem(at: path)
    refused(name, NSPOSIXErrorDomain, Int(ENOENT))

    let dir = "app:/data/d"
    for invalid in [
      "app:/", "app:/data", "app:/data/", "app://data/a", "app:/unknown/a", "app:/../outside/a",
      "app:/data/../../outside/a b.png", "app:/data/%2e%2e/a", "app:/data/d/..", "\(dir)/./a",
      "\(dir)//a", "\(dir)/a\\b", "\(dir)/a\0b", "\(dir)/%252e%252e%2fa", "\(dir)/%5ca",
    ] {
      refused(invalid, NSCocoaErrorDomain, CocoaError.fileReadInvalidFileName.rawValue)
      precondition(loader.appFiles.url(invalid) == nil, "a player can open \(invalid)")
    }
    try manager.createSymbolicLink(
      at: path, withDestinationURL: outside.appendingPathComponent("a b.png"))
    try manager.createSymbolicLink(
      at: support.appendingPathComponent("link"), withDestinationURL: outside)
    for escaped in [name, "\(dir)/link/a b.png"] {
      refused(escaped, NSCocoaErrorDomain, CocoaError.fileReadNoPermission.rawValue)
      precondition(loader.appFiles.url(escaped) == nil, "a player can open \(escaped)")
    }

    try checkShareCopies(loader.appFiles, support, base)

    let container = ExactAppFiles(home: base.path, mac: nil)
    for (root, path) in [
      ("data", "/Library/Application Support/data/"), ("cache", "/Library/Caches/cache/"),
      ("tmp", "/tmp/"),
    ] {
      precondition(container.root(root)! == (base.path, path))
    }
  }
}

private func checkShareCopies(_ files: ExactAppFiles, _ source: URL, _ temporary: URL) throws {
  let manager = FileManager.default
  let name = "app:/data/d/words.csv"
  let original = Data("word,count\r\ncafé,3\r\n海,1\r\n".utf8)
  let path = source.appendingPathComponent("words.csv")
  try original.write(to: path)
  let table = temporary.appendingPathComponent("ExactShareReads.json")
  let prefixes = ["app:/data/d"]
  try JSONEncoder().encode(prefixes).write(to: table)
  let copies = try ShareCopies(files, resources: temporary)
  let sent = try copies.capture(name)
  let next = try copies.capture(name)
  let folder = next.deletingLastPathComponent().deletingLastPathComponent()
  let attrs = try manager.attributesOfItem(atPath: folder.path)
  precondition((attrs[.posixPermissions] as? NSNumber)?.intValue == 0o700)
  precondition(sent != path && sent != next && sent.lastPathComponent == "words.csv")
  try Data("new".utf8).write(to: path)
  try Data("replacement".utf8).write(to: path, options: .atomic)
  let bytes = try Data(contentsOf: sent)
  precondition(bytes == original, "the sheet followed a later edit")
  let sibling = source.deletingLastPathComponent().appendingPathComponent("drafts")
  try manager.createDirectory(at: sibling, withIntermediateDirectories: false)
  try original.write(to: sibling.appendingPathComponent("words.csv"))
  try manager.createSymbolicLink(
    at: source.appendingPathComponent("sibling"), withDestinationURL: sibling)
  try manager.linkItem(at: path, to: source.appendingPathComponent("hard"))
  for bad in [
    "drafts/words.csv", "d/../drafts/words.csv", "d/sibling/words.csv", "d/hard", "d", "d/",
  ] {
    precondition((try? copies.capture("app:/data/" + bad)) == nil, "shared " + bad)
  }
  try manager.removeItem(at: source.appendingPathComponent("hard"))
  let handle = try FileHandle(forWritingTo: path)
  try handle.truncate(atOffset: 16 << 20)
  precondition((try? copies.capture(name)) == nil, "the request exceeded its byte limit")
  try handle.truncate(atOffset: (16 << 20) + 1)
  try handle.close()
  precondition((try? copies.capture(name)) == nil, "shared an oversized file")
  try original.write(to: source.appendingPathComponent("short.csv"))
  precondition((try? copies.capture("app:/data/d/short.csv")) == nil, "shared a short copy")
  try original.write(to: source.appendingPathComponent("next.csv"))
  let after = try? copies.capture("app:/data/d/next.csv")
  precondition(after?.lastPathComponent == "next.csv", "a failed copy blocked the next file")
  let kept = try manager.contentsOfDirectory(atPath: folder.path)
  precondition(kept.count == 3, "a failed copy stayed in the request")
  let mode = try manager.attributesOfItem(atPath: sent.path)[.posixPermissions] as? NSNumber
  precondition(mode?.intValue == 0o400)
  copies.retire()
  precondition(!manager.fileExists(atPath: folder.path))
  let full = try ShareCopies(files, resources: temporary)
  for _ in 0..<20 { _ = try full.capture("app:/data/d/next.csv") }
  precondition((try? full.capture("app:/data/d/next.csv")) == nil, "shared a twenty-first file")
  try manager.removeItem(at: table)
  precondition((try? ShareCopies(files, resources: temporary)) == nil)
}

// Report success with fewer bytes so only the destination check can catch the short copy.
func fclonefileat(_ file: Int32, _ dir: Int32, _ path: String, _ flags: UInt32) -> Int32 {
  let result = Darwin.fclonefileat(file, dir, path, flags)
  if result == 0 && path.hasSuffix("/short.csv") {
    precondition(truncate(path, 1) == 0)
  }
  return result
}
