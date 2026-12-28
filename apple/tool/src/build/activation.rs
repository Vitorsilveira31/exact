use std::fmt::Write;

/// Who takes a press from an assistive technology. A class can have one override of it.
#[derive(Clone, Copy)]
pub(super) struct Activation {
    /// The menu that the button opens, first of all.
    pub menu: bool,
    /// The control itself, for a press that reads its event.
    pub press_detail: bool,
    /// The control itself where it is clipped.
    pub clip: bool,
}

pub(super) fn emit(out: &mut String, declaration: &str, by: Activation) {
    let _ = writeln!(out, "{declaration} {{");
    out.push_str("  override func accessibilityActivate() -> Bool {\n");
    if by.menu {
        out.push_str("    if opensButtonMenu(self) { return true }\n");
    }
    if !by.press_detail && !by.clip {
        out.push_str("    return super.accessibilityActivate()\n  }\n}\n");
        return;
    }
    if !by.press_detail {
        out.push_str("    guard hasLeafClip(self) else { return super.accessibilityActivate() }\n");
    }
    out.push_str(r#"    guard isEnabled, isUserInteractionEnabled, allControlEvents.contains(.touchUpInside) else {
      return super.accessibilityActivate()
    }
    sendActions(for: .touchUpInside)
    return true
  }
}
"#);
}
