import UIKit

extension ShareExcerpt {
  /// UIKit offers both versions of an item only through a configuration of item providers.
  @MainActor func sheet(_ items: [Any], _ title: String, _ preview: UIImage? = nil)
    -> UIActivityViewController?
  {
    guard items.contains(where: { $0 is NSItemProvider }) else { return nil }
    return UIActivityViewController(
      activityItemsConfiguration: configuration(items, title, preview))
  }

  @MainActor func configuration(_ items: [Any], _ title: String, _ preview: UIImage? = nil)
    -> UIActivityItemsConfiguration
  {
    let configuration = UIActivityItemsConfiguration(
      itemProviders: items.compactMap { item in
        switch item {
        case let provider as NSItemProvider: provider
        case let url as URL: NSItemProvider(object: url as NSURL)
        case let image as UIImage: NSItemProvider(object: image)
        default: nil
        }
      })
    let metadata = preview.flatMap { shareMetadata(nil, title, $0) }
    if !title.isEmpty || metadata != nil {
      configuration.metadataProvider = {
        switch $0 {
        case .title: title.isEmpty ? nil : title
        case .linkPresentationMetadata: metadata
        default: nil
        }
      }
    }
    return configuration
  }
}
