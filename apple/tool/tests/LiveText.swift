import AppKit
import CoreImage
import VisionKit

@main
struct LiveTextTest {
  @MainActor static func main() async throws {
    _ = NSApplication.shared
    precondition(LiveTextModule.views.count == 1)
    let window = NSWindow(
      contentRect: CGRect(x: 0, y: 0, width: 400, height: 400),
      styleMask: [.borderless], backing: .buffered, defer: false)
    let page = PageView(frame: window.contentView!.bounds)
    window.contentView!.addSubview(page)
    window.orderFront(nil)
    defer { window.orderOut(nil) }
    let image = NSImage(size: CGSize(width: 800, height: 400))
    image.lockFocus()
    NSColor.white.setFill()
    NSRect(origin: .zero, size: image.size).fill()
    ("Printed Page" as NSString).draw(
      at: CGPoint(x: 40, y: 160),
      withAttributes: [.font: NSFont.systemFont(ofSize: 68), .foregroundColor: NSColor.black])
    image.unlockFocus()
    let root = URL(fileURLWithPath: CommandLine.arguments[1]).appendingPathComponent(
      "Library/Application Support/test.reader/data")
    try FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)
    // Store the pixels sideways. Only the EXIF orientation makes the page landscape.
    let sideways = CIImage(data: image.tiffRepresentation!)!.oriented(.left)
    let photo = CIContext().createCGImage(sideways, from: sideways.extent)!
    let url = root.appendingPathComponent("page.jpg")
    let writer = CGImageDestinationCreateWithURL(url as CFURL, "public.jpeg" as CFString, 1, nil)!
    CGImageDestinationAddImage(
      writer, photo,
      [kCGImagePropertyOrientation: CGImagePropertyOrientation.right.rawValue] as CFDictionary)
    precondition(CGImageDestinationFinalize(writer))
    page.show("app:/data/page.jpg")
    await page.work!.value
    func check(_ frame: CGRect) {
      page.layoutSubtreeIfNeeded()
      precondition(page.picture.image != nil)
      precondition(page.picture.frame == frame)
      precondition(page.selection.frame == frame)
      if ImageAnalyzer.isSupported {
        let word = CGPoint(x: frame.minX + frame.width * 0.175, y: frame.midY)
        let blank = CGPoint(x: frame.minX + frame.width * 0.825, y: frame.midY)
        precondition(page.selection.hasText(at: page.selection.convert(word, from: page)))
        precondition(!page.selection.hasText(at: page.selection.convert(blank, from: page)))
      }
    }
    check(CGRect(x: 0, y: 100, width: 400, height: 200))
    page.frame.size = CGSize(width: 600, height: 240)
    check(CGRect(x: 60, y: 0, width: 480, height: 240))
    if ImageAnalyzer.isSupported {
      precondition(page.selection.analysis?.hasResults(for: .text) == true)
      precondition(page.selection.preferredInteractionTypes == .textSelection)
    }
    page.show("app:/data/missing")
    precondition(page.selection.analysis == nil && page.picture.image == nil)
    if ImageAnalyzer.isSupported {
      page.show("app:/data/page.jpg")
      page.beforeDelivery = { [weak page] in page?.show("app:/data/missing") }
      let pending = page.work!
      await pending.value
      precondition(pending.isCancelled)
      if page.selection.analysis != nil { exit(42) }
    }
    let missing = page.work!
    page.show("app:/data/page.jpg")
    precondition(missing.isCancelled)
    let retired = page.work!
    page.show("")
    await retired.value
    precondition(retired.isCancelled && page.selection.analysis == nil && page.picture.image == nil)
    if !ImageAnalyzer.isSupported { exit(77) }
  }
}
