import ExactAppModules
import UIKit

@main @MainActor
struct CheckOutline {
  static func main() throws {
    var toggles: [String] = []
    let events = ExactNativeEvents(
      emit: { _, text in
        let event = try! JSONSerialization.jsonObject(with: Data(text.utf8)) as! [String: Any]
        precondition(event["exact:event"] as? String == "toggled")
        toggles += event["args"] as! [String]
      }, onIntrinsicSize: { _ in })
    let items = #"""
      [{"id":"c","parent":"b","name":"Verbs"},
       {"id":"a","parent":"","name":"Study"},
       {"id":"b","parent":"a","name":"Japanese"}]
      """#
    let module = OutlineModule(context: ExactModuleContext())
    let outline = try OutlineModule.views["folder-outline"]!.create(
      module: module, props: ["items": items, "expanded": "[]"], events: events)
    func show(_ expanded: String, _ rows: String = items) throws {
      try outline.setProps(["items": rows, "expanded": expanded])
    }
    let list = outline.view as! UICollectionView
    list.frame = CGRect(x: 0, y: 0, width: 320, height: 400)
    let data = list.dataSource as! UICollectionViewDiffableDataSource<Int, String>
    func expect(_ ids: [String]) {
      precondition(data.snapshot(for: 0).visibleItems == ids)
      precondition(list.numberOfItems(inSection: 0) == ids.count)
    }
    expect(["a"])
    let tooMany = Array(repeating: "a", count: 33)
    let tooManyIDs = String(decoding: try JSONEncoder().encode(tooMany), as: UTF8.self)
    for (bad, expanded) in [
      (items, tooManyIDs),
      (items.replacingOccurrences(of: #""parent":"b""#, with: #""parent":"missing""#), "[]"),
      (items.replacingOccurrences(of: #""id":"c""#, with: #""id":"a""#), "[]"),
      (items.replacingOccurrences(of: #""parent":"""#, with: #""parent":"c""#), "[]"),
    ] {
      do {
        try show(expanded, bad)
        preconditionFailure("Accepted malformed folders")
      } catch {}
      expect(["a"])
    }
    func tap(_ index: Int) {
      list.layoutIfNeeded()
      let cell = list.cellForItem(at: IndexPath(item: index, section: 0))!
      func controls(_ view: UIView) -> [UIControl] {
        if let control = view as? UIControl { return [control] }
        return view.subviews.flatMap { controls($0) }
      }
      // A simulator probe has no UIApplication to dispatch sendActions.
      let button = controls(cell).first!
      button.enumerateEventHandlers { _, target, _, _ in
        if let (receiver, selector) = target {
          _ = (receiver as! NSObject).perform(selector, with: button)
        }
      }
    }
    tap(0)
    expect(["a"])
    try show(#"["a"]"#)
    expect(["a", "b"])
    tap(1)
    try show(#"["a","b"]"#)
    expect(["a", "b", "c"])
    tap(0)
    try show(#"["b"]"#)
    expect(["a"])
    tap(0)
    try show(#"["a","b"]"#)
    expect(["a", "b", "c"])
    precondition(toggles == ["a", "b", "a", "a"])
    list.layoutIfNeeded()
    for (index, name) in ["Study", "Japanese", "Verbs"].enumerated() {
      let cell =
        list.cellForItem(at: IndexPath(item: index, section: 0)) as! UICollectionViewListCell
      precondition((cell.contentConfiguration as? UIListContentConfiguration)?.text == name)
      precondition(cell.accessories.count == (index == 2 ? 0 : 1))
    }
    let renamed = items.replacingOccurrences(of: "Verbs", with: "Nouns")
    try show(#"["a","b"]"#, renamed)
    list.layoutIfNeeded()
    let leaf = list.cellForItem(at: IndexPath(item: 2, section: 0))!
    precondition((leaf.contentConfiguration as? UIListContentConfiguration)?.text == "Nouns")
    expect(["a", "b", "c"])
    outline.destroy()
    precondition(list.dataSource == nil)
    print("passed")
  }
}
