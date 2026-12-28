//! What the core admits of an SVG drawing, on each host.
use super::*;

#[cfg(any(not(exact_core_product), exact_vectors))]
#[test]
fn vector_hosts_admit_literal_transforms_only_on_svg_groups_and_shapes() {
    let plan = contract::compile(
        r#"component App:
  state matrix = "scale(2)"
  view:
    svg width=24 height=24 transform="scale(2)":
      g transform="scale(2) rotate(45 12 12)":
        path transform="skewX(20) matrix(1 0 0 -1 0 24)" d="M0 0L4 4"
        rect width=2 height=2 transform=matrix
"#,
    )
    .unwrap();
    for host in [
        AdmissionHost::UIKit,
        AdmissionHost::AppKit,
        AdmissionHost::AndroidCanvas,
        AdmissionHost::Gtk,
        AdmissionHost::Portable,
    ] {
        for controls in [0, CONTROLS] {
            let mut sites = Vec::new();
            let mut links = DYNAMIC;
            links.property_mask |= controls;
            let report = links
                .admit_on(host, &plan, |site, key| {
                    if let (AdmissionSite::NodeBinding(node, _), "value.style.transform") =
                        (site, key)
                    {
                        sites.push(node.0);
                    }
                })
                .unwrap();
            assert_eq!(report.used["style.transform"], 4);
            assert!(!report.missing.contains_key("style.transform"));
            // The Linux host refuses the `svg` itself when it checks what may move.
            let refused: &[u32] = if host == AdmissionHost::Gtk {
                &[3]
            } else {
                &[0, 3]
            };
            assert_eq!(report.missing["value.style.transform"], refused.len());
            assert_eq!(sites, refused);
        }
    }
}

/// The keys that only UIKit admits: local clips and masks, then gradients.
pub(super) fn local_drawing_rows() -> [&'static str; 10] {
    let keys = [
        "node.SvgClipPath",
        "style.clip_path",
        "style.svg_mask",
        "node.SvgMask",
        "node.SvgLinearGradient",
        "node.SvgRadialGradient",
        "node.SvgStop",
        "style.stop_color",
        "style.stop_opacity",
        "node.SvgDefs",
    ];
    let plan = contract::compile(
        r##"component App:
  view:
    svg width=12 height=12:
      defs:
        clipPath id="c":
          circle r=2
      g clip-path="url(#c)"
      mask id="m":
        rect width=4 height=4 fill="#fff"
      circle r=2 mask="url(#m)"
      linearGradient id="l"
      radialGradient id="r":
        stop stop-color="red" stop-opacity=0.5
"##,
    )
    .unwrap();
    let report = DYNAMIC
        .admit_on(AdmissionHost::UIKit, &plan, |_, _| {})
        .unwrap();
    let absent = [
        cfg!(all(exact_core_product, not(exact_vector_clips))),
        cfg!(all(exact_core_product, not(exact_vector_gradients))),
    ];
    for (i, key) in keys.into_iter().enumerate() {
        let absent = match i {
            0..4 => absent[0],
            4..9 => absent[1],
            _ => absent[0] && absent[1],
        };
        assert_eq!(report.used[key], 1);
        assert_eq!(report.missing.contains_key(key), absent, "{key}");
    }
    keys
}

#[cfg(any(not(exact_core_product), exact_vectors))]
#[test]
fn a_literal_dash_offset_is_a_number_or_pixels() {
    for offset in ["2", "\"2px\"", "\"-1px\""] {
        let source = format!("component App:\n  view:\n    svg width=9 height=9:\n      circle r=4 stroke=\"red\" stroke-dasharray=4 stroke-dashoffset={offset}\n");
        for host in [
            AdmissionHost::UIKit,
            AdmissionHost::AppKit,
            AdmissionHost::AndroidCanvas,
        ] {
            let plan = contract::compile(&source).unwrap();
            let missing = DYNAMIC.admit_on(host, &plan, |_, _| {}).unwrap().missing;
            assert!(missing.is_empty(), "{offset}: {missing:?}");
        }
    }
}

#[cfg(any(not(exact_core_product), exact_vector_gradients))]
#[test]
fn a_gradient_is_literal_and_paints_only_a_uikit_drawing() {
    let source = r##"component App:
  state hot = false
  view:
    column:
      svg width=12 height=12 fill="url(#g)":
        circle r=2 stroke="url(#g)"
        radialGradient id="g" cx="50%" cy="50%" r="50%":
          stop stop-color="red" stop-opacity=0.5
"##;
    let missing = |source: &str, host| {
        let mut keys = DYNAMIC
            .admit_on(host, &contract::compile(source).unwrap(), |_, _| {})
            .unwrap()
            .missing;
        keys.retain(|key, _| key.starts_with("value."));
        keys.into_keys().collect::<Vec<_>>()
    };
    assert!(missing(source, AdmissionHost::UIKit).is_empty());
    for host in [AdmissionHost::AppKit, AdmissionHost::AndroidCanvas] {
        assert_eq!(
            missing(source, host),
            ["value.style.fill", "value.style.stroke"]
        );
    }
    for (from, to, key) in [
        ("circle r=2", "circle r=\"50%\"", "value.style.r"),
        ("circle r=2", "circle r=2 cx=\"50%\"", "value.style.cx"),
        ("circle r=2", "circle r=2 cy=\"50%\"", "value.style.cy"),
        (
            "\"red\"",
            "(hot ? \"red\" : \"blue\")",
            "value.style.stop_color",
        ),
        ("=0.5", "=(hot ? 1 : 0)", "value.style.stop_opacity"),
    ] {
        assert_eq!(
            missing(&source.replace(from, to), AdmissionHost::UIKit),
            [key],
            "{to}"
        );
    }
}

#[cfg(any(not(exact_core_product), exact_inset_clip))]
#[test]
fn inset_clip_requires_a_rectangular_literal_on_a_uikit_leaf() {
    let plan = contract::compile(
        r#"component App:
  state shape = "inset(50%)"
  view:
    column:
      text "Today" clip-path="inset(50%)"
      button "Previous" clip-path="inset(2px 10% 3 4)"
      button "Next" clip-path="none"
      button "Painted" appearance="none" clip-path="inset(4px)"
      text "Bound" clip-path=shape
      button "Round" clip-path="inset(10% round 2)"
      text "Circle" clip-path="circle()"
      view clip-path="inset(0)"
      text:
        text "Run" clip-path="inset(50%)"
      button:
        text "Caption" clip-path="inset(50%)"
"#,
    )
    .unwrap();
    let report = DYNAMIC
        .admit_on(AdmissionHost::UIKit, &plan, |_, _| {})
        .unwrap();
    let clips: Vec<_> = plan
        .nodes
        .iter()
        .filter_map(|node| crate::inset::clip(&plan, &node))
        .collect();
    assert_eq!(
        clips,
        [([50.0; 4], 15), ([2.0, 10.0, 3.0, 4.0], 2), ([4.0; 4], 0)]
    );
    assert_eq!(report.used["style.clip_path"], 10);
    assert_eq!(report.missing["value.style.clip_path"], 6);
    for host in [AdmissionHost::AppKit, AdmissionHost::AndroidCanvas] {
        let report = DYNAMIC.admit_on(host, &plan, |_, _| {}).unwrap();
        assert_eq!(report.missing["style.clip_path"], 10);
    }
}
