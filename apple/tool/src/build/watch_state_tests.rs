use super::*;

#[test]
fn an_app_with_its_own_id_embeds_its_watch_app_and_links_the_declared_states() {
    let watch = serde_json::json!({
        "source": "watch.contract", "component": "Workout", "sync": {"state": ["routine"]}
    });
    let link = |action: BuildAction<'_>, json: serde_json::Value| {
        let manifest = contract::Manifest {
            json,
            ..Default::default()
        };
        let mut own = Selected::of(&action);
        let selected = own.select_watch(&action, &manifest);
        let (mut registry, mut sources) = (String::new(), Vec::new());
        own.link_watch_state(&mut registry, &mut sources);
        assert_eq!(own.config.watch_state, sources.len() == 1);
        assert!(!own.config.watch_state || own.is_core());
        selected.map(|()| (own.watch.is_some(), registry))
    };
    let app = serde_json::json!({"id": "dev.exact.workout", "name": "Workout"});
    let synced = serde_json::json!({ "app": app, "watch": watch });
    let path = |core| BuildAction::LinkPath { core, out: None };
    for action in [BuildAction::LinkSimulatorApp, path(true), path(false)] {
        let (embeds, registry) = link(action, synced.clone()).unwrap();
        let sends = r#"PhoneState(app: "dev.exact.workout", names: ["routine"])"#;
        assert!(embeds && registry.contains(sends), "{registry}");
    }
    let alone = serde_json::json!({"watch": {"source": "watch.contract", "component": "Workout"}});
    let without = serde_json::json!({ "app": app });
    for (action, json, embeds) in [
        (BuildAction::Link, synced, false),
        (path(true), alone, true),
        (path(true), without, false),
    ] {
        assert_eq!(link(action, json).unwrap(), (embeds, String::new()));
    }
    let tasks = serde_json::json!([{"id": "refresh"}]);
    let both = serde_json::json!({"app": app, "watch": watch, "background_tasks": tasks});
    assert!(link(path(true), both).is_err());
}
