import ExactModules
import ImageIO
import UIKit
import UniformTypeIdentifiers

extension ExactClipboardModule {
  func writePng(context call: CallContext, args: ExactClipboard_WritePngArgs) async throws {
    let data = try await picture(args.png)
    try Task.checkCancellation()
    guard call.foreground, UIApplication.shared.applicationState == .active else {
      throw ModuleCallError.declaredRefusal(reason: "A copy needs the app in front")
    }
    UIPasteboard.general.setData(data, forPasteboardType: UTType.png.identifier)
    discardCopy()
  }
}

// The sanitizer checks chunks and removes metadata. Check that the remaining bytes
// describe an image before replacing the previous pasteboard item.
private nonisolated func picture(_ png: [UInt8]) async throws -> Data {
  let data = try exactClipboardPNG(png)
  guard let source = CGImageSourceCreateWithData(data as CFData, nil),
    CGImageSourceCreateImageAtIndex(source, 0, nil) != nil,
    CGImageSourceGetStatusAtIndex(source, 0) == .statusComplete
  else {
    throw ModuleCallError.custom(code: "INVALID_PNG", message: "The PNG has no readable image")
  }
  return data
}
