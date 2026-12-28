//! `dialog bind=` over the Android session (LLP 1259.003, "Dialog lifetime").
use super::dialog_tests::pump_all;
use super::wire::Mirror;
use exact_android::dialogs::DialogTailRow;
use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, Viewport};

const SOURCE: &str =
    include_str!("../../../../engine/api/tests/completions/bound-dialogs.contract");

struct App {
    session: Session,
    mirror: Mirror,
    now: u64,
}

impl App {
    fn new() -> Self {
        let plan = contract::compile(SOURCE).unwrap().encode();
        let viewport = Viewport {
            width: 390.0,
            height: 844.0,
            font: 16.0,
        };
        let session = Session::boot(&plan, 1, viewport, SafeAreaInsets::default(), FixedMeasure);
        let mut app = Self {
            session: session.unwrap(),
            mirror: Mirror::default(),
            now: 0,
        };
        pump_all(&mut app.session, &mut app.mirror);
        app
    }

    /// Press a control of the page. An action can also run while a dialog covers it, so
    /// `ask-b` stands for an item that arrives on its own.
    fn press(&mut self, id: &str) {
        self.queue(id);
        pump_all(&mut self.session, &mut self.mirror);
    }

    /// Press before the session takes another revision.
    fn queue(&mut self, id: &str) {
        self.now += 10;
        let node = self.mirror.by_test_id(id).unwrap();
        let generation = self.mirror.nodes[&node].generation;
        assert!(
            self.session
                .press(self.mirror.revision, node, generation, self.now),
            "{id}"
        );
    }

    fn dialog(&self) -> &DialogTailRow {
        &self.mirror.dialogs.as_ref().unwrap().dialogs[0]
    }

    fn act(&mut self, title: &str) {
        self.now += 10;
        let action = self.dialog().actions.iter().find(|a| a.title == title);
        let (node, generation) = action.map(|a| (a.node, a.generation)).unwrap();
        let revision = self.mirror.revision;
        assert!(self
            .session
            .activate_dialog_action(revision, node, generation, self.now));
        pump_all(&mut self.session, &mut self.mirror);
    }

    fn back(&mut self) {
        self.now += 10;
        let (node, generation) = (self.dialog().node, self.dialog().generation);
        self.session
            .dismiss_dialog(node, generation, true, self.now);
        pump_all(&mut self.session, &mut self.mirror);
    }

    fn is(&self, question: Option<&str>, closes: &str, left: &str) {
        let text = |id: &str| {
            let node = self.mirror.by_test_id(id).unwrap();
            self.mirror.nodes[&node].text.clone()
        };
        let row = self.dialog();
        let open = row.open.then_some(row.message.as_str());
        assert_eq!(
            (open, text("closes").as_str(), text("left").as_str()),
            (question, closes, left)
        );
    }
}

#[test]
fn seeded_an_item_opens_a_platform_alert_and_the_next_one_gets_a_new_window() {
    let mut app = App::new();
    app.press("ask-a");
    app.is(Some("A12"), "", "2");
    assert!(!app.dialog().reopened);
    app.act("Remove");
    app.is(None, "A12;", "1");
    app.press("ask-b");
    app.press("guard");
    app.back();
    app.is(Some("B34"), "A12;", "1");
    app.press("guard");
    app.back();
    app.is(None, "A12;B34;", "1");

    // The close action asks the next question.
    app.press("follow");
    app.press("ask-a");
    app.act("Cancel");
    app.is(Some("B34"), "A12;B34;A12;", "1");
    app.act("Cancel");
    app.is(None, "A12;B34;A12;B34;", "1");
}

#[test]
fn seeded_an_item_assigned_over_an_open_question_replaces_its_window() {
    let mut app = App::new();
    app.press("ask-a");
    app.press("ask-b");
    app.is(Some("B34"), "", "2");
    assert!(app.dialog().reopened);
    app.act("Cancel");
    app.is(None, "B34;", "2");
}

#[test]
fn items_assigned_before_a_revision_leave_the_last_question() {
    let mut app = App::new();
    app.queue("ask-a");
    app.queue("ask-b");
    pump_all(&mut app.session, &mut app.mirror);
    app.is(Some("B34"), "", "2");
    assert!(!app.dialog().reopened);
    app.queue("ask-a");
    app.queue("ask-b");
    pump_all(&mut app.session, &mut app.mirror);
    app.is(Some("B34"), "", "2");
    assert!(app.dialog().reopened);
    app.act("Cancel");
    app.is(None, "B34;", "2");
}
