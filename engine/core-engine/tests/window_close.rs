//! `close()` closes the window that the action ran in. Each host hears it where it hears
//! `openWindow` or `hideWindow()`.
use exact_core_engine::{CoreEngine, HostInputs};
use exact_core_plan::{native_tables::NativeTables, StyleColumn};
use exact_engine_api::*;

struct Fixed;
impl StyledPlatform for Fixed {
    fn measure(&self, _: &exact_scene::text::Measurement<'_>) -> Metrics {
        Metrics::new(20., 10., 8.)
    }
}

const NOTE: &str = r#"routes nav:
  notes "/"
  note "/note/:id"
source save(id: string) -> string:
  url "https://example.test/{id}"
  method "POST"
component App:
  mutation saved as shape string then finish
  action done:
    close()
  action twice:
    close()
    close()
  action next:
    openWindow(path("note", "2"))
    close()
  action post:
    send saved = save("1")
  action finish(answer: string):
    close()
  view:
    column:
      dialog id="ask":
        button "Keep" press=dismiss
      list virtualized=true height=100 estimated-item-height=20:
        for n in range(3) key=n:
          row height=20:
            button "Done" press=done testId=`done-${n}`
      button "Twice" press=twice testId="twice"
      button "Next" press=next testId="next"
      button "Send" press=post testId="post"
      button "Dismiss" press=dismiss testId="dismiss"
  action dismiss:
    close("ask")
"#;

/// The notes in an app window on iOS, or on a host without window intents.
fn boot(ios: bool) -> CoreEngine {
    let plan = contract::compile(NOTE).unwrap();
    let host = HostInputs {
        viewport: Viewport {
            width: 320.,
            height: 240.,
            font: 16.,
        },
        platform: Box::new(Fixed),
        column: if ios {
            StyleColumn::Ios
        } else {
            StyleColumn::Web
        },
    };
    let links = exact_core_plan::Links {
        native: ios.then_some(&NativeTables::UIKIT_TEST),
        ..exact_core_link::DYNAMIC.in_column(StyleColumn::Web)
    };
    let mut engine = CoreEngine::product(&plan, 4, host, links).unwrap();
    engine.open("/").unwrap();
    settle(&mut engine);
    engine
}

fn settle(engine: &mut CoreEngine) {
    while let Some(revision) = engine.take_revision().unwrap() {
        let h = revision.header;
        let ack = Acknowledgement::new(h.session, h.revision, h.generation);
        assert_eq!(engine.acknowledge(ack), Verdict::Accepted);
    }
}

fn press(engine: &mut CoreEngine, id: &str) -> Vec<WindowIntent> {
    let Ok(Answered::Node(Some(node))) = engine.sync(Question::Find { test_id: id.into() }) else {
        panic!("missing {id}");
    };
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    settle(engine);
    engine.take_window_intents()
}

const CLOSE: WindowIntent = WindowIntent::Close {
    force: false,
    issued_epoch: 0,
};

#[test]
fn an_action_closes_its_window_in_the_order_of_its_calls() {
    let mut engine = boot(true);
    assert_eq!(press(&mut engine, "done-1"), [CLOSE]);
    assert_eq!(press(&mut engine, "twice"), [CLOSE]);
    let next = press(&mut engine, "next");
    assert!(
        matches!(&next[..], [WindowIntent::Open { url, .. }, close]
            if url == "/note/2" && *close == CLOSE),
        "{next:?}"
    );
    // This closes a dialog.
    assert_eq!(press(&mut engine, "dismiss"), []);
}

#[test]
fn an_answer_closes_the_window_that_asked() {
    let mut engine = boot(true);
    assert_eq!(press(&mut engine, "post"), []);
    let work = engine.take_work();
    let reply = Reply::Response {
        status: 200,
        headers: vec![("content-type".into(), "application/json".into())],
        body: br#""kept""#.to_vec(),
    };
    let verdict = engine.deliver(&work[0].capability, reply);
    assert_eq!(verdict, Verdict::Accepted);
    assert_eq!(engine.take_window_intents(), [CLOSE]);
}

/// Linux and Windows read the command itself.
#[test]
fn a_host_that_takes_the_command_gets_no_intent() {
    let mut engine = boot(false);
    assert_eq!(press(&mut engine, "done-1"), []);
    if cfg!(exact_host_appkit) {
        assert_eq!(
            engine.take_host_commands(),
            [exact_core_engine::HostCommand::CloseWindow]
        );
    } else {
        assert!(engine.take_window_close());
    }
    assert!(!engine.take_window_close());
}
