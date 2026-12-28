import AppKit
import CoreImage

@main
struct ScannerTest {
  @MainActor static func main() async throws {
    let page = CGContext(
      data: nil, width: 800, height: 500, bitsPerComponent: 8, bytesPerRow: 0,
      space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)!
    page.setFillColor(CGColor(gray: 1, alpha: 1))
    page.fill(CGRect(x: 0, y: 0, width: 800, height: 500))
    let text = "PRINTED PAGE"
    let line = CTLineCreateWithAttributedString(
      NSAttributedString(string: text, attributes: [.font: NSFont.systemFont(ofSize: 44)]))
    for y in [400, 100] {
      page.textPosition = CGPoint(x: 100, y: y)
      CTLineDraw(line, page)
    }
    let sideways = CIImage(cgImage: page.makeImage()!).oriented(.left)
    let photo = CIContext().createCGImage(sideways, from: sideways.extent)!
    let data = NSMutableData()
    let writer = CGImageDestinationCreateWithData(data, "public.jpeg" as CFString, 1, nil)!
    CGImageDestinationAddImage(
      writer, photo,
      [kCGImagePropertyOrientation: CGImagePropertyOrientation.right.rawValue] as CFDictionary)
    precondition(CGImageDestinationFinalize(writer))

    let scanner = ScannerModule(context: ExactModuleContext())
    let call = CallContext(
      sessionId: 1, generation: 1, owner: 1, requestId: 1, origin: .app,
      userActivation: false, foreground: true)
    let image = [UInt8](data as Data)
    let languages = ["ja-JP", "xx", "en-US"]
    let request = try textRequest(languages)
    precondition(request.recognitionLanguages == ["ja-JP", "en-US"])
    let short = try textRequest(["JA", "xx", "en"])
    precondition(short.recognitionLanguages == ["ja-JP", "en-US"])
    let repeated = try textRequest(["ja", "en-US", "ja-JP", "en"])
    precondition(repeated.recognitionLanguages == ["ja-JP", "en-US"])
    let automatic = try textRequest([])
    precondition(automatic.automaticallyDetectsLanguage)
    for bytes in [image, [0]] {
      do {
        _ = try await scanner.recognizeLines(
          context: call, args: .init(image: bytes, languages: ["xx"]))
        fatalError("No supported language")
      } catch ModuleCallError.invalidArgument(field: "languages", detail: _) {}
    }
    let result = try await scanner.recognizeLines(
      context: call, args: .init(image: image, languages: languages))
    let words = try await scanner.recognizeText(context: call, args: .init(image: image))
    print(result, words)
    precondition(words == [text, text] && result.lines.map(\.text) == words)
    precondition(result.width == 800 && result.height == 500)
    let ink = CTLineGetBoundsWithOptions(line, .useGlyphPathBounds)
    for (line, baseline) in zip(result.lines, [100.0, 400.0]) {
      let box = line.boundingBox
      precondition(abs(box.x - (100 + ink.minX)) < 7 && abs(box.width - ink.width) < 10)
      precondition(abs(box.y - (baseline - ink.maxY)) < 7 && abs(box.height - ink.height) < 10)
    }
  }
}
