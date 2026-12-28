import UIKit

@MainActor func buttonReplacement(
  _ host: SessionView, _ snapshot: Snapshot, _ button: SceneButton
) -> (() -> Void)? {
  guard let (id, generation, old) = host.buttonSymbolIdentity(button),
    snapshot.node(id)?.generation == generation,
    let style: ExactSceneImageStyle = snapshot.row(id, .imagestyle), style.symbol_rendering & 4 != 0
  else { return nil }
  return symbolReplacement(button.imageView, from: old, to: host.currentImageSource(snapshot, id))
}
