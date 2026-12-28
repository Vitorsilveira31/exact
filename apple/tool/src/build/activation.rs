use std::fmt::Write;

/// A press that reads the event and a clipped control both need direct activation.
pub(super) fn emit(out: &mut String, declaration: &str, press_detail: bool) {
    let _ = writeln!(out, "{declaration} {{");
    out.push_str("  override func accessibilityActivate() -> Bool {\n");
    if !press_detail {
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
