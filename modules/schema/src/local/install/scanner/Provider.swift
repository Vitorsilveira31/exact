import ExactAppModules
import ExactModules
import Foundation
import ImageIO
import Vision

private func textRequest(_ languages: [String]? = nil) throws -> VNRecognizeTextRequest {
  let request = VNRecognizeTextRequest()
  request.recognitionLevel = .accurate
  request.usesLanguageCorrection = false
  guard let languages else { return request }
  if languages.isEmpty {
    request.automaticallyDetectsLanguage = true
  } else {
    let supported = try request.supportedRecognitionLanguages()
    var matches: [String] = []
    for tag in languages {
      let key = tag.lowercased()
      let match =
        supported.first { $0.lowercased() == key }
        ?? supported.first { $0.lowercased().hasPrefix(key + "-") }
      if let match, !matches.contains(match) { matches.append(match) }
    }
    guard !matches.isEmpty else {
      throw ModuleCallError.invalidArgument(
        field: "languages", detail: "Use a supported language or pass [] for automatic detection.")
    }
    request.recognitionLanguages = matches
  }
  return request
}

private func upright(_ bytes: [UInt8]) throws -> CGImage {
  guard let source = CGImageSourceCreateWithData(Data(bytes) as CFData, nil),
    CGImageSourceGetStatusAtIndex(source, 0) == .statusComplete
  else { throw CocoaError(.fileReadCorruptFile) }
  // Apply EXIF orientation and bound the decoded bitmap before recognition.
  let options: [CFString: Any] = [
    kCGImageSourceCreateThumbnailFromImageAlways: true,
    kCGImageSourceCreateThumbnailWithTransform: true,
    kCGImageSourceThumbnailMaxPixelSize: 4096,
  ]
  guard let image = CGImageSourceCreateThumbnailAtIndex(source, 0, options as CFDictionary)
  else { throw CocoaError(.fileReadCorruptFile) }
  try Task.checkCancellation()
  return image
}

private func scan<Output: Sendable>(_ operation: @escaping @Sendable () throws -> Output)
  async throws
  -> Output
{
  let task = Task.detached {
    try Task.checkCancellation()
    return try operation()
  }
  return try await withTaskCancellationHandler {
    let result = try await task.value
    try Task.checkCancellation()
    return result
  } onCancel: {
    task.cancel()
  }
}

final class ScannerModule: ExactModule {
  func recognizeText(context: CallContext, args: LocalScanner_RecognizeTextArgs) async throws
    -> [String]
  {
    try await scan {
      let request = try textRequest()
      try VNImageRequestHandler(cgImage: upright(args.image)).perform([request])
      return (request.results ?? []).compactMap { $0.topCandidates(1).first?.string }
    }
  }

  func recognizeLines(context: CallContext, args: LocalScanner_RecognizeLinesArgs) async throws
    -> RecognizedPage
  {
    try await scan {
      let request = try textRequest(args.languages)
      let image = try upright(args.image)
      try VNImageRequestHandler(cgImage: image).perform([request])
      let width = Double(image.width)
      let height = Double(image.height)
      let lines = (request.results ?? []).compactMap { observation -> RecognizedLine? in
        guard let text = observation.topCandidates(1).first?.string else { return nil }
        let box = observation.boundingBox
        return RecognizedLine(
          text: text,
          boundingBox: TextBox(
            x: box.minX * width, y: (1 - box.maxY) * height,
            width: box.width * width, height: box.height * height))
      }
      return RecognizedPage(width: width, height: height, lines: lines)
    }
  }

  func readBarcodes(context: CallContext, args: LocalScanner_ReadBarcodesArgs) async throws
    -> [String]
  {
    try await scan {
      let image = try upright(args.image)
      let request = VNDetectBarcodesRequest()
      try VNImageRequestHandler(cgImage: image).perform([request])
      return (request.results ?? []).compactMap(\.payloadStringValue)
    }
  }
}
