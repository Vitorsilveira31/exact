import ExactAppModules
import PhotosUI
import UniformTypeIdentifiers

import struct ExactModules.CallContext

@MainActor
private final class Picker: NSObject, PHPickerViewControllerDelegate,
  UIAdaptivePresentationControllerDelegate
{
  let reply: ExactSDKReply<Data?>

  init(_ reply: ExactSDKReply<Data?>) { self.reply = reply }

  func presentationControllerDidDismiss(_ controller: UIPresentationController) { reply.send(nil) }

  func picker(_ picker: PHPickerViewController, didFinishPicking results: [PHPickerResult]) {
    picker.dismiss(animated: true) { [reply] in
      guard let item = results.first?.itemProvider else {
        reply.send(nil)
        return
      }
      item.loadFileRepresentation(forTypeIdentifier: UTType.image.identifier) { url, error in
        let result = Result {
          guard let url else { throw error ?? Failure.invalid }
          return try readPhoto(url)
        }
        Task { @MainActor in
          switch result {
          case .success(let bytes): reply.send(bytes)
          case .failure(let error): reply.fail(error)
          }
        }
      }
    }
  }
}

extension SupabaseModule {
  func choosePhoto(context: CallContext, args: LocalSupabase_ChoosePhotoArgs) async throws -> String
  {
    let login = try api.signedIn()
    let photo: Data? = try await self.context.present(context) { presenter, reply in
      var options = PHPickerConfiguration()
      options.filter = .images
      options.preferredAssetRepresentationMode = .current
      let picker = PHPickerViewController(configuration: options)
      let delegate = Picker(reply)
      picker.delegate = delegate
      picker.presentationController?.delegate = delegate
      presenter.present(picker, animated: true)
      return { [delegate] in
        withExtendedLifetime(delegate) { picker.dismiss(animated: false) }
      }
    }
    guard let photo else { return "" }
    return try await api.keepPhoto(photo, for: login)
  }
}
