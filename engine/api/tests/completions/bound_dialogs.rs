//! `dialog bind=` on hosts that present the dialog themselves (LLP 1259.003, "Dialog lifetime").
use super::harness::{event, interim, node, press};
use exact_core_engine::CoreEngine;
use exact_engine_api::{
    Acknowledgement, DialogAction, DialogCommands, Engine, Event, ShownInputs, Verdict,
};
use exact_scene::{NativeEvent, Snapshot, Target, Text};

/// When a host reports what it shows, against the `close` event of a replaced opening.
#[derive(Clone, Copy, Debug, PartialEq)]
enum Order {
    /// The closed stack, the event, then the new opening (UIKit and AppKit).
    Apart,
    /// Only the stack after the whole batch, then the event (Android).
    Batched,
    /// The closed stack, then the new opening. The event of the old one never comes, because
    /// the new opening came first (UIKit).
    Withdrawn,
}

const ORDERS: [Order; 3] = [Order::Apart, Order::Batched, Order::Withdrawn];

struct Host {
    engine: CoreEngine,
    scene: Snapshot,
    order: Order,
    open: bool,
    openings: usize,
}

impl Host {
    fn new(order: Order) -> Self {
        let mut engine = interim(include_str!("bound-dialogs.contract"), 31);
        assert!(engine.select_dialog_commands().unwrap());
        engine.open("/").unwrap();
        let mut host = Self {
            engine,
            scene: Snapshot::default(),
            order,
            open: false,
            openings: 0,
        };
        host.settle();
        host
    }

    fn press(&mut self, id: &str) {
        assert_eq!(press(&mut self.engine, id), Verdict::Accepted, "{id}");
    }

    fn act(&mut self, id: &str) {
        self.press(id);
        self.settle();
    }

    fn report(&mut self) {
        let dialog = node(&mut self.engine, "remove");
        let open = [dialog];
        self.engine
            .set_presented_dialogs(if self.open { &open } else { &[] });
    }

    fn dialog_target(&mut self) -> Target {
        let dialog = node(&mut self.engine, "remove");
        let generation = self.scene.item(dialog).unwrap().node.generation;
        Target::new(self.scene.header.revision, dialog, generation)
    }

    fn native(&mut self, kind: NativeEvent, request: u64) -> Verdict {
        let event_ = Event::Native {
            target: self.dialog_target(),
            kind,
            request,
            value: String::new(),
        };
        event(&mut self.engine, event_)
    }

    /// Take the revision and acknowledge it.
    fn commands(&mut self) -> Vec<DialogAction> {
        let Some(revision) = self.engine.take_revision().unwrap() else {
            return Vec::new();
        };
        self.scene.apply(&revision).unwrap();
        let h = revision.header;
        let stamp = Acknowledgement::new(h.session, h.revision, h.generation);
        let commands = self.engine.acknowledge_dialogs(stamp).unwrap();
        commands.into_iter().map(|c| c.action).collect()
    }

    fn settle(&mut self) {
        let commands = self.commands();
        self.present(&commands);
    }

    fn present(&mut self, commands: &[DialogAction]) {
        let shows = commands.contains(&DialogAction::ShowModal);
        let mut late = 0;
        for command in commands {
            match command {
                DialogAction::Close if self.open => {
                    self.open = false;
                    if shows && self.order == Order::Batched {
                        late += 1;
                        continue;
                    }
                    self.report();
                    if !shows || self.order != Order::Withdrawn {
                        self.native(NativeEvent::Close, 0);
                    }
                }
                DialogAction::ShowModal if !self.open => {
                    self.open = true;
                    self.openings += 1;
                    self.report();
                }
                _ => {}
            }
        }
        for _ in 0..late {
            self.native(NativeEvent::Close, 0);
        }
        if !commands.is_empty() {
            self.settle();
        }
    }

    /// Cancel, Escape or Back, after the platform has closed the dialog.
    fn close(&mut self) {
        assert!(self.open);
        self.open = false;
        self.report();
        self.native(NativeEvent::Close, 0);
        self.settle();
    }

    /// Cancel, Escape or Back, while the app can still keep the dialog.
    fn cancel(&mut self, request: u64) {
        assert_eq!(
            self.native(NativeEvent::RequestClose, request),
            Verdict::Accepted
        );
        if self.engine.native_decision().allowed != 0 {
            self.close();
        } else {
            self.settle();
        }
    }

    fn text(&mut self, id: &str) -> String {
        let id = node(&mut self.engine, id);
        let row = self.scene.row::<Text>(id);
        row.map(|(_, text)| text.clone()).unwrap_or_default()
    }

    fn is(&mut self, open: bool, target: &str, closes: &str, left: &str) {
        let seen = (
            self.open,
            self.text("target"),
            self.text("closes"),
            self.text("left"),
        );
        let wanted = (open, target.into(), closes.into(), left.into());
        assert_eq!(seen, wanted, "{:?}", self.order);
    }
}

#[test]
fn an_item_opens_its_dialog_and_a_close_clears_it_once() {
    for order in ORDERS {
        let mut host = Host::new(order);
        host.act("ask-a");
        host.is(true, "A12", "", "2");
        host.act("ask-a");
        assert_eq!(host.openings, 1, "the same item keeps its opening");
        host.press("confirm");
        host.close();
        host.is(false, "", "A12;", "1");
        host.act("ask-b");
        host.act("dismiss");
        host.is(false, "", "A12;", "1");
        host.act("ask-b");
        host.cancel(1);
        host.is(false, "", "A12;B34;", "1");
        assert_eq!(host.openings, 3);
    }
}

#[test]
fn an_item_that_disappears_leaves_the_others_and_a_prevented_cancel_keeps_the_question() {
    for order in ORDERS {
        let mut host = Host::new(order);
        host.act("guard");
        host.act("ask-a");
        host.act("arrive");
        host.cancel(1);
        host.is(true, "A12", "", "1");
        host.act("guard");
        host.press("confirm");
        host.close();
        host.is(false, "", "A12;", "1");
        assert_eq!(host.openings, 1);
    }
}

#[test]
fn seeded_the_next_item_outlives_the_close_event_of_the_last() {
    for order in ORDERS {
        // Assigned over the open question.
        let mut host = Host::new(order);
        host.act("ask-a");
        host.act("ask-b");
        host.is(true, "B34", "", "2");
        host.act("ask-a");
        host.is(true, "A12", "", "2");
        assert_eq!(host.openings, 3);
        host.close();
        host.is(false, "", "A12;", "2");

        // Assigned by the close action itself.
        host.act("follow");
        host.act("ask-a");
        host.close();
        host.is(true, "B34", "A12;A12;", "2");
        host.close();
        host.is(false, "", "A12;A12;B34;", "2");
    }
}

#[test]
fn seeded_an_item_assigned_while_the_last_dialog_leaves_keeps_its_question() {
    for reported in [false, true] {
        // An action dismisses A. B arrives before the event, or before the host even starts.
        let mut host = Host::new(Order::Apart);
        host.act("ask-a");
        host.press("dismiss");
        assert_eq!(host.commands(), [DialogAction::Close]);
        host.open = false;
        if reported {
            host.report();
        }
        host.press("ask-b");
        let shows = host.commands();
        assert_eq!(shows, [DialogAction::ShowModal]);
        if !reported {
            host.report();
        }
        host.native(NativeEvent::Close, 0);
        host.present(&shows);
        host.is(true, "B34", "", "2");
        host.close();
        host.is(false, "", "B34;", "2");

        // A person closes A. B arrives before the event.
        host.act("ask-a");
        host.open = false;
        if reported {
            host.report();
        }
        host.press("ask-b");
        if !reported {
            host.report();
        }
        host.native(NativeEvent::Close, 0);
        host.settle();
        host.is(true, "B34", "B34;", "2");
        host.close();
        host.is(false, "", "B34;B34;", "2");
    }
}

#[test]
fn seeded_the_value_of_a_button_ends_with_its_opening() {
    for order in ORDERS {
        let mut host = Host::new(order);
        host.act("follow");
        host.act("ask-a");
        host.press("always");
        host.close();
        host.is(true, "B34", "A12+;", "2");
        host.cancel(1);
        host.is(false, "", "A12+;B34;", "2");

        // The close of A never runs the action, because B or an action took its place first.
        for between in ["ask-b", "dismiss"] {
            let mut host = Host::new(order);
            host.act("ask-a");
            host.press("always");
            host.act(between);
            host.act("ask-b");
            host.cancel(1);
            host.is(false, "", "B34;", "2");
        }
    }
}

#[test]
fn a_close_queued_before_the_next_opening_cannot_finish_it() {
    for captured in [false, true] {
        let mut host = Host::new(Order::Apart);
        host.act("ask-a");
        host.open = false;
        host.report();
        host.press("ask-b");
        assert_eq!(host.commands(), [DialogAction::ShowModal]);
        let target = host.dialog_target();
        let post_close = |engine: &mut CoreEngine| {
            let close = Event::Native {
                target,
                kind: NativeEvent::Close,
                request: 0,
                value: String::new(),
            };
            if captured {
                let identity = engine.shown_identity();
                engine.post_shown(identity, target.revision, target.generation, close)
            } else {
                engine.post(close)
            }
        };
        // UIKit can present B after posting A's close but before the engine runs it.
        assert_eq!(post_close(&mut host.engine), Verdict::Queued);
        host.open = true;
        host.engine.set_presented_dialogs(&[target.node]);
        assert_eq!(host.engine.run(), Verdict::Dropped);
        host.settle();
        host.is(true, "B34", "", "2");
        host.open = false;
        host.report();
        assert_eq!(post_close(&mut host.engine), Verdict::Queued);
        assert_eq!(host.engine.run(), Verdict::Accepted);
        host.settle();
        host.is(false, "", "B34;", "2");
    }
}

#[test]
fn items_assigned_before_a_revision_leave_one_opening() {
    for order in ORDERS {
        // The first item never reaches the screen.
        let mut host = Host::new(order);
        host.press("ask-a");
        host.press("ask-b");
        host.settle();
        host.is(true, "B34", "", "2");
        host.close();
        host.is(false, "", "B34;", "2");
        assert_eq!(host.openings, 1);

        // The same over an open question.
        host.act("ask-a");
        host.press("ask-b");
        host.press("ask-a");
        host.press("ask-b");
        host.settle();
        host.is(true, "B34", "B34;", "2");
        host.close();
        host.is(false, "", "B34;B34;", "2");
        assert_eq!(host.openings, 3);
    }
}

#[test]
fn clearing_an_item_withdraws_an_opening_that_the_host_still_holds_back() {
    let mut host = Host::new(Order::Apart);
    host.press("ask-a");
    assert_eq!(host.commands(), [DialogAction::ShowModal]);
    host.press("dismiss");
    assert_eq!(host.commands(), [DialogAction::Close]);
    host.act("ask-b");
    host.is(true, "B34", "", "2");
    host.close();
    host.is(false, "", "B34;", "2");
}

#[test]
fn a_close_call_waits_for_the_event_of_a_host_that_takes_commands() {
    for order in ORDERS {
        let mut host = Host::new(order);
        host.act("ask-a");
        host.press("leave");
        assert_eq!(host.text("closes"), "", "{order:?}");
        host.settle();
        host.is(false, "", "A12;", "2");
    }
}

/// A Linux app with a native view is built with `exact_native`, but its window draws the dialog
/// and takes no dialog commands.
#[test]
fn seeded_a_close_call_clears_the_item_on_a_host_that_draws_the_dialog() {
    let mut engine = interim(include_str!("bound-dialogs.contract"), 31);
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    for closes in ["A12;", "A12;A12;"] {
        for (id, open) in [("ask-a", true), ("leave", false)] {
            assert_eq!(press(&mut engine, id), Verdict::Accepted, "{id}");
            assert_eq!(!engine.open_modals().is_empty(), open, "{id}");
            scene
                .apply(&engine.take_revision().unwrap().unwrap())
                .unwrap();
            let h = scene.header;
            engine.acknowledge(Acknowledgement::new(h.session, h.revision, h.generation));
        }
        let id = node(&mut engine, "closes");
        assert_eq!(scene.row::<Text>(id).unwrap().1, closes);
    }
}
