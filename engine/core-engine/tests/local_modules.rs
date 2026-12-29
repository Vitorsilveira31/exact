#![cfg(all(exact_native, feature = "app-modules"))]
//! Exercise app-owned provider calls and typed view events through a published plan.

use exact_core_engine::{Capability, CoreEngine, HostInputs};
use exact_core_plan::StyleColumn;
use exact_engine_api::{
    Answered, Calls, Deadlines, Engine, Event, Measurement, Metrics, Question, Reply,
    StyledPlatform, Verdict, DEFAULT_VIEWPORT,
};
use exact_plan::{Plan, Value};
use exact_scene::{Acknowledgement, NativeEvent, NativeViewData, Snapshot, Target};
use std::fs;

mod restart;
mod shared_reads;

struct Fixed;
impl StyledPlatform for Fixed {
    fn measure(&self, _: &Measurement<'_>) -> Metrics {
        Metrics::new(32., 20., 15.)
    }
}

fn boot() -> (Plan, CoreEngine, Snapshot) {
    boot_with_dimensions("width=200 height=100")
}

fn boot_with_dimensions(dimensions: &str) -> (Plan, CoreEngine, Snapshot) {
    boot_with_source(&r#"use read as sample, mark, Sample, meter-view as app-meter from "local/meter"

component App:
  mutation result as shape string
  state status = ""
  action start:
    send result = sample(value="first", count=2)
  action both:
    send result = sample(value="first", count=2)
    mark()
    mark()
  action clear:
    status = "empty"
  action accept(item: Sample):
    status = item.code
  view:
    column:
      app-meter id="mounted" testId="meter" status=status changed=accept cleared=clear width=200 height=100
      button "Both" testId="both" press=both
      button "Start" testId="start" press=start
"#.replace("width=200 height=100", dimensions))
}

fn boot_with_source(contract: &str) -> (Plan, CoreEngine, Snapshot) {
    let plan = module_plan(contract);
    let (engine, snapshot) = boot_plan(&plan);
    (plan, engine, snapshot)
}

fn module_plan(contract: &str) -> Plan {
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let module = root.join("modules/meter");
    fs::create_dir_all(module.join("web")).unwrap();
    fs::write(
        module.join("web/index.mjs"),
        "export function read() { return '' }",
    )
    .unwrap();
    fs::write(
        root.join("app.json"),
        r#"{"app":{"id":"sample.meter","name":"Meter"},"packages":["local/meter"]}"#,
    )
    .unwrap();
    fs::write(
        module.join("module.contract"),
        r#"type Packet = { seq: int, hex: string }
type Sample = {
  code: string,
}
module:
  async read(value: string, count: number) -> string
  async mark() -> unit
  read searchCards(deckID: string, query: string, offset: number) -> Sample
  stream observeDeck(deckID: string, search: string, sort: option<string>): Sample latest-value
  stream tally(poll: string): number lossless(2)
  stream packets: Packet lossless(32)
  view meter-view:
    prop paused: boolean = false
    prop status: string
    event changed(sample: Sample)
    event cleared()
    command flash(times: number) once
"#,
    )
    .unwrap();
    let source = root.join("app.contract");
    fs::write(&source, contract).unwrap();
    let plan = contract::compile_path(&source).unwrap();
    Plan::decode(&plan.encode()).unwrap()
}

fn boot_plan(plan: &Plan) -> (CoreEngine, Snapshot) {
    boot_window(plan, 1)
}

fn boot_window(plan: &Plan, session: u64) -> (CoreEngine, Snapshot) {
    let mut engine = CoreEngine::new(
        plan,
        session,
        HostInputs {
            viewport: DEFAULT_VIEWPORT,
            platform: Box::new(Fixed),
            column: StyleColumn::Web,
        },
    )
    .unwrap();
    engine.open("/").unwrap();
    let mut snapshot = Snapshot::default();
    present(&mut engine, &mut snapshot);
    (engine, snapshot)
}

fn present(engine: &mut CoreEngine, snapshot: &mut Snapshot) {
    let revision = engine.take_revision().unwrap().expect("scene changed");
    snapshot.apply(&revision).unwrap();
    let h = revision.header;
    assert_eq!(
        engine.acknowledge(Acknowledgement::new(h.session, h.revision, h.generation)),
        Verdict::Accepted
    );
}

fn find(engine: &mut CoreEngine, id: &str) -> u32 {
    let Ok(Answered::Node(Some(node))) = engine.sync(Question::Find { test_id: id.into() }) else {
        panic!("no node with testId={id}");
    };
    node
}

#[test]
fn native_measurements_follow_only_the_live_mounted_revision() {
    let (_, mut engine, mut scene) = boot_with_dimensions("width=90");
    let node = find(&mut engine, "meter");
    let rev = scene.header.revision;
    let generation = scene.item(node).unwrap().node.generation;
    let live = Target::new(rev, node, generation);
    let button = find(&mut engine, "start");
    for stale in [
        Target::new(rev, button, scene.item(button).unwrap().node.generation),
        Target::new(rev, node, generation + 1),
        Target::new(rev + 1, node, generation),
    ] {
        assert_eq!(
            engine.set_native_intrinsic(stale, (90., 30.), None),
            Verdict::Dropped
        );
    }
    assert_eq!(
        engine.set_native_intrinsic(live, (0., f32::NAN), None),
        Verdict::AppRefused
    );
    assert_eq!(
        engine.set_native_intrinsic(live, (90., 30.), None),
        Verdict::Accepted
    );
    present(&mut engine, &mut scene);
    assert_eq!(scene.item(node).unwrap().node.height, 30.);
    assert_eq!(
        engine.set_native_intrinsic(live, (90., 60.), None),
        Verdict::Dropped
    );
    let next = Target::new(scene.header.revision, node, generation);
    assert_eq!(
        engine.set_native_intrinsic(next, (90., 60.), None),
        Verdict::Accepted
    );
    present(&mut engine, &mut scene);
    assert_eq!(scene.item(node).unwrap().node.height, 60.);
}

#[test]
fn a_native_baseline_moves_the_text_beside_it_and_belongs_to_its_size() {
    let source = r#"use meter-view as app-meter from "local/meter"

component App:
  view:
    row align-items="baseline":
      app-meter testId="meter" status=""
      text "suffix" testId="suffix"
"#;
    let (_, mut engine, mut scene) = boot_with_source(source);
    let [node, suffix] = ["meter", "suffix"].map(|id| find(&mut engine, id));
    let target = |scene: &Snapshot| {
        let generation = scene.item(node).unwrap().node.generation;
        Target::new(scene.header.revision, node, generation)
    };
    let size = (64., 48.);
    // The text's own baseline is 15 below its top.
    for (baseline, top) in [(25.5, 10.5), (30.25, 15.25)] {
        let live = target(&scene);
        assert_eq!(
            engine.set_native_intrinsic(live, size, Some(baseline)),
            Verdict::Accepted
        );
        present(&mut engine, &mut scene);
        assert_eq!(scene.item(suffix).unwrap().node.y, top);
        assert_eq!(scene.item(node).unwrap().node.height, 48.);
        assert_eq!(
            engine.set_native_intrinsic(live, size, Some(20.)),
            Verdict::Dropped,
            "a report for the revision before"
        );
    }
    for outside in [-0.5, 48.5, f32::NAN, f32::INFINITY] {
        assert_eq!(
            engine.set_native_intrinsic(target(&scene), size, Some(outside)),
            Verdict::AppRefused,
            "{outside}"
        );
    }
    assert_eq!(
        engine.set_native_intrinsic(target(&scene), size, None),
        Verdict::Accepted
    );
    present(&mut engine, &mut scene);
    assert_eq!(scene.item(suffix).unwrap().node.y, 33.);
}

#[test]
fn local_call_carries_its_qualified_identity_and_one_options_record() {
    let (plan, mut engine, _) = boot();
    let node = find(&mut engine, "start");
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    let [call] = engine
        .take_calls()
        .try_into()
        .ok()
        .expect("one provider call");
    let row = plan.module_named(&call.source).unwrap();
    assert_eq!(plan.str(row.package), "local/meter");
    assert_eq!(plan.str(row.declared), "read");
    assert_eq!(
        Value::from_bytes(&call.args).unwrap(),
        Value::list(vec![Value::record(vec![
            Value::Number(2.),
            Value::str("first")
        ])])
    );
    let reply = Reply::Called(Ok(Value::str("accepted").to_bytes()));
    assert_eq!(engine.deliver(&call.capability, reply), Verdict::Accepted);
    assert!(engine.take_calls().is_empty());
}

#[test]
fn folder_outline_keeps_the_expanded_child() {
    let app =
        std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../apps/apple-list/outline");
    let entry = app.join("app.contract");
    let contract::PortCompiled::Ordinary(plan, _) =
        contract::compile_path_ported_for_target(&entry, "ios").unwrap()
    else {
        panic!()
    };
    let (mut engine, mut scene) = boot_plan(&plan);
    let node = scene
        .tables()
        .items
        .iter()
        .map(|item| item.node.node)
        .find(|&node| scene.row::<NativeViewData>(node).is_some())
        .unwrap();
    for (id, expanded) in [
        ("a", r#"["a"]"#),
        ("b", r#"["a","b"]"#),
        ("a", r#"["b"]"#),
        ("a", r#"["b","a"]"#),
    ] {
        let target = Target::new(
            scene.header.revision,
            node,
            scene.item(node).unwrap().node.generation,
        );
        let event = Event::Native {
            target,
            kind: NativeEvent::Message,
            request: 0,
            value: serde_json::json!({"exact:event":"toggled", "args":[id]}).to_string(),
        };
        assert_eq!(engine.post(event), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        present(&mut engine, &mut scene);
        let (_, data) = scene.row::<NativeViewData>(node).unwrap();
        let props: serde_json::Value =
            serde_json::from_str(data.split_once('\0').unwrap().1).unwrap();
        assert_eq!(props["expanded"], expanded);
    }
}

#[test]
fn local_event_decodes_a_record_and_updates_only_the_mounted_view() {
    let (_, mut engine, mut snapshot) = boot();
    let node = find(&mut engine, "meter");
    let (_, payload) = snapshot.row::<NativeViewData>(node).unwrap();
    assert_eq!(
        payload,
        "local-s5-meter-meter-view\0{\"@exact:id\":\"mounted\",\"paused\":\"false\",\"status\":\"\"}"
    );
    let target = Target::new(
        snapshot.header.revision,
        node,
        snapshot.item(node).unwrap().node.generation,
    );
    assert_eq!(
        engine.post(Event::Native {
            target,
            kind: NativeEvent::Message,
            request: 0,
            value: r#"{"exact:event":"changed","args":[{"code":"decoded"}]}"#.into(),
        }),
        Verdict::Queued
    );
    assert_eq!(engine.run(), Verdict::Accepted);
    present(&mut engine, &mut snapshot);
    let (_, payload) = snapshot.row::<NativeViewData>(node).unwrap();
    assert_eq!(
        payload,
        "local-s5-meter-meter-view\0{\"@exact:id\":\"mounted\",\"paused\":\"false\",\"status\":\"decoded\"}"
    );
    let revision = snapshot.header.revision;
    let generation = snapshot.item(node).unwrap().node.generation;
    for (gen, payload, expected, why) in [
        (
            generation,
            r#"{"exact:event":"changed","args":[{"code":3}]}"#,
            Verdict::CommitRefused,
            Some("event changed does not match its declaration"),
        ),
        (
            generation,
            r#"{"exact:event":"changed","args":[]}"#,
            Verdict::CommitRefused,
            Some("event changed does not match its declaration"),
        ),
        // The app need not listen to every event of a view.
        (
            generation,
            r#"{"exact:event":"unheard","args":[]}"#,
            Verdict::Accepted,
            None,
        ),
        (
            generation + 1,
            r#"{"exact:event":"cleared","args":[]}"#,
            Verdict::Dropped,
            None,
        ),
    ] {
        assert_eq!(
            engine.post(Event::Native {
                target: Target::new(revision, node, gen),
                kind: NativeEvent::Message,
                request: 0,
                value: payload.into()
            }),
            Verdict::Queued
        );
        assert_eq!(engine.run(), expected, "{payload}");
        assert_eq!(engine.view_event_refusal(), why, "{payload}");
        assert!(engine.take_revision().unwrap().is_none());
        assert!(engine.take_calls().is_empty());
    }
    assert_eq!(
        engine.post(Event::Native {
            target: Target::new(revision, node, generation),
            kind: NativeEvent::Message,
            request: 0,
            value: r#"{"exact:event":"cleared","args":[]}"#.into()
        }),
        Verdict::Queued
    );
    assert_eq!(engine.run(), Verdict::Accepted);
    present(&mut engine, &mut snapshot);
    let (_, payload) = snapshot.row::<NativeViewData>(node).unwrap();
    assert!(payload.contains(r#""status":"empty""#));
}

#[test]
fn typed_view_events_bind_the_mounted_child_and_its_current_props() {
    let (_, mut engine, mut scene) = boot_with_source(
        r#"use Sample, meter-view from "local/meter"
component App:
  state prefix = "before"
  action rename:
    prefix = "after"
  view:
    column:
      Meter(name="first", prefix="other")
      Meter(name="second", prefix=prefix)
      button prefix testId="rename" press=rename
component Meter(name: string, prefix: string):
  state status = "ready"
  action accept(item: Sample):
    status = prefix + item.code
  action clear:
    status = "cleared"
  action raw(text: string):
    status = text
  view:
    meter-view(testId=name, status=status, message=raw, cleared=clear, changed=accept, width=100, height=50)
"#,
    );
    let first = find(&mut engine, "first");
    let second = find(&mut engine, "second");
    let node = find(&mut engine, "rename");
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    present(&mut engine, &mut scene);
    for (value, status) in [
        (
            r#"{"exact:event":"changed","args":[{"code":"!"}]}"#,
            "after!",
        ),
        (r#"{"exact:event":"cleared","args":[]}"#, "cleared"),
        ("plain message", "plain message"),
    ] {
        let target = Target::new(
            scene.header.revision,
            second,
            scene.item(second).unwrap().node.generation,
        );
        assert_eq!(
            engine.post(Event::Native {
                target,
                kind: NativeEvent::Message,
                request: 0,
                value: value.into(),
            }),
            Verdict::Queued
        );
        assert_eq!(engine.run(), Verdict::Accepted);
        present(&mut engine, &mut scene);
        for (node, expected) in [(first, "ready"), (second, status)] {
            let (_, props) = scene.row::<NativeViewData>(node).unwrap();
            assert!(
                props.contains(&format!(r#""status":"{expected}""#)),
                "{props}"
            );
        }
    }
}

/// The hostless `release emit` step meets the same rule (LLP 1172.025.000 §1.8).
#[test]
fn a_message_from_an_earlier_mount_is_dropped_after_the_view_returns() {
    let (_, mut engine, mut scene) = boot_with_source(
        r#"use Sample, meter-view from "local/meter"
component App:
  state shown = true
  state status = "ready"
  action toggle:
    shown = !shown
  action accept(item: Sample):
    status = item.code
  view:
    column:
      button "Toggle" testId="toggle" press=toggle
      if shown:
        meter-view(testId="meter", status=status, changed=accept, width=100, height=50)
"#,
    );
    let mount = |engine: &mut CoreEngine, scene: &Snapshot| {
        let node = find(engine, "meter");
        (node, scene.item(node).unwrap().node.generation)
    };
    let first = mount(&mut engine, &scene);
    for _ in 0..2 {
        let node = find(&mut engine, "toggle");
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        present(&mut engine, &mut scene);
    }
    let second = mount(&mut engine, &scene);
    assert_ne!(first, second);
    for ((node, generation), verdict) in [(first, Verdict::Dropped), (second, Verdict::Accepted)] {
        // A bridge stamps the revision it shows on the event of an earlier mount.
        let target = Target::new(scene.header.revision, node, generation);
        assert_eq!(
            engine.post(Event::Native {
                target,
                kind: NativeEvent::Message,
                request: 0,
                value: r#"{"exact:event":"changed","args":[{"code":"late"}]}"#.into(),
            }),
            Verdict::Queued
        );
        assert_eq!(engine.run(), verdict);
    }
}

#[test]
fn a_view_command_addresses_the_instance_that_ran_it() {
    let (_, mut engine, mut scene) = boot_with_source(
        r#"use meter-view from "local/meter"
routes nav:
  home "/" Home:
    reading "/reading/:id" Reading
  notfound NotFound
component App:
  action read(id: string):
    nav = push(nav, path("reading", id))
  view:
    column:
      main navigationKey=`${top(nav).id}`:
        outlet
      button "First" testId="read-1" press=read("1")
      button "Second" testId="read-2" press=read("2")
component Home:
  view:
    text "Home"
component Reading(id: string):
  action flash:
    meter-view.flash(target="meter", times=2)
  view:
    column:
      meter-view id="meter" testId=`meter-${id}` status="" width=100 height=50
      button "Flash" testId=`flash-${id}` press=flash
      for side in ["left", "right"] key=side:
        Lamp(name=`${side}-${id}`)
component Lamp(name: string):
  action flash:
    meter-view.flash(target="meter", times=1)
  view:
    column:
      meter-view id="meter" testId=`meter-${name}` status="" width=100 height=50
      button "Flash" testId=`flash-${name}` press=flash
component NotFound:
  view:
    text "Not found"
"#,
    );
    let address = |engine: &mut CoreEngine, scene: &Snapshot, id: &str| {
        let node = find(engine, id);
        let (_, payload) = scene.row::<NativeViewData>(node).unwrap();
        let props: serde_json::Value =
            serde_json::from_str(payload.split_once('\0').unwrap().1).unwrap();
        props["@exact:id"].as_str().unwrap().to_owned()
    };
    let press = |engine: &mut CoreEngine, id: &str| {
        let node = find(engine, id);
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
    };
    let flashed = |engine: &mut CoreEngine, id: &str| {
        press(engine, id);
        let [call] = engine.take_calls().try_into().ok().expect("one command");
        let args = format!("{:?}", Value::from_bytes(&call.args).unwrap());
        let reply = Reply::Called(Ok(Value::Unit.to_bytes()));
        assert_eq!(engine.deliver(&call.capability, reply), Verdict::Accepted);
        args
    };
    press(&mut engine, "read-1");
    present(&mut engine, &mut scene);
    press(&mut engine, "read-2");
    present(&mut engine, &mut scene);
    // The first visit stays mounted below the second.
    let places = ["1", "left-1", "right-1", "2", "left-2", "right-2"];
    let addresses = places.map(|p| address(&mut engine, &scene, &format!("meter-{p}")));
    for (place, own) in places.iter().zip(&addresses) {
        assert_eq!(addresses.iter().filter(|a| *a == own).count(), 1);
        if place.ends_with('2') {
            let args = flashed(&mut engine, &format!("flash-{place}"));
            assert!(args.contains(&format!("{own:?}")), "{args}");
        }
    }
}

#[test]
fn mixed_unit_and_result_calls_dispatch_once_per_statement() {
    let (plan, mut engine, _) = boot();
    let node = find(&mut engine, "both");
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    let calls = engine.take_calls();
    let declared: Vec<_> = calls
        .iter()
        .map(|call| plan.str(plan.module_named(&call.source).unwrap().declared))
        .collect();
    assert_eq!(declared, ["read", "mark", "mark"]);
    assert_eq!(
        Value::from_bytes(&calls[1].args).unwrap(),
        Value::list(vec![])
    );
    for (call, value) in calls
        .iter()
        .zip([Value::str("accepted"), Value::Unit, Value::Unit])
    {
        let reply = Reply::Called(Ok(value.to_bytes()));
        assert_eq!(engine.deliver(&call.capability, reply), Verdict::Accepted);
    }
    assert!(engine.take_calls().is_empty());
}

#[test]
fn live_samples_commit_in_order_and_retirement_revokes_the_producer() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    fs::create_dir_all(app.join("modules/meter/web")).unwrap();
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"test.live","name":"Live"},"packages":["local/meter"]}"#,
    )
    .unwrap();
    fs::write(
        app.join("modules/meter/web/index.mjs"),
        "export function samples() {}",
    )
    .unwrap();
    fs::write(
        app.join("modules/meter/module.contract"),
        "module:\n  stream samples: string lossless(10)\n",
    )
    .unwrap();
    fs::write(
        app.join("app.contract"),
        r#"use samples from "local/meter"
component App:
  state shown = true
  resource last = samples() when shown as shape string else empty()
  task limit mount:
    after(2000, stop)
  action stop:
    shown = false
  view:
    column:
      text last
      button "Stop" testId="stop" press=stop
"#,
    )
    .unwrap();
    let plan = contract::compile_path(&app.join("app.contract")).unwrap();
    let (mut engine, mut snapshot) = boot_plan(&plan);
    let cap = &engine.take_calls().remove(0).capability;
    assert_ne!(
        engine.publish_module_value(cap, 1, Value::Bool(true)),
        Verdict::Accepted
    );
    assert_eq!(
        engine.publish_module_value(cap, 1, Value::str("first")),
        Verdict::Accepted
    );
    present(&mut engine, &mut snapshot);
    assert_ne!(
        engine.publish_module_value(cap, 1, Value::str("duplicated")),
        Verdict::Accepted
    );
    assert_ne!(
        engine.publish_module_value(cap, 3, Value::str("skipped")),
        Verdict::Accepted
    );
    assert_eq!(
        engine.publish_module_value(cap, 2, Value::str("second")),
        Verdict::Accepted
    );
    present(&mut engine, &mut snapshot);
    assert!(engine.accepts_reply(cap));
    assert!(engine.take_calls().is_empty());
    let node = find(&mut engine, "stop");
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    assert!(!engine.accepts_reply(cap));
    assert_ne!(
        engine.publish_module_value(cap, 3, Value::str("retired")),
        Verdict::Accepted
    );

    let (mut engine, _) = boot_plan(&plan);
    let cap = &engine.take_calls().remove(0).capability;
    assert_eq!(engine.live_clock(Box::new(|| 2000.)), Verdict::Accepted);
    assert_eq!(
        engine.publish_module_value(cap, 1, Value::str("at cutoff")),
        Verdict::Cancelled
    );
}

#[test]
fn a_wait_opened_by_a_sample_starts_when_the_sample_arrives() {
    use std::{cell::Cell, rc::Rc};

    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let module = root.join("modules/scale");
    fs::create_dir_all(&module).unwrap();
    fs::write(
        root.join("app.json"),
        r#"{"app":{"id":"sample.scale","name":"Scale"},"packages":["local/scale"]}"#,
    )
    .unwrap();
    fs::write(
        module.join("module.contract"),
        "module:\n  stream weight: number latest-value\n",
    )
    .unwrap();
    let source = root.join("app.contract");
    fs::write(
        &source,
        r#"use weight from "local/scale"
component App:
  state log = ""
  resource now = weight() as shape number
  derive steady = now >= 1
  task hold when steady key=now:
    after(2000, held)
  task clock when now < 1:
    after(4000, waited)
  action held:
    log = `${log}held `
  action waited:
    log = `${log}waited at ${now} `
  view:
    text log testId="log"
"#,
    )
    .unwrap();
    let plan = contract::compile_path(&source).unwrap();
    let boot = || {
        let (mut engine, _) = boot_plan(&plan);
        let host = Rc::new(Cell::new(0.));
        let read = host.clone();
        assert_eq!(
            engine.live_clock(Box::new(move || read.get())),
            Verdict::Accepted
        );
        let cap = engine.take_calls().remove(0).capability;
        (engine, host, cap)
    };
    let shown = |engine: &mut CoreEngine| {
        let node = find(engine, "log");
        engine.sync(Question::Text { node }).unwrap()
    };

    // A queued wake for the previous key cannot spend the new key's wait.
    let (mut engine, host, cap) = boot();
    let sample = |engine: &mut CoreEngine, sequence: u64, at| {
        host.set(at);
        assert_eq!(
            engine.publish_module_value(&cap, sequence, Value::Number(sequence as f64)),
            Verdict::Accepted
        );
        engine.armed_deadline().unwrap()
    };
    let first = sample(&mut engine, 1, 1000.);
    let second = sample(&mut engine, 2, 2000.);
    host.set(3000.);
    assert_eq!(engine.post_deadline(first, host.get()), Verdict::OwnerGone);
    host.set(4000.);
    assert_eq!(engine.post_deadline(second, host.get()), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    assert_eq!(shown(&mut engine), Answered::Texts(vec!["held ".into()]));

    let (mut engine, host, cap) = boot();
    for (sequence, at, value) in [(1, 10., 0.), (2, 3000., 1.)] {
        host.set(at);
        assert_eq!(
            engine.publish_module_value(&cap, sequence, Value::Number(value)),
            Verdict::Accepted
        );
    }
    assert_eq!(engine.deadline().unwrap().at_ms, 5000.);

    // A refused sample opens no wait and spends no sequence. A timer due before it runs.
    for (at, log) in [(3500., ""), (5200., "held ")] {
        host.set(at);
        assert_eq!(
            engine.publish_module_value(&cap, 3, Value::str("heavy")),
            Verdict::CommitRefused
        );
        assert_eq!(shown(&mut engine), Answered::Texts(vec![log.into()]));
        if at == 3500. {
            assert_eq!(engine.deadline().unwrap().now_ms, 3000.);
        }
    }
    assert!(engine.deadline().is_none());
    assert_eq!(
        engine.publish_module_value(&cap, 3, Value::Number(2.)),
        Verdict::Accepted
    );

    // A reading that is not a time, or runs backwards, keeps the session clock.
    for reading in [f64::NAN, f64::INFINITY, -1., 0., 2999.] {
        let (mut engine, host, cap) = boot();
        for (sequence, at, value) in [(1, 3000., 0.), (2, reading, 1.)] {
            host.set(at);
            assert_eq!(
                engine.publish_module_value(&cap, sequence, Value::Number(value)),
                Verdict::Accepted
            );
        }
        assert_eq!(engine.deadline().unwrap().at_ms, 5000., "{reading}");
    }

    for lag in [0., 500.] {
        let (mut engine, host, cap) = boot();
        host.set(10.);
        assert_eq!(
            engine.publish_module_value(&cap, 1, Value::Number(0.)),
            Verdict::Accepted
        );
        let at = engine.deadline().unwrap().at_ms + lag;
        host.set(at);
        // A duplicate cannot run a timer. The next sample must let it run first.
        assert_eq!(
            engine.publish_module_value(&cap, 1, Value::Number(1.)),
            Verdict::Dropped
        );
        assert_eq!(engine.deadline().unwrap().now_ms, 10.);
        assert_eq!(
            engine.publish_module_value(&cap, 2, Value::Number(1.)),
            Verdict::Accepted
        );
        assert_eq!(
            shown(&mut engine),
            Answered::Texts(vec!["waited at 0 ".into()])
        );
        assert_eq!(engine.deadline().unwrap().at_ms, at + 2000.);
    }
}

#[test]
fn words_keeps_the_draft_until_the_observation_includes_the_write() {
    use exact_engine_api::{CallFailure, CallFailureKind};

    let guide = include_str!("../../../docs/site/pages/platforms/macos.md")
        .split_once("## Keep a rename visible")
        .unwrap()
        .1;
    let block = |info| {
        guide
            .split_once(info)
            .unwrap()
            .1
            .split_once("```")
            .unwrap()
            .0
    };
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let module = root.join("modules/words");
    fs::create_dir_all(&module).unwrap();
    fs::write(
        root.join("app.json"),
        r#"{"app":{"id":"sample.words","name":"Words"},"packages":["local/words"]}"#,
    )
    .unwrap();
    fs::write(
        module.join("module.contract"),
        block("```text modules/words/module.contract\n"),
    )
    .unwrap();
    let source = root.join("app.contract");
    fs::write(&source, block("```contract app.contract\n")).unwrap();

    let plan = contract::compile_path(&source).unwrap();
    for order in ["reply", "observation", "skip", "refuse", "edit"] {
        let (mut engine, _) = boot_plan(&plan);
        let stream = engine.take_calls().remove(0).capability;
        let observe = |engine: &mut CoreEngine, sequence, revision, word: &str| {
            let page = Value::record(vec![
                Value::Number(revision),
                Value::list(vec![Value::str(word)]),
            ]);
            assert_eq!(
                engine.publish_module_value(&stream, sequence, page),
                Verdict::Accepted
            );
        };
        let expect = |engine: &mut CoreEngine, name: &str| {
            let node = find(engine, "name");
            assert_eq!(
                engine.sync(Question::Text { node }).unwrap(),
                Answered::Texts(vec![name.into()]),
                "{order}"
            );
            assert!(engine.take_calls().is_empty());
        };
        observe(&mut engine, 1, 40., "oak");
        expect(&mut engine, "oak");
        let input = find(&mut engine, "word");
        let save = find(&mut engine, "save");
        let edit = |engine: &mut CoreEngine, text: &str| {
            assert_eq!(
                engine.post(Event::Text {
                    node: input,
                    text: text.into()
                }),
                Verdict::Queued
            );
            assert_eq!(engine.run(), Verdict::Accepted);
        };
        edit(&mut engine, "elm");
        assert_eq!(engine.post(Event::Press { node: save }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        let write = engine.take_calls().remove(0);
        assert_eq!(
            Value::from_bytes(&write.args).unwrap(),
            Value::list(vec![Value::record(vec![Value::str("elm")])])
        );
        // The stored spelling differs so a draft left on screen cannot pass.
        expect(&mut engine, "elm");
        if order == "observation" {
            observe(&mut engine, 2, 41., "Elm");
            expect(&mut engine, "elm");
        }
        if order == "edit" {
            edit(&mut engine, "ash");
        }
        let reply = if order == "refuse" {
            Err(CallFailure::new(CallFailureKind::Unavailable, "refused"))
        } else {
            Ok(Value::Number(41.).to_bytes())
        };
        assert_eq!(
            engine.deliver(&write.capability, Reply::Called(reply)),
            Verdict::Accepted
        );
        match order {
            "observation" => expect(&mut engine, "Elm"),
            "refuse" => {
                expect(&mut engine, "elm");
                find(&mut engine, "error");
            }
            _ => {
                let edited = order == "edit";
                expect(&mut engine, if edited { "ash" } else { "elm" });
                observe(
                    &mut engine,
                    2,
                    if order == "skip" { 42. } else { 41. },
                    "Elm",
                );
                expect(&mut engine, if edited { "ash" } else { "Elm" });
            }
        }
    }
}

#[test]
fn a_local_read_retires_old_queries_and_refreshes_the_current_one() {
    let (plan, mut engine, _) = boot_with_source(
        r#"use searchCards, Sample from "local/meter"
component App:
  state query = "red"
  resource page = searchCards(deckID="birds", query=query, offset=2) as shape Sample
  action search(value: string):
    query = value
  action again:
    refresh page
  view:
    column:
      text page.code testId="result"
      button "Green" press=search("green") testId="green"
      button "Blue" press=search("blue") testId="blue"
      button "Refresh" press=again testId="refresh"
"#,
    );
    let take = |engine: &mut CoreEngine, query: &str| {
        let [call] = engine.take_calls().try_into().ok().expect("one read");
        let row = plan.module_named(&call.source).unwrap();
        assert_eq!(plan.str(row.package), "local/meter");
        assert_eq!(plan.str(row.declared), "searchCards");
        assert!(!row.live && !row.send);
        assert_eq!(
            Value::from_bytes(&call.args).unwrap(),
            Value::list(vec![Value::record(vec![
                Value::str("birds"),
                Value::Number(2.),
                Value::str(query)
            ])])
        );
        call.capability
    };
    let reply = |name: &str| Reply::Called(Ok(sample(name).to_bytes()));
    let expect = |engine: &mut CoreEngine, name: &str| {
        expect_text(engine, "result", name);
        assert!(engine.take_calls().is_empty());
    };

    let first = take(&mut engine, "red");
    press(&mut engine, "green");
    let second = take(&mut engine, "green");
    assert!(!engine.accepts_reply(&first));
    press(&mut engine, "blue");
    let current = take(&mut engine, "blue");
    assert!(!engine.accepts_reply(&second));
    assert_eq!(engine.deliver(&current, reply("jay")), Verdict::Accepted);
    assert!(!engine.accepts_reply(&current));
    assert_eq!(engine.deliver(&second, reply("finch")), Verdict::Cancelled);
    assert_eq!(engine.deliver(&first, reply("kite")), Verdict::Cancelled);
    expect(&mut engine, "jay");

    press(&mut engine, "refresh");
    let refresh = take(&mut engine, "blue");
    assert!(!engine.accepts_reply(&current));
    assert_eq!(engine.deliver(&refresh, reply("tit")), Verdict::Accepted);
    expect(&mut engine, "tit");
}

#[test]
fn stream_keys_preserve_filter_boundaries_and_optional_values() {
    let (plan, mut engine, _) = boot_with_source(
        r#"use observeDeck, Sample from "local/meter"
component App:
  resource first = observeDeck(search="bc", deckID="a") as shape Sample
  resource second = observeDeck(deckID="ab", search="c") as shape Sample
  resource third = observeDeck(deckID="a", sort="", search="bc") as shape Sample
  view:
    text first.code
"#,
    );
    let calls = engine.take_calls();
    assert_eq!(calls.len(), 3);
    for (call, (deck, search, sort)) in calls.iter().zip([
        ("a", "bc", Value::NONE),
        ("ab", "c", Value::NONE),
        ("a", "bc", Value::some(Value::str(""))),
    ]) {
        let row = plan.module_named(&call.source).unwrap();
        assert!(row.live && !row.send);
        assert_eq!(
            Value::from_bytes(&call.args).unwrap(),
            Value::list(vec![Value::record(vec![
                Value::str(deck),
                Value::str(search),
                sort
            ])])
        );
    }
}

fn press(engine: &mut CoreEngine, id: &str) {
    let node = find(engine, id);
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
}

fn expect_text(engine: &mut CoreEngine, id: &str, expected: &str) {
    let node = find(engine, id);
    assert_eq!(
        engine.sync(Question::Text { node }).unwrap(),
        Answered::Texts(vec![expected.into()])
    );
}

fn sample(code: &str) -> Value {
    Value::record(vec![Value::str(code)])
}

fn unavailable() -> Reply {
    use exact_engine_api::{CallFailure, CallFailureKind};
    Reply::Called(Err(CallFailure::new(
        CallFailureKind::Unavailable,
        "offline",
    )))
}

#[test]
fn terminal_failure_keeps_stream_rows_until_a_fresh_lease_answers() {
    let (_, mut engine, _) = boot_with_source(
        r#"use observeDeck, Sample from "local/meter"
component App:
  state query = "red"
  resource page = observeDeck(deckID="birds", search=query) as shape Sample
  action again:
    refresh page
  action search(value: string):
    query = value
  view:
    column:
      text `${page.code} ${pending(page)} ${failed(page)} ${current(page)}` testId="state"
      text (match failure(page) { case some(e) => e.message, case none => "" }) testId="error"
      button "Retry" press=again testId="retry"
      button "Blue" press=search("blue") testId="blue"
      button "Red" press=search("red") testId="red"
"#,
    );
    let take = |engine: &mut CoreEngine| {
        let [call] = engine.take_calls().try_into().ok().expect("one lease");
        call.capability
    };
    let first = take(&mut engine);
    assert_eq!(
        engine.publish_module_value(&first, 1, sample("finch")),
        Verdict::Accepted
    );
    expect_text(&mut engine, "state", "finch false false true");
    assert_eq!(engine.deliver(&first, unavailable()), Verdict::Accepted);
    assert!(!engine.accepts_reply(&first));
    expect_text(&mut engine, "state", "finch false true false");
    expect_text(&mut engine, "error", "offline");
    assert!(engine.take_calls().is_empty());

    press(&mut engine, "retry");
    let retry = take(&mut engine);
    assert_ne!(retry.ticket(), first.ticket());
    expect_text(&mut engine, "state", "finch true false false");
    expect_text(&mut engine, "error", "");
    assert_eq!(
        engine.publish_module_value(&retry, 1, sample("kite")),
        Verdict::Accepted
    );
    assert_eq!(engine.deliver(&first, unavailable()), Verdict::Consumed);
    expect_text(&mut engine, "state", "kite false false true");
    let end = Reply::Called(Ok(sample("kite").to_bytes()));
    assert_eq!(engine.deliver(&retry, end), Verdict::Accepted);
    expect_text(&mut engine, "state", "kite false false true");

    press(&mut engine, "retry");
    let old_red = take(&mut engine);
    expect_text(&mut engine, "state", "kite true false false");
    press(&mut engine, "blue");
    let blue = take(&mut engine);
    press(&mut engine, "red");
    let red = take(&mut engine);
    assert_eq!(engine.deliver(&old_red, unavailable()), Verdict::Cancelled);
    expect_text(&mut engine, "state", "kite true false false");
    assert_eq!(
        engine.publish_module_value(&red, 1, sample("robin")),
        Verdict::Accepted
    );
    assert_eq!(engine.deliver(&blue, unavailable()), Verdict::Cancelled);
    expect_text(&mut engine, "state", "robin false false true");
    assert_eq!(engine.deliver(&red, unavailable()), Verdict::Accepted);
    expect_text(&mut engine, "state", "robin false true false");
    press(&mut engine, "retry");
    let pending = take(&mut engine);
    expect_text(&mut engine, "state", "robin true false false");
    assert_eq!(engine.deliver(&pending, unavailable()), Verdict::Accepted);
    expect_text(&mut engine, "state", "robin false true false");
}

#[test]
fn a_failed_refresh_keeps_a_one_shot_read_current() {
    let (_, mut engine, _) = boot_with_source(
        r#"use searchCards, Sample from "local/meter"
component App:
  resource page = searchCards(deckID="birds", query="red", offset=0) as shape Sample
  action again:
    refresh page
  view:
    column:
      text `${page.code} ${pending(page)} ${failed(page)} ${current(page)}` testId="state"
      button "Refresh" press=again testId="refresh"
"#,
    );
    let first = engine.take_calls().remove(0);
    let answer = Reply::Called(Ok(sample("finch").to_bytes()));
    assert_eq!(engine.deliver(&first.capability, answer), Verdict::Accepted);
    press(&mut engine, "refresh");
    let next = engine.take_calls().remove(0);
    assert_eq!(
        engine.deliver(&next.capability, unavailable()),
        Verdict::Accepted
    );
    expect_text(&mut engine, "state", "finch false true true");
}

#[test]
fn the_session_confirms_only_a_committed_sample_on_the_current_lease() {
    use exact_core::layout_seam::Constraints;
    let (plan, _, _) = boot_with_source(
        r#"use observeDeck, Sample from "local/meter"
component App:
  resource page = observeDeck(deckID="birds", search="red") as shape Sample
  resource total = observeDeck(deckID="birds", search="red") as shape Sample
  view:
    text `${page.code} ${total.code}`
"#,
    );
    let mut session = exact_core_plan::boot_selected(
        plan,
        1,
        Constraints::new(20480, 40960),
        "/",
        0.,
        exact_core_link::dynamic(StyleColumn::Web),
    )
    .unwrap();
    let canonical = |session: &exact_core_plan::Session| {
        let mut bytes = Vec::new();
        let (opaque, violations) = (&mut Vec::new(), &mut Vec::new());
        session.canonical_encode(
            &[],
            Default::default(),
            &mut bytes,
            opaque,
            violations,
            &mut 0,
        );
        bytes
    };
    let calls = session.take_calls();
    let readers = [0, 1].map(|i| calls[i].capability);
    let [cap, other] = readers;
    let positions =
        |session: &exact_core_plan::Session| [0, 1].map(|i| session.next_module_sequence(i));
    assert!(session
        .publish_shared_value(&readers, Value::Bool(false), None)
        .is_err());
    assert!(!session.is_resource_current(0));
    assert_eq!(positions(&session), [Some(1), Some(1)]);
    session
        .publish_shared_value(&readers, sample("finch"), None)
        .unwrap();
    assert!(session.is_resource_current(0) && session.is_resource_current(1));
    assert_eq!(positions(&session), [Some(2), Some(2)]);
    // The next expected position is state even when the value repeats.
    let first = canonical(&session);
    session
        .publish_module_value(cap, sample("finch"), None)
        .unwrap();
    assert_ne!(canonical(&session), first);
    session.settle_answer(cap, None).unwrap();
    assert!(!session.is_resource_current(0));
    assert_eq!(session.resource_value(0), Some(&sample("finch")));
    // A reader whose request has ended refuses the value for both.
    assert!(session
        .publish_shared_value(&[other, cap], sample("kite"), None)
        .is_err());
    assert_eq!(session.resource_value(1), Some(&sample("finch")));
    assert_eq!(positions(&session)[1], Some(2));
}

#[test]
fn a_refused_turn_leaves_the_sample_unconfirmed_and_its_position_open() {
    let (_, mut engine, _) = boot_with_source(
        r#"use tally from "local/meter"
component App:
  resource votes = tally(poll="birds") as shape number
  derive share = 6 / (votes - 5)
  view:
    text `${votes} ${share} ${current(votes)}` testId="state"
"#,
    );
    let cap = engine.take_calls().remove(0).capability;
    assert_eq!(
        engine.publish_module_value(&cap, 1, Value::Number(5.)),
        Verdict::CommitRefused
    );
    expect_text(&mut engine, "state", "0 -1.2 false");
    assert_eq!(
        engine.publish_module_value(&cap, 1, Value::Number(8.)),
        Verdict::Accepted
    );
    expect_text(&mut engine, "state", "8 2 true");
}

#[test]
fn a_sample_that_ends_its_own_lease_does_not_confirm_the_next_one() {
    use std::{cell::Cell, rc::Rc};

    // A condition that turns false drops the value.
    for (query, next_lease, shown) in [
        (
            r#"tally(poll=(performanceNow() < 1000 ? "day" : "night"))"#,
            true,
            3,
        ),
        (
            r#"tally(poll="day") when performanceNow() < 1000"#,
            false,
            0,
        ),
    ] {
        let (_, mut engine, _) = boot_with_source(
            &r#"use tally from "local/meter"
component App:
  resource votes = QUERY as shape number
  view:
    text `${votes} ${pending(votes)} ${current(votes)}` testId="state"
"#
            .replace("QUERY", query),
        );
        let host = Rc::new(Cell::new(0.));
        let read = host.clone();
        assert_eq!(
            engine.live_clock(Box::new(move || read.get())),
            Verdict::Accepted
        );
        let first = engine.take_calls().remove(0).capability;
        host.set(2000.);
        assert_eq!(
            engine.publish_module_value(&first, 1, Value::Number(3.)),
            Verdict::Accepted
        );
        assert!(!engine.accepts_reply(&first));
        expect_text(&mut engine, "state", &format!("{shown} {next_lease} false"));
        let calls = engine.take_calls();
        assert_eq!(calls.len(), usize::from(next_lease));
        for call in calls {
            assert_eq!(
                engine.publish_module_value(&call.capability, 1, Value::Number(1.)),
                Verdict::Accepted
            );
            expect_text(&mut engine, "state", "1 false true");
        }
    }
}

#[test]
fn the_same_stream_key_can_fail_in_one_window_and_keep_publishing_in_another() {
    let (plan, mut first, _) = boot_with_source(
        r#"use tally from "local/meter"
component App:
  resource votes = tally(poll="birds") as shape number
  view:
    text `${votes} ${failed(votes)} ${current(votes)}` testId="state"
"#,
    );
    let (mut second, _) = boot_window(&plan, 2);
    let a = first.take_calls().remove(0).capability;
    let b = second.take_calls().remove(0).capability;
    assert_eq!(
        first.publish_module_value(&a, 1, Value::Number(1.)),
        Verdict::Accepted
    );
    assert_eq!(
        second.publish_module_value(&b, 1, Value::Number(2.)),
        Verdict::Accepted
    );
    assert_eq!(first.deliver(&a, unavailable()), Verdict::Accepted);
    assert_eq!(second.deliver(&a, unavailable()), Verdict::WrongSession);
    assert_eq!(
        second.publish_module_value(&b, 2, Value::Number(3.)),
        Verdict::Accepted
    );
    expect_text(&mut first, "state", "1 true false");
    expect_text(&mut second, "state", "3 false true");
}

#[cfg(feature = "ssr")]
#[test]
fn lossless_changes_send_each_packet_before_disconnect() {
    packet_burst(false);
}

#[test]
fn live_lossless_changes_finish_while_the_stream_is_open() {
    packet_burst(true);
}

fn packet_burst(live: bool) {
    let source = r#"use packets, Packet, read from "local/meter"
component App:
  resource packet = packets() as shape Packet
  mutation result as shape string queue then finished
  state log = ""
  action finished:
    log = log + "!"
  task collect when current(packet) key=packet.seq:
    change(record)
  action record:
    log = log + packet.hex
    send result = read(value=packet.hex, count=packet.seq)
  view:
    text `${log} ${failed(packet)}` testId="log"
"#;
    let (_, mut engine, mut snapshot) = boot_with_source(source);
    if live {
        assert_eq!(engine.live_clock(Box::new(|| 1.)), Verdict::Accepted);
    }
    let cap = engine.take_calls().remove(0).capability;
    for (i, hex) in ["0048", "0048", "0049"].into_iter().enumerate() {
        let seq = i as u64 + 1;
        let value = Value::record(vec![Value::str(hex), Value::Number(seq as f64)]);
        assert_eq!(
            engine.publish_module_value(&cap, seq, value),
            Verdict::Accepted
        );
        #[cfg(feature = "ssr")]
        if !live && i == 0 {
            // Leave the completion due. The terminal reply should append "!" after the burst.
            let call = engine.take_calls().remove(0);
            let reply = Reply::Called(Ok(Value::str("saved").to_bytes()));
            assert_eq!(
                engine.deliver_reply_unlanded(&call.capability, reply),
                Verdict::Accepted
            );
        }
    }
    if !live {
        assert_eq!(engine.deliver(&cap, unavailable()), Verdict::Accepted);
    }
    present(&mut engine, &mut snapshot);
    expect_text(
        &mut engine,
        "log",
        if !live {
            "004800480049! true"
        } else {
            "004800480049 false"
        },
    );
}
