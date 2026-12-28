//! What the session gives the host of live activities, and what it takes back. An app with
//! activities builds the engine with this option, which keeps their sends for the host.
#![cfg(exact_activities)]

mod wire;

use exact_android::{FixedMeasure, Session};
use exact_engine_api::Viewport;
use serde_json::{json, Value};
use wire::Mirror;

const APP: &str = r#"type Delivery = { place: string, done: number }
type Started = { id: string }
type Running = { id: string, kind: string, activityState: string }
type Activities = { linked: bool, activities: Running[] }
component App:
  resource running = exactActivities() as shape Activities
  mutation sent as shape Started
  mutation next as shape Started
  derive why = match failure(next) { case some(f) => `${f.code}: ${f.message}`, case none => "fine" }
  derive shown = match first(running.activities) { case some(a) => `${a.kind} ${a.activityState}`, case none => "none" }
  action go:
    send sent = startActivity("delivery", Delivery(place="Kitchen", done=0.2))
    send next = updateActivity("a1", Delivery(place="Door", done=0 / 0))
  view:
    column:
      button "Go" press=go
      text `${running.linked} ${shown} ${why}` testId="state"
"#;

struct Host(Session, Mirror);

impl Host {
    fn state(&mut self) -> String {
        if let Some(delta) = self.0.take_and_acknowledge_delta() {
            self.1.apply(&delta);
        }
        let id = self.1.by_test_id("state").expect("state node");
        self.1.nodes[&id].text.clone()
    }

    fn press(&mut self) -> Vec<Value> {
        self.state();
        let snapshot = self.0.snapshot();
        let mut items = snapshot
            .all_reading_order()
            .into_iter()
            .filter_map(|id| snapshot.item(id));
        let button = items
            .find(|item| item.node.flags & exact_scene::flag::PRESSABLE != 0)
            .unwrap()
            .node;
        let revision = snapshot.header.revision;
        assert!(self.0.press(revision, button.node, button.generation, 0));
        let rows = self.0.take_activity_sends().expect("the press sends");
        assert!(self.0.take_activity_sends().is_none(), "taken once");
        serde_json::from_str(&rows).unwrap()
    }
}

#[test]
fn a_send_reaches_the_host_once_and_takes_its_answer() {
    let plan = contract::compile(APP).expect("compile").encode();
    let viewport = Viewport {
        width: 390.0,
        height: 844.0,
        font: 16.0,
    };
    let session = Session::boot(&plan, 1, viewport, Default::default(), FixedMeasure).unwrap();
    let mut host = Host(session, Mirror::default());
    assert_eq!(host.state(), "false none fine");
    assert!(host.0.take_activity_sends().is_none());

    let rows = host.press();
    let delivery = json!({"place": "Kitchen", "done": 0.2});
    assert_eq!(
        rows[0].as_array().unwrap()[1..],
        [
            json!("startActivity"),
            json!("Delivery"),
            json!("delivery"),
            delivery
        ]
    );
    // No JSON holds this number, so the host answers the refusal in its order.
    assert_eq!(rows[1].as_array().unwrap()[1..], [json!("encoding")]);
    let ticket = |row: &Value| row[0].as_str().unwrap().parse::<u64>().unwrap();
    assert!(host.0.answer_activity(ticket(&rows[0]), true, "a1", 0));
    assert!(
        !host.0.answer_activity(ticket(&rows[0]), true, "a1", 0),
        "answered once"
    );
    assert!(host
        .0
        .answer_activity(ticket(&rows[1]), false, "encoding", 0));
    let state = host.state();
    assert!(
        state.contains("encoding: the state could not be encoded"),
        "{state}"
    );

    let running = |phase: &str| {
        json!({"activities": [{"id": "a1", "kind": "delivery", "state": "{}", "activityState": phase, "token": null}],
            "frequentPushesEnabled": false, "pushToStartActivities": [], "pushToStartToken": null})
        .to_string()
    };
    for phase in ["active", "ended"] {
        assert!(host.0.set_activities(&running(phase), 0));
        assert!(
            !host.0.set_activities(&running(phase), 0),
            "nothing changed"
        );
        let state = host.state();
        assert!(
            state.starts_with(&format!("true delivery {phase}")),
            "{state}"
        );
    }
}
