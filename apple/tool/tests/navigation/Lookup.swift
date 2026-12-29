import ExactAppModules
import UIKit

final class LookupModule: ExactModule {
  private var log = ""

  override class var views: [String: ExactNativeFactory] {
    [
      Lookup.tag: Lookup.factory { module, events in
        let instance = Lookup(events: events)
        instance.record = { entry in
          module.log += entry + "\n"
          try! module.log.write(
            to: URL.documentsDirectory.appending(path: "lookup"), atomically: true, encoding: .utf8)
        }
        return instance
      }
    ]
  }
}

private final class Lookup: LocalLookup_WordLookup {
  var record: ((String) -> Void)?
  private var dictionary: DictionaryController?
  override var viewController: UIViewController? { dictionary }

  override func update(_ props: Props) {
    guard dictionary == nil else { return }
    dictionary = DictionaryController(term: props.term)
    dictionary?.record = record
    record?(props.term)
  }

  override func destroy() {
    guard let dictionary else { return }
    record?(
      dictionary.parent == nil && dictionary.viewIfLoaded?.superview == nil
        ? "destroy" : "still attached")
  }
}

private final class DictionaryController: UIReferenceLibraryViewController {
  var record: ((String) -> Void)?

  override func willMove(toParent parent: UIViewController?) {
    super.willMove(toParent: parent)
    if parent == nil {
      record?(view.superview != nil ? "removing" : "view already removed")
    } else {
      record?(viewIfLoaded?.superview == nil ? "adding" : "view already installed")
    }
  }

  override func didMove(toParent parent: UIViewController?) {
    super.didMove(toParent: parent)
    if let parent {
      record?(view.superview != nil && self.parent === parent ? "added" : "missing view or parent")
    } else {
      record?(view.superview == nil && self.parent == nil ? "removed" : "still mounted")
    }
  }

  override func viewDidAppear(_ animated: Bool) {
    super.viewDidAppear(animated)
    let form = view.window?.rootViewController?.presentedViewController
    let sheet = form?.presentedViewController as? UINavigationController
    guard let page = sheet?.topViewController, parent === page, view.isDescendant(of: page.view)
    else {
      record?("wrong parent")
      return
    }
    record?("appeared")
  }

  override func viewWillDisappear(_ animated: Bool) {
    super.viewWillDisappear(animated)
    record?(transitionCoordinator?.initiallyInteractive == true ? "swipe" : "not interactive")
  }

  override func viewDidDisappear(_ animated: Bool) {
    super.viewDidDisappear(animated)
    record?(parent != nil ? "disappeared" : "no parent")
  }
}
