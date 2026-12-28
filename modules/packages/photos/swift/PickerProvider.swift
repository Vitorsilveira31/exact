@_spi(Picker) import ExactAppModules
import ExactModules
import Foundation
import PhotosUI

#if os(macOS)
  import AppKit
#endif

extension ExactPhotosModule {
  func pickMedia(context call: CallContext, args: ExactPhotos_PickMediaArgs) async throws
    -> [PhotoAsset]
  {
    let batch = directory.appendingPathComponent(UUID().uuidString)
    let session = ExactPhotosSession(
      sessionId: call.sessionId, generation: call.generation, tempBaseDir: batch)
    let root = "app:/tmp/picked/\(batch.lastPathComponent)"
    do {
      let assets: [PhotoAsset] = try await context.present(call) { presenter, reply in
        let picker = try session.makePickerViewController(context: call) { result in
          Task { @MainActor in
            switch result {
            case .success(let items):
              reply.send(
                items.map { item in
                  let file = item.stagedFileUrl
                  let folder = file.deletingLastPathComponent().lastPathComponent
                  let path = "\(root)/\(folder)/\(file.lastPathComponent)"
                  return PhotoAsset(
                    id: path, kind: item.kind == "video" ? .video : .image, path: path)
                })
            case .failure(let error):
              reply.fail(error)
            }
          }
        }
        #if os(macOS)
          let sheet = NSPanel(contentViewController: picker)
          sheet.styleMask = [.titled]
          presenter.beginSheet(sheet)
          return {
            if sheet.sheetParent === presenter { presenter.endSheet(sheet) }
            session.cancelPendingPick(requestId: call.requestId)
          }
        #else
          var ended = false
          presenter.present(picker, animated: true) { [weak picker] in
            if ended { picker?.dismiss(animated: false) }
          }
          return {
            ended = true
            session.cancelPendingPick(requestId: call.requestId)
          }
        #endif
      }
      let paths = assets.map { ($0.id, ($0.id as NSString).pathExtension) }
      try context.registerPickedFiles(batch, paths: paths, for: call)
      return assets
    } catch {
      session.destroy()
      try? FileManager.default.removeItem(at: batch)
      throw error
    }
  }
}
