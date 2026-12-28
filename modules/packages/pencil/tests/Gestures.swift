import ExactAppModules
import UIKit

@main
struct Gestures {
  @MainActor static func main() throws {
    var events: [String] = []
    let sink = ExactNativeEvents(
      emit: { _, text in
        let event = try! JSONSerialization.jsonObject(with: Data(text.utf8)) as! [String: Any]
        let value = (event["args"] as! [[String: String]])[0]
        events.append(
          [event["exact:event"] as! String, value["phase"]!, value["preferredAction"]!].joined(
            separator: " "))
      }, onIntrinsicSize: { _ in })
    let module = ExactPencilModule(context: ExactModuleContext())
    let factory = ExactPencilModule.views.values.first!
    let listener = try factory.create(module: module, props: [:], events: sink)
    let anchor = listener.view as! PencilAnchor
    precondition(anchor.interaction.view === anchor && anchor.interaction.delegate === anchor)
    anchor.frame = CGRect(x: 0, y: 0, width: 1, height: 1)
    precondition(anchor.hitTest(.zero, with: nil) == nil)
    precondition(!anchor.isAccessibilityElement)
    anchor.doubleTap(.switchEraser)
    anchor.doubleTap(.switchPrevious)
    anchor.doubleTap(.showColorPalette)
    if #available(iOS 17.5, *) {
      anchor.squeezed(.began, .showInkAttributes)
      anchor.squeezed(.changed, .showContextualPalette)
      anchor.squeezed(.cancelled, .ignore)
      anchor.squeezed(.ended, .runSystemShortcut)
    }
    precondition(
      events == [
        "doubleTap ended switchEraser", "doubleTap ended switchPrevious",
        "doubleTap ended showColorPalette",
        "squeeze began showInkAttributes", "squeeze changed showContextualPalette",
        "squeeze cancelled ignore",
        "squeeze ended runSystemShortcut",
      ])
    anchor.pencilInteractionDidTap(anchor.interaction)
    precondition(events.count == 8 && events[7].hasPrefix("doubleTap ended "))
    listener.destroy()
    precondition(anchor.interaction.view == nil && anchor.interaction.delegate == nil)
    anchor.doubleTap(.switchEraser)
    precondition(events.count == 8)
    print("passed")
  }
}
