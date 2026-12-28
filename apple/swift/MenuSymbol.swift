import UIKit

/// The key holds the symbol's name and the bytes of its style. Equal keys draw equal images.
@MainActor
func menuSymbol(_ host: SessionView, _ scene: Snapshot, _ id: UInt32, render: Bool)
  -> (key: String?, image: UIImage?, alternative: String)
{
  var ids = [id] + scene.children(id)
  guard let (node, source, style) = host.buttonSymbolEntry(scene, &ids),
    ((scene.row(node, .authored) as ExactSceneAuthored?)?.state ?? 0) & SceneState.displayNone == 0
  else { return (nil, nil, "") }
  let look = style.map { style in withUnsafeBytes(of: style) { [UInt8]($0) } } ?? []
  let state = (scene.row(node, .authored) as ExactSceneAuthored?)?.state ?? 0
  let alt = state & SceneState.hidden == 0 ? menuTitle(scene, node) : ""
  return ("\(source) \(look) \(alt)", render ? host.styledButtonSymbol(source, style) : nil, alt)
}
