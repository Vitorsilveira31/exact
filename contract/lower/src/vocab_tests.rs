use super::*;

/// Every scanned spelling resolves, or is a refusal the compiler names.
#[test]
fn every_candidate_resolves_or_is_a_refusal() {
    for name in TAG_CANDIDATES {
        assert!(
            tags::tag(name).is_some(),
            "tag `{name}` is scanned but refused"
        );
    }
    for name in ATTR_CANDIDATES {
        assert!(
            tags::attr(name).is_some(),
            "attribute `{name}` is scanned but refused"
        );
    }
    for name in RENAMED_CANDIDATES {
        assert!(tags::attr(name).is_none(), "renamed `{name}` is admitted");
        assert!(
            tags::renamed(name).is_some() || matches!(*name, "className" | "class" | "style"),
            "`{name}` is scanned in `renamed` but names nothing"
        );
    }
    for name in HTML_CANDIDATES {
        assert!(tags::tag(name).is_none(), "HTML `{name}` is admitted");
        assert!(tags::html_tag(name).is_some(), "`{name}` names nothing");
    }
}

/// Arm bodies are skipped: their value literals are never candidates.
#[test]
fn the_scan_reads_patterns_only() {
    for value in ["flex", "pre-wrap", "absolute", "font-size", "hidden"] {
        assert!(
            !TAG_CANDIDATES.contains(&value),
            "`{value}` scanned as a tag"
        );
        assert!(
            !RENAMED_CANDIDATES.contains(&value),
            "`{value}` scanned as renamed"
        );
    }
    for name in ["column", "feSpotLight", "rect", "clipPath", "head", "label"] {
        assert!(TAG_CANDIDATES.contains(&name), "tag `{name}` missed");
    }
    assert!(
        ATTR_CANDIDATES.contains(&"press"),
        "attribute `press` missed"
    );
    // Style names are a table, not scanned arms (LLP 1081 D8).
    let listed: Vec<&str> = attrs().into_iter().map(|(n, _)| n).collect();
    for name in [
        "padding",
        "animation-play-state",
        "overscroll-behavior",
        "-exact-press-opacity",
    ] {
        assert!(listed.contains(&name), "attribute `{name}` missed");
    }
    assert!(RENAMED_CANDIDATES.contains(&"keyboardAvoiding"));
    assert!(HTML_CANDIDATES.contains(&"form"));
    assert!(!HTML_CANDIDATES.contains(&"label"));
    assert_eq!(default(StyleId::PaddingTop), Some("0"));
    assert_eq!(default(StyleId::FlexDirection), Some("row"));
}

#[test]
fn progress_offers_countdown_after_either_endpoint() {
    let offers = |attrs: &[Attr]| attributes("progress", attrs).any(|name| name == "format");
    assert!(!offers(&[]));
    for name in ["start", "end"] {
        let span = Span::default();
        let endpoint = Attr {
            name: name.into(),
            span,
            written: true,
            value: Expr::Number(1., span),
        };
        assert!(offers(&[endpoint]), "missing format after {name}");
    }
}
