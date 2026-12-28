import UIKit

/// `prominentGlass()` filters a title of one colour for contrast with the appearance, not with the
/// button's tint: a dark ink turns white in the dark appearance, also on a light button. UIKit
/// leaves a text that has a background colour unfiltered.
///
/// UIKit dims a button under a presentation, and a disabled one that the app does not style, but
/// not a symbol that is drawn in the written ink. Such a button gets no keeper.
@MainActor func buttonInkKeeper(
  _ button: SceneButton, _ style: UInt32, _ node: ExactSceneNode?, _ disabledStyled: Bool
) -> ButtonInkKeep? {
  guard style == ButtonFaceOverride.prominentGlass, button.tintAdjustmentMode != .dimmed,
    disabledStyled || (node?.flags ?? 0) & SceneFlag.disabled == 0,
    #available(iOS 26.0, *)
  else { return nil }
  func unfiltered(
    _ prior: UIConfigurationTextAttributesTransformer?
  ) -> UIConfigurationTextAttributesTransformer {
    .init { incoming in
      var out = prior?(incoming) ?? incoming
      out.uiKit.backgroundColor = .clear
      return out
    }
  }
  return { config in
    config.titleTextAttributesTransformer = unfiltered(config.titleTextAttributesTransformer)
    config.subtitleTextAttributesTransformer = unfiltered(config.subtitleTextAttributesTransformer)
  }
}

/// Draws the button again when UIKit dims or restores it.
@MainActor func refreshButtonInk(_ button: SceneButton) {
  let id = UInt32(clamping: button.tag)
  guard button.faceSignature?.face?.style == ButtonFaceOverride.prominentGlass,
    let host = button.host, host.views[id] === button
  else { return }
  host.controlFace(id)
}
