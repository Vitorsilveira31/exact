//! Checkboxes and switches.

use super::*;

#[test]
fn checkbox_native_and_controlled_event_paths_publish() {
    for event in ["input", "change", "multiple"] {
        for accepted in [false, true] {
            let source = include_str!("../fixtures/native-checkbox.contract")
                .replace(
                    "input=keep",
                    match event {
                        "input" => "input=keep",
                        "change" => "change=keep",
                        _ => "input=keep change=keep",
                    },
                )
                .replace(
                    "checked = false\n  action toggle",
                    if accepted {
                        "checked = value\n  action toggle"
                    } else {
                        "checked = false\n  action toggle"
                    },
                );
            for dev in [false, true] {
                publish(&format!("checkbox-{event}-{accepted}-{dev}"), &source, dev);
            }
        }
    }
}

#[test]
fn checkbox_semantics_from_the_copied_runner() {
    use exact_kernel_style::PropId;
    use serde_json::json;
    for name in ["checkbox", "switch"] {
        for accepted in [false, true] {
            let source = include_str!("../fixtures/native-checkbox.contract").replace(
                "checked = false\n  action toggle",
                if accepted {
                    "checked = value\n  action toggle"
                } else {
                    "checked = false\n  action toggle"
                },
            );
            let source = if name == "switch" {
                source.replace("type=\"checkbox\"", "type=\"checkbox\" role=\"switch\"")
            } else {
                source
            };
            let plan = contract::compile(&source).unwrap();
            let mut runner =
                core_engine::TestRunner::boot(plan, (), Default::default(), "/").unwrap();
            let id = runner
                .kernel()
                .node_by_key(runner.kernel().find_first_by_test_id("check").unwrap())
                .unwrap()
                .id;
            let mut expected = vec![];
            for event in [None, Some(true), Some(false)] {
                if let Some(value) = event {
                    runner
                        .dispatch(id, core_engine::TestEvent::Input(value.into()))
                        .unwrap();
                }
                let snap = runner.scene();
                let core_id = runner.core_node(id);
                expected.push(json!({"role":format!("{:?}",snap.role(core_id).unwrap()).to_lowercase(),"name":snap.name(core_id).unwrap(),"checked":runner.kernel().node(id).unwrap().props.bool(PropId::Checked).unwrap().to_string()}));
            }
            if let Some(dest) = std::env::var_os("EXACT_NATIVE_CONTROLS") {
                fs::create_dir_all(&dest).unwrap();
                fs::write(
                    Path::new(&dest).join(format!("{name}-runner-{accepted}.json")),
                    serde_json::to_string(&expected).unwrap(),
                )
                .unwrap();
            }
        }
    }
}
#[test]
fn checkbox_static_uses_the_native_checked_property() {
    let html = publish(
        "checkbox-static",
        "component App\n  view\n    input type=\"checkbox\" checked=true aria-label=\"Check\" testId=\"check\"\n",
        false,
    );
    assert!(html.contains("type=\"checkbox\""));
    assert!(!html.contains("<script"));
    assert!(html.contains(" checked"));
}
#[test]
fn checkbox_retained_workloads_publish() {
    for n in [8, 64] {
        let source=include_str!("../fixtures/native-checkbox.contract").replace("      text `${checked}` testId=\"accepted\"",&format!("      text `${{checked}}` testId=\"accepted\"\n      column\n        for i in range({n}) key=i\n          text \"Retained\" testId=\"retained\""));
        publish(&format!("checkbox-{n}"), &source, true);
        publish(
            &format!("switch-{n}"),
            &source.replace("type=\"checkbox\"", "type=\"checkbox\" role=\"switch\""),
            true,
        );
        publish(
            &format!("checkbox-multiple-{n}"),
            &source.replace("input=keep", "input=keep change=keep"),
            true,
        );
    }
}

#[test]
fn switch_native_checked_paths_publish() {
    for accepted in [false, true] {
        let source = include_str!("../fixtures/native-checkbox.contract")
            .replace("type=\"checkbox\"", "type=\"checkbox\" role=\"switch\"")
            .replace(
                "checked = false\n  action toggle",
                if accepted {
                    "checked = value\n  action toggle"
                } else {
                    "checked = false\n  action toggle"
                },
            );
        for event in ["input", "change", "multiple"] {
            let source = source.replace(
                "input=keep",
                match event {
                    "input" => "input=keep",
                    "change" => "change=keep",
                    _ => "input=keep change=keep",
                },
            );
            for dev in [false, true] {
                publish(&format!("switch-{event}-{accepted}-{dev}"), &source, dev);
            }
        }
    }
}

#[test]
fn switch_static_keeps_native_keyboard_and_semantics() {
    let html = publish(
        "switch-static",
        "component App\n  view\n    input type=\"checkbox\" role=\"switch\" checked=true aria-label=\"Check\" testId=\"check\"\n",
        false,
    );
    assert!(html.contains("type=\"checkbox\""));
    assert!(html.contains("role=\"switch\""));
    assert!(!html.contains("<script"));
}

#[test]
fn switch_adds_no_helper_bytes_to_checked_projection() {
    let source = include_str!("../fixtures/native-checkbox.contract");
    let checkbox = publish("checkbox-shared", source, false);
    let switch = publish(
        "switch-shared",
        &source.replace("type=\"checkbox\"", "type=\"checkbox\" role=\"switch\""),
        false,
    );
    let helper = |html: &str| {
        html.split_once("<script>(()=>{")
            .unwrap()
            .1
            .split_once("const r=")
            .unwrap()
            .0
            .to_string()
    };
    assert_eq!(helper(&checkbox), helper(&switch));
    println!("SWITCH_ADDITIONAL_HELPER=0/0");
}
