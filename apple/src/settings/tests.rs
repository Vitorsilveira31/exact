use super::*;

struct Cleanup(CFString);

#[test]
fn app_intent_logs_pages_only_for_a_current_book_and_survives_relaunch() {
    use crate::core_product::ToolStatus;
    use exact_engine_api::Engine as _;
    let mut plan = contract::compile(
        r#"type Row = { id: string, title: string }
component Shelf:
  state ids: string[] = ["seed-3", "seed-2"] persist
  state pages: number[] = [0, 120] persist
  derive bookRows = ids.map(id => Row(id=id, title=id))
  tool logPages writes idempotent closed "Set the page you're on in a book." = logPages
  action logPages(id: string, page: number):
    pages = ids.map((key, i) => key == id ? page : (pages.at(i) ?? 0))
  action remove:
    ids = ["seed-3"]
  view:
    button press=remove:
      text `${pages.at(0) ?? 0} ${pages.at(1) ?? 0}`
"#,
    )
    .unwrap();
    plan.app_id = format!("test.settings.shelf.{}", std::process::id());
    let tool = plan.tools.pop().unwrap();
    let store = || Preferences {
        bundle: String::new(),
    };
    let _cleanup: Vec<_> = plan
        .slots
        .iter()
        .enumerate()
        .filter(|(_, s)| s.persist)
        .map(|(i, _)| Cleanup(store().key(&plan, SlotsId(i as u32)).unwrap()))
        .collect();
    let launch = || {
        let mut session = crate::Session::boot::<false>(
            &plan.encode(),
            1,
            390.,
            700.,
            17.,
            Box::new(crate::tests::Measured),
        )
        .unwrap();
        let loaded = session.engine().unwrap();
        loaded.engine.set_root_settings(Arc::new(store()));
        loaded.open("/").unwrap();
        session
    };
    let invoke = |session: &mut crate::Session, bytes: &[u8]| unsafe {
        crate::core_product::exact_session_tool(
            session,
            tool.action.0,
            u32::MAX,
            u32::MAX,
            bytes.as_ptr(),
            bytes.len(),
            &mut 0.,
            &mut false,
        )
    };
    let input = |id: &str, page: i64| {
        let mut bytes = vec![b'e'];
        for text in ["bookRows", id] {
            bytes.extend_from_slice(&(text.len() as u64).to_le_bytes());
            bytes.extend_from_slice(text.as_bytes());
        }
        bytes.push(b'i');
        bytes.extend_from_slice(&page.to_le_bytes());
        bytes
    };
    let read =
        |session: &mut crate::Session| crate::tests::drawn(&crate::tests::presented(session));
    let mut session = launch();
    assert_eq!(read(&mut session), "0 120");
    let good = input("seed-2", 130);
    let entity = &good[..good.len() - 9];
    let mut malformed = good.clone();
    malformed[entity.len() - 1] = 0xff;
    assert_eq!(
        invoke(&mut session, &input("removed", 140)),
        ToolStatus::MissingEntity
    );
    for invalid in [
        input("seed-2", i64::MAX),
        malformed,
        [entity, b"n", &f64::NAN.to_le_bytes()].concat(),
        [entity, b"n", &f64::INFINITY.to_le_bytes()].concat(),
        [entity, b"s", &0u64.to_le_bytes()].concat(),
        entity.to_vec(),
        good[..good.len() - 1].to_vec(),
        [good.clone(), good.clone()].concat(),
    ] {
        assert_eq!(invoke(&mut session, &invalid), ToolStatus::Invalid);
    }
    assert!(session.take().is_none());
    assert_eq!(read(&mut launch()), "0 120");
    assert_eq!(
        invoke(&mut session, &good),
        ToolStatus::Accepted,
        "{}",
        session.error
    );
    assert_eq!(read(&mut session), "0 130");
    drop(session);
    let mut reopened = launch();
    let frame = crate::tests::presented(&mut reopened);
    assert_eq!(crate::tests::drawn(&frame), "0 130");
    let node = frame
        .nodes
        .iter()
        .find(|row| row.flags & exact_scene::flag::PRESSABLE != 0)
        .unwrap()
        .node;
    assert!(reopened.post(crate::Event::Press { node }));
    assert_eq!(invoke(&mut reopened, &good), ToolStatus::MissingEntity);
}

impl Drop for Cleanup {
    fn drop(&mut self) {
        // SAFETY: A null value removes this test's process-specific preference.
        unsafe {
            CFPreferencesSetAppValue(
                self.0.as_concrete_TypeRef(),
                std::ptr::null(),
                kCFPreferencesCurrentApplication,
            );
        }
    }
}

#[test]
fn a_kept_record_returns_only_under_the_same_fields() {
    let open = |fields: &str| {
        let mut plan = contract::compile(&format!(
            "type Game = {{ {fields} }}\ncomponent App\n  state last: option<Game> = none persist\n  view\n    text \"a\"\n"
        ))
        .unwrap();
        plan.app_id = format!("test.settings.record.{}", std::process::id());
        plan
    };
    let (plan, id) = (open("title: string, by: string"), SlotsId(0));
    let store = Preferences {
        bundle: plan.app_id.clone(),
    };
    let _key = Cleanup(store.key(&plan, id).unwrap());
    let game = Value::Record(vec![Value::str("t"), Value::str("b")].into());
    let value = Value::Option(Some(game.into()));
    store.save(&plan, id, &value);
    assert_eq!(store.load(&plan, id), Some(value));
    assert_eq!(store.load(&open("by: string, title: string"), id), None);
    // A component that edits the state through a binding reads the same record.
    let mut bound = contract::compile(
        "type Game = { title: string, by: string }\ncomponent App\n  state last: option<Game> = none persist\n  view\n    Edit(bind=last)\ncomponent Edit(shown: option<Game>, setShown: action(option<Game>)):\n  bind shown = setShown\n  view:\n    button \"Clear\" press=setShown(none)\n",
    )
    .unwrap();
    bound.app_id = plan.app_id.clone();
    assert_eq!(store.load(&bound, id), store.load(&plan, id));
    assert!(store.load(&bound, id).is_some());
}

#[test]
fn a_sheet_edits_the_preference_saved_by_the_original_root_control() {
    let store = Preferences {
        bundle: "app.example".into(),
    };
    let app = format!("test.settings.{}", std::process::id());
    let compile = |source| {
        let mut plan = contract::compile(source).unwrap();
        plan.app_id = app.clone();
        let slot = plan.slots.iter().position(|s| s.persist).unwrap();
        (plan, SlotsId(slot as u32))
    };
    let (old, root) = compile(include_str!(
        "../../../engine/core-plan/tests/fixtures/readings-root.contract"
    ));
    let (updated, bound) = compile(include_str!(
        "../../../engine/core-plan/tests/fixtures/readings.contract"
    ));
    let key = Cleanup(store.key(&old, root).unwrap());
    assert_eq!(
        store.key(&updated, bound).unwrap().to_string(),
        key.0.to_string()
    );
    store.save(&old, root, &Value::Bool(true));
    assert_eq!(store.load(&updated, bound), Some(Value::Bool(true)));
    store.save(&updated, bound, &Value::Bool(false));
    assert_eq!(store.load(&old, root), Some(Value::Bool(false)));
}

#[test]
fn settings_read_only_the_current_app_and_keep_the_last_bounded_value() {
    let mut plan = contract::compile(
        "component App\n  state items: string[2] = [] persist\n  view\n    text `${items.length}`\n",
    )
    .unwrap();
    let id = SlotsId(0);
    let store = Preferences {
        bundle: "app.example".into(),
    };
    plan.app_id = store.bundle.clone();
    assert_eq!(
        store.key(&plan, id).unwrap().to_string(),
        "exact.state.items"
    );
    plan.app_id.clear();
    assert!(store.key(&plan, id).is_none());
    plan.app_id = format!("test.settings.{}", std::process::id());
    let key = Cleanup(store.key(&plan, id).unwrap());
    let value = Value::List(vec![Value::str("🌱"), Value::str("day")].into());
    store.save(&plan, id, &value);
    assert_eq!(store.load(&plan, id).as_ref(), Some(&value));
    let oversized = Value::List(vec![Value::str(&"ø".repeat(PERSIST_LIMIT))].into());
    store.save(&plan, id, &oversized);
    assert_eq!(store.load(&plan, id).as_ref(), Some(&value));
    let wrong = CFString::new("false");
    // SAFETY: Both CFStrings are live for this call.
    unsafe {
        CFPreferencesSetAppValue(
            key.0.as_concrete_TypeRef(),
            wrong.as_CFTypeRef(),
            kCFPreferencesCurrentApplication,
        );
    }
    assert_eq!(store.load(&plan, id), None);
    store.save(&plan, id, &value);
    plan.app_id.push_str(".other");
    assert_eq!(store.load(&plan, id), None);
}

#[test]
fn a_chosen_language_draws_the_first_frame_of_the_next_launch() {
    use exact_engine_api::{Engine as _, Event};
    let app = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../semantics/corpus/localized/texts.contract");
    let source = "component App:\n  action french:\n    setLocale(\"fr-CA\")\n  view:\n    button t(\"plain\") press=french\n";
    let mut plan = contract::compile_path_source(&app, source).unwrap();
    plan.app_id = format!("test.settings.language.{}", std::process::id());
    let store = || Preferences {
        bundle: plan.app_id.clone(),
    };
    let _key = Cleanup(store().key(&plan, plan.locale.unwrap()).unwrap());
    let launch = || {
        let platform = Box::new(crate::tests::Measured);
        let bytes = plan.encode();
        let session = crate::Session::boot::<false>(&bytes, 1, 390., 700., 17., platform);
        let mut session = session.unwrap();
        let loaded = session.engine().unwrap();
        loaded.engine.set_root_settings(Arc::new(store()));
        loaded.open("/").unwrap();
        session
    };
    let text = |session: &mut crate::Session| {
        let frame = crate::tests::presented(session);
        let mut rows = frame.nodes.iter();
        let pressable = rows.find(|row| row.flags & exact_scene::flag::PRESSABLE != 0);
        let text = crate::tests::drawn(&frame);
        (text, pressable.map(|row| row.node))
    };
    let mut first = launch();
    let (shown, node) = text(&mut first);
    assert_eq!(shown, "No placeholders");
    let node = node.unwrap();
    assert!(first.post(Event::Press { node }));
    assert!(first.run(), "{}", first.error);
    assert_eq!(text(&mut first).0, "Sans paramètres");
    assert_eq!(text(&mut launch()).0, "Sans paramètres");
}
