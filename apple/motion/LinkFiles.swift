import UIKit
import UniformTypeIdentifiers

@MainActor func linkFileItems(_ photos: [LinkPhoto]) -> [UIDragItem] {
  return photos.map { photo in
    let provider = NSItemProvider()
    provider.suggestedName = photo.name
    provider.preferredPresentationStyle = .attachment
    provider.registerFileRepresentation(
      forTypeIdentifier: photo.type.identifier, fileOptions: [], visibility: .all
    ) { done in
      // The system copies the immutable resource for the receiver.
      done(photo.url, false, nil)
      return nil
    }
    return UIDragItem(itemProvider: provider)
  }
}
