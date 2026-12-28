use super::read;

#[test]
fn malformed_xml_and_declared_entities_are_refused() {
    for (svg, reason) in [
        (
            "<svg viewBox='0 0 24 24'>\n<g><path d='M0 0h1'/></svg>",
            "closes `<g>`",
        ),
        (
            "<svg viewBox='0 0 24 24'><path d='M0 0h1'/>",
            "never closed",
        ),
        (
            "<!DOCTYPE svg [<!ENTITY a 'x'>]><svg viewBox='0 0 24 24'><path d='M0 0h1'/></svg>",
            "entity declaration",
        ),
        (
            "<svg viewBox='0 0 24 24' aria-label='&missing;'><path d='M0 0h1'/></svg>",
            "&missing;",
        ),
    ] {
        let error = read(svg).expect_err("malformed SVG must be refused");
        assert!(error.contains(reason), "{error}");
    }
}

#[test]
fn a_material_symbol_is_one_path_under_its_viewbox() {
    let svg = read(r#"<svg xmlns="http://www.w3.org/2000/svg" height="24" viewBox="0 -960 960 960" width="24"><path d="M280-80 120-240Z"/></svg>"#).unwrap();
    assert_eq!(svg.view_box, "0 -960 960 960");
    assert_eq!(svg.path, "M280-80 120-240Z");
    assert_eq!(svg.not_template, None);
}

#[test]
fn several_paths_of_one_fill_join_and_others_are_no_template() {
    let svg = read(r##"<svg viewBox="0 0 24 24"><g fill="#000"><path d="M0 0h1"/><path d="m2 2h1"/></g></svg>"##).unwrap();
    assert_eq!(svg.path, "M0 0h1;m2 2h1");
    assert_eq!(svg.not_template, None);
    let two = read(r##"<svg viewBox="0 0 24 24"><path fill="#f00" d="M0 0h1"/><path fill="#0000ff" d="M2 2h1"/></svg>"##).unwrap();
    assert_eq!(
        two.not_template.as_deref(),
        Some("it fills in more than one colour")
    );
    let gradient =
        read(r#"<svg viewBox="0 0 24 24"><linearGradient id="a"/><path d="M0 0h1"/></svg>"#)
            .unwrap();
    assert!(gradient.not_template.unwrap().contains("linearGradient"));
    // One colour is a template: `currentColor`, a hex fill, the default.
    for svg in [
        r#"<svg viewBox="0 0 24 24"><path fill="currentColor" d="M0 0h1"/><path fill="CurrentColor" d="M2 2h1"/></svg>"#,
        r##"<svg viewBox="0 0 24 24"><path fill="#000" d="M0 0h1"/><path fill="#000" d="M2 2h1"/></svg>"##,
        r#"<svg viewBox="0 0 24 24" fill="currentColor"><path d="M0 0h4v4H0Z"/></svg>"#,
        r#"<svg viewBox="0 0 24 24"><path d="M0 0h1"/></svg>"#,
    ] {
        assert_eq!(read(svg).unwrap().not_template, None, "{svg}");
    }
    // `color` is refused whatever it says (C2, closed): a template is
    // drawn in the host's colour.
    let color = read(
        r#"<svg viewBox="0 0 24 24" color="red"><path fill="currentColor" d="M0 0h1"/></svg>"#,
    )
    .unwrap();
    assert_eq!(
        color.not_template.as_deref(),
        Some("its `<svg>` has `color=\"red\"`")
    );
    assert!(
        color
            .fix
            .contains("a template is drawn in the host's colour; write `fill=\"currentColor\"`"),
        "{}",
        color.fix
    );
    assert!(read(r#"<svg viewBox="0 0 0 24"><path d="M0 0"/></svg>"#).is_err());
    assert!(read(r#"<svg><path d="M0 0"/></svg>"#).is_err());
}

/// An outline icon (Lucide's shape: strokes, a `<rect>`) names each reason
/// once and each fix, so one build says everything to change.
#[test]
fn every_reason_is_named_with_its_fix() {
    let svg = read(r#"<svg viewBox="0 0 24 24" fill="none" stroke="currentColor"><path d="M12 20h9"/><path d="M3 3h1"/><rect x="2" y="2" width="4" height="4"/></svg>"#).unwrap();
    assert_eq!(
        svg.not_template.as_deref(),
        Some("it has a stroke; a path is not filled; it has a `<rect>`, not only paths")
    );
    assert!(svg.fix.contains("Stroke to Path") && svg.fix.contains("Object to Path"));
    assert_eq!(svg.fix.matches("Stroke to Path").count(), 1);
}

/// comments and CDATA draw nothing; an inherited fill is the path's; a transform, a
/// stroke and an unfilled path are no template; `|` is no path data; `defs` draw nothing;
/// entities are decoded; attributes are apart.
#[test]
fn the_svg_is_read_as_xml_and_its_cascade() {
    let commented = read(r#"<svg viewBox="0 0 24 24"><!-- > <path d="M9 9"/> --><![CDATA[<path d="M8 8"/>]]><path d="M0 0h1"/></svg>"#).unwrap();
    assert_eq!(commented.path, "M0 0h1");
    let gradient = read(r#"<svg viewBox="0 0 24 24"><defs><linearGradient id="g"/></defs><path fill="url(#g)" d="M0 0h1"/></svg>"#).unwrap();
    assert!(gradient.not_template.is_some());
    for hidden in [
        r#"display="none""#,
        r#"visibility="hidden""#,
        r##"fill="#ff000080""##,
        r#"fill="rgba(0,0,0,.5)""#,
        r#"fill="transparent""#,
        r#"opacity="0.5""#,
    ] {
        let svg = read(&format!(
            r#"<svg viewBox="0 0 24 24"><path {hidden} d="M0 0h1"/></svg>"#
        ))
        .unwrap();
        assert!(svg.not_template.is_some(), "{hidden}");
    }
    let nested = read(r#"<svg viewBox="0 0 24 24"><svg x="12" viewBox="0 0 10 10"><path d="M0 0h1"/></svg></svg>"#).unwrap();
    assert!(nested.not_template.is_some());
    let nested = read(r##"<svg viewBox="0 0 24 24"><g fill="#f00"><g fill="#00f"><path d="M0 0h1"/><path d="M2 2h1"/></g></g></svg>"##).unwrap();
    assert_eq!(nested.not_template, None);
    let moved =
        read(r#"<svg viewBox="0 0 24 24"><path transform="scale(2)" d="M0 0h1"/></svg>"#).unwrap();
    assert!(moved.not_template.unwrap().contains("transform"));
    for lost in [r#"fill-rule="winding""#, r#"clip-path="url(#a)""#] {
        let svg = read(&format!(
            r#"<svg viewBox="0 0 24 24"><path {lost} d="M0 0h1"/></svg>"#
        ))
        .unwrap();
        assert!(svg.not_template.is_some(), "{lost}");
    }
    let fine = read(
        r#"<svg viewBox="0 0 24 24"><path fill-rule="nonzero" opacity="1" d="M0 0h1"/></svg>"#,
    )
    .unwrap();
    assert_eq!(fine.not_template, None);
    let quoted =
        read(r#"<svg aria-label="A > B" viewBox="0 0 24 24"><path d="M0 0h1"/></svg>"#).unwrap();
    assert_eq!(quoted.path, "M0 0h1");
    assert!(read(r#"<svg viewBox="0 0 24 24"><path d="M0 0|L24 24"/></svg>"#).is_err());
    let defs =
        read(r#"<svg viewBox="0 0 24 24"><defs><path d="M9 9h1"/></defs><path d="M0 0h1"/></svg>"#)
            .unwrap();
    assert_eq!(defs.path, "M0 0h1");
    let entity = read(r#"<svg viewBox="0&#32;0 24 24"><path d="M0&#x20;0h1"/></svg>"#).unwrap();
    assert_eq!(
        (entity.view_box.as_str(), entity.path.as_str()),
        ("0 0 24 24", "M0 0h1")
    );
    assert!(read(r#"<svg viewBox="0 0 24 24"><path d="M0 0"fill="red"/></svg>"#).is_err());
}

#[test]
fn numeric_references_may_have_leading_zeroes() {
    for zero in ["&#00000000000048;", "&#x00000000000030;"] {
        let svg = read(&format!(
            r#"<svg viewBox="0 0 24 24"><path d="M{zero} 0h1"/></svg>"#
        ))
        .unwrap();
        assert_eq!(svg.not_template, None);
        assert_eq!(svg.path, "M0 0h1");
    }
    for invalid in ["&#0000001114112;", "&#x00000000d800;", "&unknown;"] {
        assert!(read(&format!(
            r#"<svg viewBox="0 0 24 24"><path d="M{invalid} 0h1"/></svg>"#
        ))
        .is_err());
    }
}

/// Stage 14 C2: a path's `fill-rule` from its attribute or inherited from
/// `<g>` and `<svg>`; even-odd is a template, one rule for the icon; a mix
/// is refused naming the drawn paths.
#[test]
fn a_fill_rule_is_read_through_the_cascade_one_for_the_icon() {
    for svg in [
        r#"<svg viewBox="0 0 24 24"><path fill-rule="evenodd" d="M0 0h1"/></svg>"#,
        r#"<svg viewBox="0 0 24 24"><path fill-rule=" EvenOdd " d="M0 0h1"/></svg>"#,
        r#"<svg viewBox="0 0 24 24"><g fill-rule="evenodd"><path d="M0 0h1"/><path d="M2 2h1"/></g></svg>"#,
        r#"<svg viewBox="0 0 24 24" fill-rule="evenodd"><g><path d="M0 0h1"/></g></svg>"#,
    ] {
        let read = read(svg).unwrap();
        assert_eq!(
            (read.not_template.as_deref(), read.even_odd),
            (None, true),
            "{svg}"
        );
    }
    for svg in [
        r#"<svg viewBox="0 0 24 24"><path d="M0 0h1"/></svg>"#,
        r#"<svg viewBox="0 0 24 24"><path fill-rule="nonzero" d="M0 0h1"/></svg>"#,
        r#"<svg viewBox="0 0 24 24"><g fill-rule="evenodd"><path fill-rule="nonzero" d="M0 0h1"/></g></svg>"#,
    ] {
        let read = read(svg).unwrap();
        assert_eq!(
            (read.not_template.as_deref(), read.even_odd),
            (None, false),
            "{svg}"
        );
    }
    let mixed = read(r#"<svg viewBox="0 0 24 24"><path fill-rule="evenodd" d="M0 0h1"/><path d="M2 2h1"/><g fill-rule="evenodd"><path d="M4 4h1"/></g></svg>"#).unwrap();
    assert_eq!(
        mixed.not_template.as_deref(),
        Some("its paths mix fill rules (evenodd: drawn path 1, 3; nonzero: drawn path 2)")
    );
    assert!(mixed.fix.contains("the same `fill-rule`"), "{}", mixed.fix);
    // A rule written in `<defs>` paints nothing; `clip-rule` outside a
    // `<clipPath>` paints nothing either.
    let defs = read(r#"<svg viewBox="0 0 24 24"><defs><path fill-rule="evenodd" d="M9 9h1"/></defs><path clip-rule="evenodd" d="M0 0h1"/></svg>"#).unwrap();
    assert_eq!((defs.not_template, defs.even_odd), (None, false));
    // The other reasons are refused as before, beside an even-odd rule.
    for lost in [
        r#"transform="scale(2)""#,
        r#"opacity="0.5""#,
        r#"stroke="black""#,
        r#"fill="none""#,
        r#"clip-path="url(#a)""#,
        r#"mask="url(#a)""#,
        r#"filter="url(#a)""#,
    ] {
        let svg = read(&format!(
            r#"<svg viewBox="0 0 24 24"><path fill-rule="evenodd" {lost} d="M0 0h1"/></svg>"#
        ))
        .unwrap();
        assert!(svg.not_template.is_some(), "{lost}");
    }
}

/// C2, closed: a template reads no `style` at all and its presentation values exactly.
/// Every bypass from every round is refused, each naming what it found.
#[test]
fn every_bypass_from_every_round_is_refused() {
    let cases = [
        // the comment override; attribute `!important`.
        (
            r#"<path fill-rule="evenodd" style="/* x */ fill-rule:nonzero" d="M0 0h1"/>"#,
            "its `<path>` has a `style`",
        ),
        (
            r#"<path fill-rule="evenodd !important" d="M0 0h1"/>"#,
            "its `<path>` has `fill-rule=\"evenodd !important\"`, not a value a template reads",
        ),
        // a quoted `/*`; an escaped name.
        (
            r#"<path fill-rule="evenodd" style="--x:'/*'; fill-rule:nonzero; --y:'*/'" d="M0 0h1"/>"#,
            "its `<path>` has a `style`",
        ),
        (
            r#"<path fill-rule="evenodd" style="fill-\72 ule:nonzero" d="M0 0h1"/>"#,
            "its `<path>` has a `style`",
        ),
        // parentheses, brackets, `all`.
        (
            r#"<path fill-rule="nonzero" style="--x:(;fill-rule:evenodd;)" d="M0 0h1"/>"#,
            "its `<path>` has a `style`",
        ),
        (
            r#"<path fill-rule="nonzero" style="--x:[;fill-rule:evenodd;]" d="M0 0h1"/>"#,
            "its `<path>` has a `style`",
        ),
        (
            r#"<path fill-rule="evenodd" style="all:initial" d="M0 0h4v4H0Z M1 1h2v2H1Z"/>"#,
            "its `<path>` has a `style`",
        ),
        (
            r#"<g style="all:initial"><path d="M0 0h4v4H0Z"/></g>"#,
            "its `<g>` has a `style`",
        ),
        (
            r#"<path style="fill-rule:evenodd; all:initial" d="M0 0h1"/>"#,
            "its `<path>` has a `style`",
        ),
        (
            r#"<g style="all:inherit"><path d="M0 0h1"/></g>"#,
            "its `<g>` has a `style`",
        ),
        (
            r#"<path style="display:(;fill-rule:evenodd;display:)" d="M0 0h1"/>"#,
            "its `<path>` has a `style`",
        ),
        (
            "<path fill-rule=\"evenodd\u{a0}\" d=\"M0 0h1\"/>",
            "its `<path>` has `fill-rule=\"evenodd\u{a0}\"`, not a value a template reads",
        ),
        (
            "<path fill=\"\u{a0}none\" d=\"M0 0h1\"/>",
            "its `<path>` has `fill=\"\u{a0}none\"`, not a value a template reads",
        ),
        (
            "<path style=\"fill\u{a0}-rule:evenodd\" d=\"M0 0h1\"/>",
            "its `<path>` has a `style`",
        ),
        (
            r#"<path style="fill:none;fill:rgb()" d="M0 0h1"/>"#,
            "its `<path>` has a `style`",
        ),
        (
            r#"<path fill="rgb(0,0,0,0)" d="M0 0h1"/>"#,
            "its `<path>` has `fill=\"rgb(0,0,0,0)\"`, not a value a template reads",
        ),
        (
            r#"<path fill="hsl(0,0%,0%,0)" d="M0 0h1"/>"#,
            "its `<path>` has `fill=\"hsl(0,0%,0%,0)\"`, not a value a template reads",
        ),
        (
            r#"<g fill="none"><g fill="inherit"><path d="M0 0h1"/></g></g>"#,
            "its `<g>` has `fill=\"inherit\"`, not a value a template reads",
        ),
        // The exact lists themselves: `black` (no template writes it),
        // a named colour, `inherit` on a rule, a four-digit hex, an
        // Illustrator export's `<style>` block.
        (
            r#"<path fill="black" d="M0 0h1"/>"#,
            "its `<path>` has `fill=\"black\"`, not a value a template reads",
        ),
        (
            r#"<path fill-rule="inherit" d="M0 0h1"/>"#,
            "its `<path>` has `fill-rule=\"inherit\"`, not a value a template reads",
        ),
        (
            r##"<path fill="#000f" d="M0 0h1"/>"##,
            "its `<path>` has `fill=\"#000f\"`, not a value a template reads",
        ),
        (
            r#"<defs><style>.cls-1{fill:#000}</style></defs><path class="cls-1" d="M0 0h4v4H0Z"/>"#,
            "it has a `<style>` block",
        ),
        // namespaces, CDATA (a DOCTYPE below: it precedes the root).
        (
            r#"<s:style xmlns:s="http://www.w3.org/2000/svg">path{fill-rule:nonzero}</s:style><path fill-rule="evenodd" d="M0 0h1"/>"#,
            "its `<s:style>` has a namespace prefix",
        ),
        (
            r#"<g xmlns="http://www.w3.org/1999/xhtml"><path d="M0 0h1"/></g>"#,
            "its `<g>` declares `xmlns=\"http://www.w3.org/1999/xhtml\"`",
        ),
        (
            r#"<g xmlns="http://www.w3.org/2000/svg"><path d="M0 0h1"/></g>"#,
            "its `<g>` declares `xmlns=\"http://www.w3.org/2000/svg\"`",
        ),
        (
            r##"<path xlink:href="#a" d="M0 0h1"/>"##,
            "its `<path>` has `xlink:href`, a namespaced attribute",
        ),
        (
            r#"<![CDATA[x]]><path d="M0 0h1"/>"#,
            "it has a CDATA section",
        ),
    ];
    let doctype = read(r#"<!DOCTYPE svg [<!ATTLIST path fill-rule CDATA "evenodd">]><svg viewBox="0 0 24 24"><path d="M0 0h1"/></svg>"#).unwrap();
    assert!(
        doctype
            .not_template
            .as_deref()
            .unwrap_or("")
            .starts_with("it has a DOCTYPE"),
        "{:?}",
        doctype.not_template
    );
    let plain = read(r#"<!doctype svg><svg viewBox="0 0 24 24"><path d="M0 0h1"/></svg>"#).unwrap();
    assert!(
        plain
            .not_template
            .as_deref()
            .unwrap_or("")
            .starts_with("it has a DOCTYPE"),
        "{:?}",
        plain.not_template
    );
    let xmlns =
        read(r#"<svg xmlns:x="http://example.com/x" viewBox="0 0 24 24"><path d="M0 0h1"/></svg>"#)
            .unwrap();
    assert_eq!(
        xmlns.not_template.as_deref(),
        Some("its `<svg>` declares `xmlns:x=\"http://example.com/x\"`")
    );
    let root = read(
        r#"<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"><path d="M0 0h1"/></svg>"#,
    )
    .unwrap();
    assert_eq!(root.not_template, None, "the root's default SVG namespace");
    for (body, reason) in cases {
        let svg = format!(r#"<svg viewBox="0 0 24 24">{body}</svg>"#);
        let read = read(&svg).unwrap();
        let why = read.not_template.clone().unwrap_or_default();
        assert!(why.starts_with(reason), "{svg}: {why}");
        assert!(
            read.fix
                .contains("drop the `style` attribute or the `<style>` block")
                || read.fix.contains("exactly")
                || read.fix.contains("a template is plain SVG"),
            "{svg}: {}",
            read.fix
        );
    }
}
