//! What `setSelectionRange` leaves in the native editors, and what it answers with `then=`
//! (LLP 1258.001 D3.3).
use super::*;
use crate::host::Aimed;
use exact_core_engine::EditorCommand;
use native::aim::{bind, mount, run};

#[path = "formats.rs"]
mod formats;

/// `kind` is the element of the field. The app counts and shows the answers.
fn draft(kind: &str) -> Host {
    let source = format!(
        r#"component Draft:
  state heard = ""
  action selected(ticket: number, outcome: string, start: number, end: number):
    heard = `${{heard}}${{ticket}} ${{outcome}} ${{start}} ${{end}};`
  action choose:
    setSelectionRange("draft", 5, 8, then=selected(1))
  action twice:
    setSelectionRange("draft", 0, 1, then=selected(2))
    setSelectionRange("missing", 0, 1, then=selected(3))
    setSelectionRange("draft", 5, 8, then=selected(4))
    setSelectionRange("draft", 0 / 0, 8, then=selected(5))
  view:
    column:
      button "Choose" press=choose testId="choose"
      button "Twice" press=twice testId="twice"
      text heard testId="heard"
      {kind} value="a\u{{1f600}} two three" aria-label="Draft" id="draft" height=80
"#
    );
    let plan = contract::compile(&source).unwrap();
    let mut host = Host::boot_product(plan, "/", (), (), (260, 260), api::desktop_links()).unwrap();
    host.take_native_aim();
    host
}

/// The frame that carries the commands of the button `press`.
fn asked(kind: &str, press: &str) -> Frame {
    let host = draft(kind);
    let button = target(&host, press);
    let first = [Action::Presented(1), Action::Press(button)];
    let mut frames = replies(host, first.into_iter().chain([Action::End]));
    let at = frames.iter().position(|f| !f.aim.is_empty()).unwrap();
    frames.swap_remove(at)
}

fn selection(editor: &Widget) -> (i32, i32) {
    match editor.downcast_ref::<gtk4::Text>() {
        Some(text) => (text.selection_bound(), text.position()),
        None => {
            let b = editor.downcast_ref::<gtk4::TextView>().unwrap().buffer();
            let bound = b.iter_at_mark(&b.selection_bound()).offset();
            (bound, b.cursor_position())
        }
    }
}

pub(super) struct Shown {
    pub(super) window: Window,
    editors: Rc<native::Editors>,
    pub(super) widgets: HashMap<Target, Native>,
    pub(super) editor: Widget,
    controls: Vec<Control>,
    pub(super) field: Target,
    input: mpsc::Sender<Action>,
    heard: mpsc::Receiver<Action>,
}

impl Shown {
    pub(super) fn new(controls: Vec<Control>) -> Self {
        let (input, heard) = mpsc::channel();
        let c = controls.iter().find(|c| c.kind == Kind::Field).unwrap();
        let field = c.target;
        let (native, editor) = mounted_field(c, input.clone());
        let window = Window::builder().child(&native.widget).build();
        let editors = native::Editors::watch(&window, input.clone());
        editors.register(&native);
        window.present();
        Self {
            window,
            editors,
            widgets: HashMap::from([(field, native)]),
            editor,
            controls,
            field,
            input,
            heard,
        }
    }

    fn run(&self, aim: Vec<(u32, Aimed)>, ack: u64) {
        let aim = bind(aim, &self.controls, false, &self.input);
        run(mount(&self.widgets, &self.editors, aim, ack, &self.input));
    }

    /// Hear what the display has to say about the primary selection.
    pub(super) fn sync(&self) {
        for _ in 0..5 {
            WidgetExt::display(&self.window).sync();
            wait_for_editor_frame(&self.window);
        }
    }

    fn answers(&self) -> Vec<(u32, String)> {
        let answer = |action| match action {
            Action::Selected(ticket, outcome) => Some((ticket, outcome)),
            _ => None,
        };
        self.heard.try_iter().filter_map(answer).collect()
    }
}

/// A window on Wayland cannot own the primary selection before it is active, and GTK collapses
/// the range of a text view that loses it.
#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_selection_answers_once_and_stays_when_the_window_activates() {
    for kind in ["input", "textarea"] {
        let mut frame = asked(kind, "choose");
        let aim = std::mem::take(&mut frame.aim);
        let shown = Shown::new(frame.controls);
        shown.run(aim, 0);
        assert_eq!(shown.answers(), [(1, "selected 5 8".into())], "{kind}");
        semantics::wait_for_focus(&shown.window);
        shown.sync();
        assert_eq!(selection(&shown.editor), (4, 7), "{kind}");
        let step = gtk4::MovementStep::VisualPositions;
        shown
            .editor
            .emit_by_name::<()>("move-cursor", &[&step, &1i32, &false]);
        let moved = selection(&shown.editor);
        assert_eq!(moved.0, moved.1, "{kind}");
        shown.sync();
        assert_eq!(selection(&shown.editor), moved, "{kind}");
        assert!(shown.answers().is_empty(), "{kind}");
        shown.window.close();
    }
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_selection_answers_what_the_field_has_after_the_batch() {
    for kind in ["input", "textarea"] {
        let mut frame = asked(kind, "twice");
        let aim = std::mem::take(&mut frame.aim);
        let mut shown = Shown::new(frame.controls);
        semantics::wait_for_focus(&shown.window);
        shown.run(aim, 0);
        let unavailable = || "unavailable".to_owned();
        assert_eq!(
            shown.answers(),
            [(1, unavailable()), (3, "selected 5 8".into())],
            "{kind}"
        );
        let choose = |offsets| {
            let command = EditorCommand::Range {
                offsets,
                backward: true,
                ticket: 9,
            };
            vec![(shown.field.node, Aimed::Edit(command))]
        };
        let one = |shown: &Shown, aim| {
            shown.run(aim, 0);
            let [(9, outcome)] = &shown.answers()[..] else {
                panic!("one answer");
            };
            outcome.clone()
        };
        assert_eq!(one(&shown, choose([5, 8])), "selected 5 8", "{kind}");
        assert_eq!(one(&shown, choose([5, 99])), "selected 5 13", "{kind}");
        assert_eq!(one(&shown, choose([2, 5])), "unavailable", "in the emoji");
        shown
            .editor
            .emit_by_name::<()>("preedit-changed", &[&"\u{6728}"]);
        assert_eq!(one(&shown, choose([0, 1])), "composing", "{kind}");
        shown.editor.emit_by_name::<()>("preedit-changed", &[&""]);
        settle_composition();
        // Newer than the frame that carries the next command.
        shown.editor.emit_by_name::<()>("insert-at-cursor", &[&"x"]);
        assert_eq!(one(&shown, choose([0, 1])), "unavailable", "{kind}");
        let aim = choose([0, 1]);
        let c = shown.controls.iter_mut().find(|c| c.kind == Kind::Field);
        c.unwrap().enabled = false;
        assert_eq!(one(&shown, aim), "unavailable", "{kind}");
        shown.window.close();
    }
}

/// Marked text stays, so a command cannot take the focus from its field. The other field has none
/// and hears no `compositionend`, after which the app would ask again.
#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_selection_beside_a_composition_is_unavailable() {
    let mut frame = asked("input", "choose");
    let aim = std::mem::take(&mut frame.aim);
    let mut shown = Shown::new(frame.controls);
    let c = shown.controls.iter().find(|c| c.kind == Kind::Field);
    let (other, editor) = mounted_field(c.unwrap(), shown.input.clone());
    let row = gtk4::Box::new(gtk4::Orientation::Vertical, 0);
    shown.window.set_child(None::<&Widget>);
    row.append(&shown.widgets[&shown.field].widget);
    row.append(&other.widget);
    shown.window.set_child(Some(&row));
    shown.editors.register(&other);
    semantics::wait_for_focus(&shown.window);
    editor.grab_focus();
    editor.emit_by_name::<()>("preedit-changed", &[&"\u{6728}"]);
    shown.run(aim, 0);
    assert_eq!(shown.answers(), [(1, "unavailable".into())]);
    assert!(editor.has_focus());
    shown.window.close();
}

/// The app hears each call once, also for a field that is not there and for a number that is no
/// offset. An answer that comes twice counts once.
#[test]
fn seeded_selection_runs_the_action_of_each_call_once() {
    let host = draft("input");
    let twice = target(&host, "twice");
    let answer = |ticket: u32, outcome: &str| Action::Selected(ticket, outcome.into());
    let frames = replies(
        host,
        [
            Action::Presented(1),
            Action::Press(twice),
            answer(1, "unavailable"),
            answer(3, "selected 5 8"),
            answer(3, "selected 0 1"),
            Action::Presented(2),
            Action::Presented(3),
            Action::Presented(4),
            Action::End,
        ],
    );
    let heard = frames.iter().rev().find_map(|f| {
        let shown = f.controls.iter().map(|c| &c.title);
        shown.filter(|t| t.contains(';')).next_back().cloned()
    });
    assert_eq!(
        heard.as_deref(),
        Some("3 unavailable -1 -1;5 unavailable -1 -1;2 unavailable -1 -1;4 selected 5 8;")
    );
}
