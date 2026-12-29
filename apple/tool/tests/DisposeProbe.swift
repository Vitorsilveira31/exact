import UIKit

@main
@MainActor
struct DisposeMain {
  static func check(_ cond: Bool, _ msg: String) {
    if !cond {
      fputs("FAIL: \(msg)\n", stderr)
      exit(2)
    }
  }

  static func main() {
    let view = SessionView(frame: CGRect(x: 0, y: 0, width: 300, height: 300), identity: 1)
    let nav = UINavigationController()
    nav.delegate = view
    let field = UITextField()
    field.delegate = view
    view.views[1] = field
    view.fieldValues[2] = "orphan"
    view.dirtyFields[2] = ("orphan", .input)
    view.composingFields[2] = FieldComposition()
    view.leavingField = LeavingField()
    view.entryByNode[1] = ExactSceneEntry(node: 1, visit: 1, outlet: 1)
    view.orderIndex = [ObjectIdentifier(view): [ObjectIdentifier(field): 0]]
    view.orderKeeps = [ObjectIdentifier(view): [ObjectIdentifier(field)]]
    view.recyclePool = NSObject()
    view.navigation[1] = nav
    view.routeDetents[1] = [.medium()]
    view.dialogues.controllers[9] = UIViewController()
    view.dialogues.handlers[9] = { _ in }
    view.dialogues.actionShapes[9] = ["a"]

    var eligible = true
    withUnsafeMutablePointer(to: &eligible) { flag in
      view.session = UnsafeMutableRawPointer(flag)
      view.publishWindowActivity()
      check(view.userActivity?.isEligibleForHandoff == true, "public visit must publish")
      flag.pointee = false
      view.publishWindowActivity()
      check(view.userActivity == nil, "private visit must withdraw")
      flag.pointee = true
      view.publishWindowActivity()
      check(view.userActivity != nil, "return must publish")
      view.dispose()
    }

    check(view.radioGroups.disposed, "dispose must release radio groups")
    check(nav.delegate == nil, "dispose must clear nav.delegate")
    check(field.delegate == nil, "dispose must clear field.delegate")
    check(view.leavingField == nil, "dispose must let a field go that waits to leave")
    check(view.userActivity == nil, "dispose must withdraw the article")
    check(view.windowHost == nil, "dispose must clear windowHost")
    check(view.entryByNode.isEmpty, "dispose must clear entryByNode")
    check(
      view.orderIndex == nil && view.orderKeeps.isEmpty, "dispose must clear orderIndex/orderKeeps")
    check(view.recyclePool == nil, "dispose must release the view and layer pool")
    check(view.routeDetents.isEmpty, "dispose must clear routeDetents")
    check(
      view.fieldValues.isEmpty && view.dirtyFields.isEmpty && view.composingFields.isEmpty,
      "dispose must clear orphaned field maps")
    check(
      view.dialogues.controllers.isEmpty && view.dialogues.handlers.isEmpty
        && view.dialogues.actionShapes.isEmpty, "dispose must dispose DialogHost collections")

    print("SESSION_VIEW_DISPOSE_PASSED")
    exit(0)
  }
}
