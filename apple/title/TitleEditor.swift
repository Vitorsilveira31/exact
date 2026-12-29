import UIKit

private let titleFieldFlag: UInt32 = 1 << 25

@MainActor
private func editableTitle(_ scene: Snapshot, _ id: UInt32, _ route: UInt32, _ header: UInt32)
  -> Bool
{
  guard let row: ExactSceneChromeItem = scene.row(id, .chromeitem),
    row.route == route, row.header == header,
    row.flags & (titleFieldFlag | 2) == titleFieldFlag
  else { return false }
  return scene.node(id)?.kind == SceneKind.field.rawValue
}

@MainActor
private final class TitleEditor: UINavigationItemRenameDelegate {
  weak var host: SessionView?
  weak var page: UIViewController?
  let route: UInt32
  let id: UInt32
  let generation: UInt32
  private var edit: (NativeTarget, String)?

  init(_ host: SessionView, _ page: UIViewController, _ route: UInt32, _ node: ExactSceneNode) {
    self.host = host
    self.page = page
    self.route = route
    id = node.node
    generation = node.generation
  }

  func navigationItemShouldBeginRenaming(_ item: UINavigationItem) -> Bool {
    guard let page, page.navigationController?.topViewController === page,
      page.navigationItem === item, item.renameDelegate === self,
      let scene = host?.snapshot, scene.acceptsTarget(id, generation: generation),
      let chrome: ExactSceneChrome = scene.row(route, .chrome),
      chrome.bar != 2, editableTitle(scene, id, route, chrome.header)
    else { return false }
    return true
  }

  func navigationItem(
    _ item: UINavigationItem, willBeginRenamingWith proposed: String,
    selectedRange: Range<String.Index>
  ) -> (String, Range<String.Index>) {
    edit = nil
    guard navigationItemShouldBeginRenaming(item), let scene = host?.snapshot,
      let target = scene.nativeTarget(id)
    else { return (proposed, selectedRange) }
    let saved = scene.text(id)
    edit = (target, saved)
    return (saved, saved.startIndex..<saved.endIndex)
  }

  func navigationItem(_ item: UINavigationItem, shouldEndRenamingWith title: String) -> Bool {
    !title.allSatisfy(\.isWhitespace) && !title.contains(where: \.isNewline)
  }

  func navigationItem(_ item: UINavigationItem, didEndRenamingWith title: String) {
    // UIKit can finish after the field disappears, without calling shouldEndRenaming.
    item.title = page?.title
    guard item.renameDelegate === self, let (target, saved) = edit else { return }
    edit = nil
    guard let host, navigationItemShouldBeginRenaming(item),
      navigationItem(item, shouldEndRenamingWith: title),
      host.snapshot?.text(id) == saved, title != saved
    else { return }
    host.nativeInput(target, .controlchange, value: title)
  }
}

@MainActor
func projectTitleEditor(
  _ host: SessionView, _ page: UIViewController, _ route: UInt32, _ header: UInt32?,
  in scene: Snapshot
) {
  let item = page.navigationItem
  let old = item.renameDelegate as? TitleEditor
  let field = header.flatMap { root -> ExactSceneNode? in
    guard !arrangementOwnsBar(host, page) else { return nil }
    return scene.children(root).first { editableTitle(scene, $0, route, root) }.flatMap {
      scene.node($0)
    }
  }
  if let old {
    if old.route == route, old.id == field?.node, old.generation == field?.generation { return }
    item.renameDelegate = nil
    item.titleMenuProvider = nil
  }
  guard let field else { return }
  let editor = TitleEditor(host, page, route, field)
  item.renameDelegate = editor
  // The delegate is weak. The menu owns it for exactly this projection.
  item.titleMenuProvider = { [editor] actions in
    guard let page = editor.page, editor.navigationItemShouldBeginRenaming(page.navigationItem)
    else { return nil }
    return UIMenu(children: actions)
  }
}
