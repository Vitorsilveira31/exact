//! What a route may say in `::view-transition-new` and `::view-transition-old` (LLP 1013 D1, D2).
use exact_core_plan::page_motion::{has_page_motion, texts};

const FADES: &str = "style Fades:
  ::view-transition-new:
    animation=\"fade-in 180ms ease-out both\"
  ::view-transition-old:
    animation=\"fade-out 150ms ease-in both\"
";

/// An app whose routes have the attributes `route`, with `more` in each of them.
fn app(route: &str, more: &str) -> String {
    format!(
        "routes nav:
  home \"/\":
    more \"/more\"
keyframes fade-in:
  from opacity=0
keyframes fade-out:
  to opacity=0
{FADES}component App:
  state calm = false
  state says = \"none\"
  action change:
    calm = true
    says = \"fade-in 1s\"
  view:
    main navigationKey=`${{top(nav).id}}` navigationBack=\"back\":
      for e in stack(nav) key=e.id:
        column navigationKey=`${{e.id}}` {route}:
          button \"Go\" press=change
{more}"
    )
}

#[test]
fn a_route_keeps_what_it_says_under_its_two_keys() {
    let plan = contract::compile(&app("class=Fades", "")).unwrap();
    assert!(has_page_motion(&plan));
    let both = ["fade-in 180ms ease-out both", "fade-out 150ms ease-in both"];
    let says = texts(&plan);
    assert!(
        both.iter().all(|text| says.iter().any(|t| t == text)),
        "{says:?}"
    );
    assert!(!has_page_motion(&contract::compile(&app("", "")).unwrap()));
}

/// Keyframes that a page cannot play.
const OTHERS: &str = "keyframes paint:
  from color=\"#ff0000\"
keyframes lean:
  from transform=\"skewX(10deg) translate(4px, 0)\"
";

/// Each refusal names what is wrong and what to write.
#[test]
fn the_check_refuses_what_a_page_cannot_do() {
    // The block stands in the route, before what is in it.
    let block = |value: &str| {
        let button = "          button \"Go\"";
        let part = format!("          ::view-transition-new:\n            {value}\n{button}");
        format!("{OTHERS}{}", app("", "").replace(button, &part))
    };
    for (source, id, words) in [
        (
            block("opacity=0"),
            "lower-unknown-attr",
            "takes `animation` alone",
        ),
        (
            block("animation=\"gone 1s\""),
            "lower-animation-name",
            "no `keyframes gone`",
        ),
        (
            block("animation=\"paint 1s\""),
            "lower-attr-value",
            "sets `color`",
        ),
        (
            block("animation=\"lean 1s\""),
            "lower-attr-value",
            "sets `transform`",
        ),
        (block("animation=\"\""), "lower-attr-value", "write `none`"),
        (
            block("animation=\"NONE\""),
            "lower-attr-value",
            "write `none`",
        ),
        (
            block("animation=\"none, none\""),
            "lower-attr-value",
            "write `none`",
        ),
        (
            block("animation=\"fade-in 1s infinite\""),
            "lower-attr-value",
            "Remove `infinite`",
        ),
        (
            block("animation=says"),
            "lower-attr-value",
            "choice between literals",
        ),
        (
            app("class=Fades navigationPresentation=\"modal\"", ""),
            "lower-attr-tag",
            "present it `fullscreen`",
        ),
        (
            app("class=Fades navigationSource=\"photo\"", ""),
            "lower-attr-tag",
            "Keep one of the two",
        ),
        (
            app("", "          text \"Hi\" class=Fades\n"),
            "lower-attr-tag",
            "`navigationKey`",
        ),
    ] {
        let error = contract::compile(&source).expect_err(&source);
        assert_eq!(error.id, id, "{error}\n{source}");
        assert!(error.message.contains(words), "{error}");
    }
    for value in ["\"none\"", "(calm ? \"none\" : \"fade-in 1s\")"] {
        contract::compile(&block(&format!("animation={value}"))).unwrap();
    }
    contract::compile(&app(
        "class=Fades navigationPresentation=\"fullscreen\"",
        "",
    ))
    .unwrap();
}

/// A saved plan is refused as its source is.
#[test]
fn only_ios_refuses_the_blocks() {
    let path = std::path::Path::new("app.contract");
    let source = app("class=Fades", "");
    let (plan, map) = contract::compile_path_source_mapped(path, &source).unwrap();
    let saved = exact_plan::Plan::decode(&plan.encode()).unwrap();
    for target in ["web", "ios", "android", "macos", "linux", "windows"] {
        for map in [Some(&map), None] {
            let told = contract::check_plan_target(&saved, target, map, path);
            let told = told.err().unwrap_or_default();
            let refused = told
                .iter()
                .any(|e| e.message.contains("page.platform == \"ios\""));
            assert_eq!(refused, target == "ios", "{target}: {told:?}");
            assert_eq!(told.len(), usize::from(refused), "{target}: {told:?}");
        }
    }
}
