use super::is_module_tag;

/// SVG elements' own props (LLP 1055.000's filter primitives among them)
/// stay a module's props; rows still bind first.
#[test]
fn svg_element_props_stay_a_modules_on_its_tag() {
    let attr = |name: &str| contract_syntax::Attr {
        name: name.into(),
        value: contract_syntax::Expr::Ident("v".into(), Default::default()),
        span: Default::default(),
        written: true,
    };
    for name in [
        "mode", "seed", "values", "in", "viewBox", "offset", "orient",
    ] {
        assert!(super::leftover("exact-fixture", &attr(name)), "{name}");
    }
    for name in ["width", "fill", "x", "filter"] {
        assert!(!super::leftover("exact-fixture", &attr(name)), "{name}");
    }
}

/// A row the leaf box never uses is refused on a module tag, by name;
/// the box's own rows, the events and the module's props are not.
#[test]
fn a_text_or_control_row_on_a_module_tag_is_refused_by_name() {
    let cx = crate::cx::LowerCx::default();
    let attr = |name: &str| contract_syntax::Attr {
        name: name.into(),
        value: contract_syntax::Expr::Ident("v".into(), Default::default()),
        span: Default::default(),
        written: true,
    };
    for name in [
        "appearance",
        "accent-color",
        "caret-color",
        "font-size",
        "font-family",
        "color",
        "line-height",
        "text-align",
        "white-space",
        "text-decoration-line",
        "text-decoration-color",
        "value",
        "placeholder",
        "autofocus",
        "type",
        "readonly",
        "inputmode",
        "spellcheck",
        "markup",
        "command",
        "commandfor",
        "href",
        "src",
        "popover",
        "virtualized",
        "playing",
        "ended",
        "timeupdate",
        "scroll",
    ] {
        let e = super::refused(&cx, "ghostty-terminal", &attr(name))
            .unwrap_or_else(|| panic!("{name} was not refused"));
        assert_eq!(e.id, "lower-native-attr");
        assert!(
            e.message
                .starts_with(&format!("`{name}` on `ghostty-terminal` is ")),
            "{}",
            e.message
        );
    }
    for name in [
        "width",
        "height",
        "flex",
        "min-height",
        "padding",
        "margin-top",
        "background-color",
        "opacity",
        "border-radius",
        "display",
        "position",
        "z-index",
        "transition",
        "testId",
        "id",
        "aria-label",
        "role",
        "inert",
        "disabled",
        "tabindex",
        "aria-hidden",
        "load",
        "press",
        "change",
        "message",
        "scheme",
        "mode",
        "seed",
        "photo",
        "class",
        "fontSize",
    ] {
        assert!(
            super::refused(&cx, "ghostty-terminal", &attr(name)).is_none(),
            "{name}"
        );
    }
    assert!(super::refused(&cx, "text", &attr("appearance")).is_none());
    assert!(super::refused(&cx, "input", &attr("value")).is_none());
}

#[test]
fn the_admission_is_lowercase_pcen_without_the_reserved_names() {
    for ok in [
        "ghostty-terminal",
        "photo-editor",
        "exact-fixture",
        "a-b-c",
        "x1-y_2",
    ] {
        assert!(is_module_tag(ok), "{ok}");
    }
    for no in [
        "text",
        "Ghostty-Terminal",
        "photo-Editor",
        "-lead",
        "trail-",
        "a--b",
        "1a-b",
        "font-face",
        "annotation-xml",
        "a-b.c",
    ] {
        assert!(!is_module_tag(no), "{no}");
    }
}
