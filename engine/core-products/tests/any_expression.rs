//! A release that links any expression runs an update whose expressions its own plan lacks.
use exact_core_engine::{edits, routes, CoreEngine, HostInputs};
use exact_core_plan::{Links, StyleColumn};
use exact_engine_api::*;
use exact_plan::Plan;
use exact_scene::Snapshot;

struct Line;
impl exact_scene::text::StyledPlatform for Line {
    fn measure(&self, _: &exact_scene::text::Measurement<'_>) -> Metrics {
        Metrics::new(40., 16., 12.)
    }
}

fn host() -> HostInputs {
    HostInputs {
        viewport: Viewport {
            width: 390.,
            height: 844.,
            font: 17.,
        },
        platform: Box::new(Line),
        column: StyleColumn::Ios,
    }
}

fn update() -> Plan {
    let bytes = include_bytes!(concat!(env!("OUT_DIR"), "/any-expression.plan"));
    let plan = Plan::decode(bytes).unwrap();
    assert!(!plan.functions.is_empty() && plan.has_full_dates());
    plan
}

/// The names of the screen, at the start and after each of three presses.
fn screens(mut engine: impl Engine) -> Vec<Vec<String>> {
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let mut screens = Vec::new();
    for press in [false, true, true, true] {
        if press {
            let node = *scene
                .all_reading_order()
                .iter()
                .find(|&&node| scene.role(node) == Some(exact_scene::Role::Button))
                .unwrap();
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
        }
        while let Some(revision) = engine.take_revision().unwrap() {
            let h = revision.header;
            scene.apply(&revision).unwrap();
            let taken = Acknowledgement::new(h.session, h.revision, h.generation);
            assert_eq!(engine.acknowledge(taken), Verdict::Accepted);
        }
        let names = scene.all_reading_order().into_iter();
        screens.push(names.filter_map(|node| scene.name(node)).collect());
    }
    screens
}

macro_rules! product {
    ($links:expr) => {
        product!($links, &update()).map(screens)
    };
    ($links:expr, $plan:expr) => {{
        const LINKS: Links = $links;
        CoreEngine::<
            { LINKS.data.is_some() },
            { edits(&LINKS) },
            { routes(&LINKS) },
            { LINKS.selection() },
        >::product($plan, 7, host(), LINKS)
    }};
}

#[test]
fn an_update_runs_expressions_that_the_release_was_not_built_with() {
    let open = product!(include!(concat!(env!("OUT_DIR"), "/any-expression.any.rs"))).unwrap();
    let dynamic = screens(CoreEngine::new(&update(), 7, host()).unwrap());
    assert_eq!(open, dynamic);
    // The button and its label come first.
    let first = |screen: &Vec<String>| screen[3..5].join(" ");
    let shown: Vec<_> = dynamic.iter().map(first).collect();
    assert_eq!(shown, ["Today Few", "Today Few", "Away Many", "Today Few"]);
}

#[test]
fn seeded_a_release_without_the_setting_refuses_them() {
    let why = product!(include!(concat!(env!("OUT_DIR"), "/any-expression.own.rs"))).unwrap_err();
    // The reader of shared functions is the first that the update misses.
    assert!(format!("{why:?}").contains("functions"), "{why:?}");
}

#[test]
fn seeded_an_instruction_left_out_of_the_open_set_refuses_the_update() {
    const ANY: Links = include!(concat!(env!("OUT_DIR"), "/any-expression.any.rs"));
    let why = product!(Links {
        opcodes: |name| name != "Lt" && exact_core_eval::supports(name),
        ..ANY
    })
    .unwrap_err();
    assert!(format!("{why:?}").contains("opcode.Lt"), "{why:?}");
}

/// An app of one unchanging text has a layout of its own, which fits no other plan.
#[test]
fn seeded_an_app_of_one_text_takes_a_text_that_changes() {
    let bytes = include_bytes!(concat!(env!("OUT_DIR"), "/any-text.plan"));
    let plan = Plan::decode(bytes).unwrap();
    let mut open = product!(
        include!(concat!(env!("OUT_DIR"), "/any-text.any.rs")),
        &plan
    )
    .unwrap();
    open.open("/").unwrap();
    let mut scene = Snapshot::default();
    scene
        .apply(&open.take_revision().unwrap().unwrap())
        .unwrap();
    let node = scene.all_reading_order()[0];
    assert_eq!(scene.name(node), Some("Today".into()));
    let own = product!(
        include!(concat!(env!("OUT_DIR"), "/any-text.own.rs")),
        &plan
    );
    assert!(own.is_err());
}

macro_rules! kinds {
    ($($name:literal)*) => {
        [$(($name, &include_bytes!(concat!(env!("OUT_DIR"), "/any-", $name, ".kind.plan"))[..])),*]
    };
}

/// The core could lay out each of these updates, but the app has no native view for it.
#[test]
fn seeded_a_release_refuses_a_kind_that_its_own_plan_lacks() {
    let refusals = [
        ("none", ""),
        ("field", "node.TextInput"),
        ("date", "prop.type.date"),
        ("switch", "control.switch"),
        ("run", "layout.run"),
        ("padding", "layout.run-padding"),
        ("border", "layout.run-padding"),
        ("every", "layout.run-padding"),
    ];
    let plans = kinds!("none" "field" "date" "switch" "run" "padding" "border" "every");
    for ((name, bytes), (expected, kind)) in plans.into_iter().zip(refusals) {
        assert_eq!(name, expected);
        let plan = Plan::decode(bytes).unwrap();
        let own = product!(
            include!(concat!(env!("OUT_DIR"), "/any-expression.any.rs")),
            &plan
        );
        match own {
            Ok(_) => assert_eq!(kind, "", "{name}"),
            Err(why) => {
                let named = format!("{kind:?}: 1");
                assert!(!kind.is_empty() && why.contains(&named), "{name}: {why:?}");
            }
        }
        // A release takes its own plan, and each update with fewer kinds.
        let every = product!(
            include!(concat!(env!("OUT_DIR"), "/any-every.any.rs")),
            &plan
        );
        assert!(every.is_ok(), "{name}: {:?}", every.err());
    }
}

/// Each update shares its element and attributes with the release, and lacks one native view.
#[test]
fn seeded_a_release_refuses_a_look_that_shares_its_census_keys() {
    let run = |style: &str| format!("text:\n        text \"a\"\n        text \"b\" {style}");
    for (view, kind) in [
        ("input type=\"text\" aria-label=\"Name\"".to_owned(), None),
        (
            "input type=(count > 1 ? \"password\" : \"text\") aria-label=\"Name\"".into(),
            Some("prop.type.password"),
        ),
        (
            "input type=(name.includes(\"@\") ? \"password\" : \"text\") aria-label=\"Name\"".into(),
            Some("prop.type.*"),
        ),
        (
            "input type=\"checkbox\" role=\"switch\" aria-label=\"On\"".into(),
            Some("control.switch"),
        ),
        (
            "input type=\"range\" appearance=\"-exact-stepper\" min=0 max=10 step=1 aria-label=\"Level\"".into(),
            Some("control.stepper"),
        ),
        (
            "textarea aria-label=\"Note\"".into(),
            Some("prop.semanticTag.textarea"),
        ),
        (
            "label:\n        text \"On\"\n        input type=\"checkbox\"".into(),
            Some("prop.semanticTag.label"),
        ),
        (
            "dialog aria-label=\"Ask\":\n        text \"Sure?\"".into(),
            Some("prop.semanticTag.dialog"),
        ),
        (run("padding-right=4"), None),
        (run("background-color=\"green\""), Some("layout.run-pill")),
        (run("border-top-width=1"), Some("layout.run-pill")),
        (run("border-bottom-width=1"), Some("layout.run-pill")),
    ] {
        let source = format!(
            "component App:\n  state count = 1\n  state name = \"\"\n  view:\n    column:\n      {view}\n"
        );
        let update = contract::compile(&source).unwrap_or_else(|why| panic!("{view}: {why}"));
        let opened = product!(
            include!(concat!(env!("OUT_DIR"), "/any-plain.any.rs")),
            &update
        );
        match (opened, kind) {
            (Ok(_), None) => {}
            (Err(why), Some(kind)) => {
                assert!(why.contains(&format!("{{{kind:?}: 1}}")), "{view}: {why}");
            }
            (opened, _) => panic!("{view}: expected {kind:?}, got {:?}", opened.err()),
        }
    }
}
