use super::*;

fn select(view: &str) -> (Vec<PathBuf>, String) {
    let plan = contract::compile(&format!("component App:\n  view:\n    {view}\n")).unwrap();
    let mut sources = Vec::new();
    let hooks = select_opt_in_hosts(
        &plan,
        Path::new("."),
        false,
        false,
        false,
        &mut sources,
        &core_product::Selected::of(&super::super::BuildAction::Link),
    )
    .unwrap();
    let mut links = String::new();
    hooks.emit(&mut links);
    (sources, links)
}

#[test]
fn only_a_progressive_blur_links_its_source() {
    for (material, selected) in [
        (r#""progressive-blur""#, true),
        (r#""thin""#, false),
        (r#""glass""#, false),
    ] {
        let (sources, links) = select(&format!("column backgroundMaterial={material}"));
        let linked = |name: &str| sources.iter().any(|path| path.ends_with(name));
        assert!(linked("glass/GlassHost.swift"), "{material}");
        assert_eq!(
            linked("glass/ProgressiveBlur.swift"),
            selected,
            "{material}"
        );
        assert_eq!(links.contains("ProgressiveBlur."), selected, "{material}");
    }
}

#[test]
fn material_sources_name_no_private_api() {
    for source in [
        include_str!("../../../glass/GlassHost.swift"),
        include_str!("../../../glass/ProgressiveBlur.swift"),
    ] {
        for private in [
            "CAFilter",
            "retliFAC",
            "variableBlur",
            "NSClassFromString",
            "NSSelectorFromString",
            "setValue(",
        ] {
            assert!(!source.contains(private), "{private}");
        }
    }
}

#[test]
fn a_scrolling_material_needs_a_stationary_box() {
    let check = |view: &str| {
        let source = format!(
            r#"component App:
  state on = false
  state choice = "thin"
  action edit(v: string):
    choice = v
  view:
    column height=300 backgroundMaterial="progressive-blur":
      input aria-label="Material" value=choice input=edit
      {view}
"#
        );
        let plan = contract::compile(&source).unwrap();
        crate::admit::admit_ios_plan(&plan, Path::new("."), false)
    };
    for scroller in ["scroll height=80", r#"column height=80 overflow-y="auto""#] {
        for (value, key) in [
            (r#""thin""#, "host.ios.scrolling-material"),
            (r#"(on ? "glass" : "none")"#, "host.ios.scrolling-material"),
            (r#""progressive-blur""#, "host.ios.progressive-blur"),
            ("choice", "host.ios.progressive-blur"),
        ] {
            let refused = check(&format!("{scroller} backgroundMaterial={value}")).unwrap_err();
            assert_eq!(refused.len(), 1, "{refused:?}");
            assert_eq!(refused[0].key.as_deref(), Some(key), "{value}");
            assert!(refused[0].message.contains("backgroundMaterial"));
            assert!(refused[0].guidance.as_ref().unwrap().contains("around"));
        }
        check(&format!(r#"{scroller} backgroundMaterial="none""#)).unwrap();
    }
    check(r#"textarea aria-label="Notes" overflow-y="auto" backgroundMaterial="regular""#).unwrap();
    check(r#"column height=80 overflow="hidden" backgroundMaterial="progressive-blur""#).unwrap();
}
