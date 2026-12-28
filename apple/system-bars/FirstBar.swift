import UIKit

/// From iOS 26, the first bar of a process loads the system's glass, which holds the main thread
/// for several frames. An app that starts without a bar would drop them in its first push, so it
/// lays out a bar that nobody sees while its first page rests.
@MainActor func prepareFirstBar(_ host: SessionView) {
  guard #available(iOS 26.0, tvOS 26.0, *) else { return }
  let timer = Timer(timeInterval: 0.5, repeats: false) { [weak host] _ in
    MainActor.assumeIsolated { host?.layOutFirstBar() }
  }
  // In the default mode it waits while a finger or its momentum scrolls.
  RunLoop.main.add(timer, forMode: .default)
}

extension SessionView {
  fileprivate func layOutFirstBar() {
    // The pages of sheets and of other columns have stacks of their own. A closed session has none.
    let stacks = controllers.values.compactMap(\.navigationController)
    guard let window, !stacks.isEmpty, stacks.allSatisfy(\.isNavigationBarHidden) else { return }
    if stacks.contains(where: { $0.transitionCoordinator != nil }) { return prepareFirstBar(self) }
    let bar = UINavigationBar(frame: CGRect(x: 0, y: 0, width: window.bounds.width, height: 54))
    let page = UINavigationItem()
    page.rightBarButtonItem = UIBarButtonItem(systemItem: .action)
    bar.items = [UINavigationItem(), page]
    UIView.performWithoutAnimation {
      // UIKit makes the glass only in a window. The bar leaves before the next frame.
      window.insertSubview(bar, at: 0)
      bar.layoutIfNeeded()
      bar.removeFromSuperview()
    }
  }
}
