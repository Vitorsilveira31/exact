import AppKit
import UniformTypeIdentifiers

private final class LinkFile: NSObject, NSFilePromiseProviderDelegate {
  let photo: LinkPhoto
  let queue: OperationQueue

  init(_ photo: LinkPhoto, queue: OperationQueue) {
    self.photo = photo
    self.queue = queue
  }

  func filePromiseProvider(_ provider: NSFilePromiseProvider, fileNameForType type: String)
    -> String
  {
    photo.name
  }

  func operationQueue(for provider: NSFilePromiseProvider) -> OperationQueue { queue }

  func filePromiseProvider(
    _ provider: NSFilePromiseProvider, writePromiseTo url: URL,
    completionHandler: @escaping (Error?) -> Void
  ) {
    do {
      try FileManager.default.copyItem(at: photo.url, to: url)
      completionHandler(nil)
    } catch {
      completionHandler(error)
    }
  }
}

@MainActor func linkFileWriters(_ photos: [LinkPhoto]) -> [NSPasteboardWriting] {
  let queue = OperationQueue()
  return photos.map { photo -> NSPasteboardWriting in
    if photo.path.hasPrefix("app:") { return photo.url as NSURL }
    let file = LinkFile(photo, queue: queue)
    let promise = NSFilePromiseProvider(fileType: photo.type.identifier, delegate: file)
    // AppKit holds its delegate weakly. Retain it for the life of the promise.
    promise.userInfo = file
    return promise
  }
}
