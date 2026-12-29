import ExactAppModules
import ExactModules
import Foundation

#if os(macOS)
  import CoreServices

  /// One search at a time: Apple does not say that Dictionary Services can run several.
  private actor Dictionaries {
    func has(_ term: String) -> Bool {
      // A newer word cancels the searches that still wait here.
      guard !Task.isCancelled else { return false }
      let whole = CFRange(location: 0, length: term.utf16.count)
      return DCSCopyTextDefinition(nil, term as CFString, whole) != nil
    }
  }
#else
  import UIKit

  /// The library closes itself without telling a delegate. A view inside it sees it leave.
  private final class Departure: UIView {
    private let finish: () -> Void
    private weak var library: UIViewController?

    init(of library: UIViewController, _ finish: @escaping () -> Void) {
      (self.library, self.finish) = (library, finish)
      super.init(frame: .zero)
      library.view.addSubview(self)
    }

    required init?(coder: NSCoder) { nil }

    override func didMoveToWindow() {
      super.didMoveToWindow()
      guard window == nil else { return }
      DispatchQueue.main.async { [self] in
        if library?.presentingViewController == nil { finish() }
      }
    }
  }
#endif

final class ExactDictionaryModule: ExactModule {
  #if os(macOS)
    private let dictionaries = Dictionaries()
  #endif

  private func term(_ text: String) -> String {
    text.trimmingCharacters(in: .whitespacesAndNewlines)
  }

  func hasDefinition(context _: CallContext, args: ExactDictionary_HasDefinitionArgs) async throws
    -> Bool
  {
    let term = term(args.term)
    guard !term.isEmpty else { return false }
    #if os(macOS)
      // The first search opens the dictionaries and can take longer than a frame.
      return await dictionaries.has(term)
    #else
      return UIReferenceLibraryViewController.dictionaryHasDefinition(forTerm: term)
    #endif
  }

  func lookUp(context call: CallContext, args: ExactDictionary_LookUpArgs) async throws -> Bool {
    let term = term(args.term)
    guard !term.isEmpty else {
      throw ModuleCallError.invalidArgument(field: "term", detail: "Pass a word or an expression.")
    }
    return try await context.present(call) { presenter, reply in
      #if os(macOS)
        reply.send(try self.context.define(call, term))
        return {}
      #else
        let library = UIReferenceLibraryViewController(term: term)
        _ = Departure(of: library) { reply.send(true) }
        presenter.present(library, animated: true)
        guard library.presentingViewController != nil else {
          throw ModuleCallError.busy(resource: "presentation")
        }
        return { [weak library] in
          library?.presentingViewController?.dismiss(animated: false)
        }
      #endif
    }
  }
}
