#if os(macOS)
  import AppKit
  typealias MenuImageOwner = NSMenuItem
#else
  import UIKit
  typealias MenuImageOwner = UIMenuElement
#endif

func preferMenuImage(_ item: MenuImageOwner, informative: Bool = true) {
  #if compiler(>=6.4)
    if #available(macOS 27, iOS 27, *) {
      item.preferredImageVisibility = informative ? .visible : .automatic
    }
  #endif
}
