import UIKit

/// One generation includes the reader's face and each smaller size the product can request.
/// The worker only selects among immutable snapshots captured on the main actor.
final class ButtonTextSizes {
  private let reader: ButtonSnapshot
  private let limited: [UInt32: ButtonSnapshot]

  @MainActor
  init?(faces: [ButtonFace: [String]], traits: UITraitCollection, symbols: [String: UIImage]) {
    let traits = textSizeTraits(traits)
    guard let reader = ButtonSnapshot(faces: faces, traits: traits, symbols: symbols) else {
      return nil
    }
    var limited: [UInt32: ButtonSnapshot] = [:]
    for index in admittedButtonLimits {
      guard let category = textSizeCategory(index) else { return nil }
      let local = textSizeTraits(traits, upTo: category)
      if local === traits {
        limited[index] = reader
      } else {
        guard let snapshot = ButtonSnapshot(faces: faces, traits: local, symbols: symbols) else {
          return nil
        }
        limited[index] = snapshot
      }
    }
    self.reader = reader
    self.limited = limited
  }

  func symbolSize(_ role: UnsafeBufferPointer<UInt8>) -> CGSize? {
    // The source dimensions identify the image. UIKit fits it at each snapshot's category.
    reader.symbolSize(role)
  }

  func measure(
    _ face: ButtonFace, titleBytes: UnsafeBufferPointer<UInt8>, symbol: CGSize, width: Int32
  ) -> (size: CGSize, baseline: CGFloat)? {
    let index = face.size >> 8
    let snapshot = index == 0 ? reader : limited[index]
    let control = ButtonFace(style: face.style, size: face.size & 255)
    return snapshot?.measure(control, titleBytes: titleBytes, symbol: symbol, width: width)
  }
}
