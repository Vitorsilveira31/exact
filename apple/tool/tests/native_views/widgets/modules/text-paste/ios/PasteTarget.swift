import UIKit

@MainActor final class PasteTarget: UIResponder {
  override init() {
    super.init()
    pasteConfiguration = UIPasteConfiguration(forAccepting: NSString.self)
  }
  var accept: ((String) -> Void)?
  private var generation = 0
  private var pending: Progress?

  func cancel() {
    generation += 1
    pending?.cancel()
    pending = nil
  }

  override func paste(itemProviders: [NSItemProvider]) {
    cancel()
    guard let provider = itemProviders.first(where: { $0.canLoadObject(ofClass: NSString.self) })
    else { return }
    let request = generation
    pending = provider.loadObject(ofClass: NSString.self) { [weak self] object, error in
      let value = error == nil ? object as? String : nil
      DispatchQueue.main.async {
        guard let self, self.generation == request, let progress = self.pending else { return }
        self.pending = nil
        if !progress.isCancelled, let value { self.accept?(value) }
      }
    }
  }
}
