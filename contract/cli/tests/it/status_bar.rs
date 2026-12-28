//! LLP 1105 D1: `status-bar-style`, `status-bar-animation` and
//! `system-bars-hidden` lower to props, a literal outside their sets is
//! refused, and a bound one follows state.

use crate::exact_runner::Kernel;
use crate::exact_runner::{DataError, DataSource, Event, Runner};
use exact_kernel_style::PropId;
use exact_plan::Value;

struct NoData;

impl DataSource for NoData {
    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(source.into()))
    }
}

#[test]
fn the_status_bar_props_lower_and_follow_state() {
    let src = "component App:\n  state compact = false\n  action flip:\n    compact = !compact\n  view:\n    column testId=\"route\" status-bar-style=\"light-content\" system-bars-hidden=true:\n      button press=flip testId=\"header\" status-bar-style=(compact ? \"dark-content\" : \"auto\") status-bar-animation=\"fade\" system-bars-hidden=compact:\n        text \"Flip\"\n";
    let plan = contract::bake(contract::compile(src).unwrap(), NoData).unwrap();
    let mut r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    let prop = |r: &Runner<NoData>, id: &str, p: PropId| {
        let k = r.kernel();
        k.node_by_key(k.find_by_test_id(id)[0])
            .unwrap()
            .props
            .str(p)
            .map(str::to_string)
    };
    let hidden = |r: &Runner<NoData>, id: &str| {
        let k = r.kernel();
        k.node_by_key(k.find_by_test_id(id)[0])
            .unwrap()
            .props
            .bool(PropId::SystemBarsHidden)
    };
    assert_eq!(hidden(&r, "route"), Some(true));
    assert_eq!(
        hidden(&r, "header"),
        Some(false),
        "`false` is a declaration"
    );
    assert_eq!(
        prop(&r, "route", PropId::StatusBarStyle).as_deref(),
        Some("light-content")
    );
    assert_eq!(
        prop(&r, "header", PropId::StatusBarStyle).as_deref(),
        Some("auto")
    );
    assert_eq!(
        prop(&r, "header", PropId::StatusBarAnimation).as_deref(),
        Some("fade")
    );
    let header = {
        let k = r.kernel();
        k.node_by_key(k.find_by_test_id("header")[0]).unwrap().id
    };
    r.dispatch(header, Event::Press).unwrap();
    assert_eq!(
        prop(&r, "header", PropId::StatusBarStyle).as_deref(),
        Some("dark-content")
    );
    assert_eq!(hidden(&r, "header"), Some(true));
}

#[test]
fn a_literal_outside_the_set_is_refused() {
    for (attr, value) in [
        ("status-bar-style", "dark"),
        ("status-bar-style", "light"),
        ("status-bar-animation", "slide"),
    ] {
        let src = format!("component App\n  view\n    column {attr}=\"{value}\"\n");
        let error = contract::compile(&src).unwrap_err().to_string();
        assert!(
            error.contains("lower-attr-value") || error.contains(attr),
            "{attr}={value}: {error}"
        );
    }
    // A bool's refusal is its type's, not a word list's.
    for value in ["hidden", "yes", "true"] {
        let src = format!("component App\n  view\n    column system-bars-hidden=\"{value}\"\n");
        let error = contract::compile(&src).unwrap_err();
        assert_eq!(error.id, "lower-attr-type", "{value}: {error}");
        assert!(
            error.message.contains("`system-bars-hidden` takes a bool"),
            "{value}: {error}"
        );
    }
    for value in ["light-content", "dark-content", "auto"] {
        contract::compile(&format!(
            "component App\n  view\n    column status-bar-style=\"{value}\"\n"
        ))
        .unwrap();
    }
}

#[test]
fn only_ios_accepts_distinct_physical_gesture_edges() {
    let source = |edges: &str| {
        format!("component App:\n  view:\n    column -exact-defer-system-gestures=\"{edges}\"\n")
    };
    for edges in ["bottom", "none", "top right bottom left"] {
        contract::compile(&source(edges)).unwrap();
    }
    for edges in ["", "start", "left left", "none bottom"] {
        let error = contract::compile(&source(edges)).unwrap_err().to_string();
        assert!(error.contains("-exact-defer-system-gestures"), "{error}");
    }
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, &source("bottom")).unwrap();
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        if host == "ios" {
            built.unwrap();
            saved.unwrap();
        } else {
            let refusal = &built.unwrap_err()[0];
            assert_eq!(refusal.span.line, 3);
            assert!(
                refusal
                    .message
                    .contains("Remove `-exact-defer-system-gestures`"),
                "{host}: {refusal:?}"
            );
            assert_eq!(saved.unwrap_err()[0].message, refusal.message);
        }
    }
}

#[test]
fn gesture_edges_distinguish_omission_from_an_explicit_empty_set() {
    let source = r#"component App:
  view:
    column testId="page" -exact-defer-system-gestures="left bottom":
      column testId="reset" -exact-defer-system-gestures="none"
      column testId="plain" status-bar-style="auto"
"#;
    let plan = contract::bake(contract::compile(source).unwrap(), NoData).unwrap();
    let runner = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    let kernel = runner.kernel();
    for (id, edges) in [("page", Some(6)), ("reset", Some(0)), ("plain", None)] {
        let node = kernel.node_by_key(kernel.find_by_test_id(id)[0]).unwrap();
        let mask = node
            .props
            .get(PropId::DeferredGestureEdges)
            .and_then(|v| v.as_int());
        assert_eq!(mask, edges, "{id}");
    }
}
