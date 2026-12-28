//! Dialogs in the terminal: input over an inert page, `bind`, commands and focus
//! (LLP 1211 D3, LLP 1259.003 "Dialog lifetime").
use exact_scene::Text;
use exact_terminal::{Host, Key, Mode, MouseEvent, MouseKind};

const SRC: &str = r#"component App:
  state pending: string? = none
  state closes = ""
  state sure = false
  state kept = false
  action ask:
    pending = some("A")
  action next:
    pending = some("B")
  action confirm:
    sure = true
  action leave:
    close("remove")
  action keep:
    kept = !kept
  action cancel:
    if kept:
      preventDefault()
  action finish:
    closes = `${closes}${pending ?? "?"}${sure};`
    sure = false
  action edit:
    showModal("plain")
    focus("name")
  action stay:
    preventDefault()
  view:
    column width="100%" height="100%" inert=(pending != none):
      button "Other" id="other"
      button "Ask" id="ask" press=ask
      button "Stay" id="stay" press=stay commandfor="plain" command="show-modal"
      button "Plain" id="plain-open" commandfor="plain" command="show-modal"
      button "Edit" id="edit" press=edit
      text `${pending ?? "none"} ${closes}` id="state"
      dialog id="remove" bind=pending cancel=cancel close=finish width="30ch" height="8lh" aria-label="Remove":
        button "Cancel" id="cancel" commandfor="remove" command="close"
        button "Inert" id="inert" inert=true press=confirm
        button "Disabled" id="disabled" disabled=true commandfor="remove" command="close"
        button "Remove" id="yes" press=confirm commandfor="remove" command="close"
        button "Leave" id="leave" press=leave
        button "Next" id="next" press=next
        button "Keep" id="keep" press=keep
      dialog id="plain" width="30ch" height="3lh" aria-label="Plain":
        button "Request" id="request" commandfor="plain" command="request-close"
        button "Name" id="name"
"#;

struct App(Host);

impl App {
    fn new() -> Self {
        Self::of(SRC)
    }

    fn of(source: &str) -> Self {
        let plan = contract::compile_terminal(source).unwrap_or_else(|e| panic!("{e}"));
        let mut host = Host::boot(plan, "/", (), (), Mode::Fullscreen, 60, 14).unwrap();
        host.frame();
        Self(host)
    }

    fn node(&self, id: &str) -> u32 {
        self.0.find_by_id(id).unwrap()
    }

    fn key(&mut self, name: &'static str) {
        self.0.handle_key(Key::Named(name)).unwrap();
        self.0.frame();
    }

    /// Move the focus to a control with Tab.
    fn tab_to(&mut self, id: &str) {
        for _ in 0..20 {
            if self.0.focused() == Some(self.node(id)) {
                return;
            }
            self.key("Tab");
        }
        panic!("Tab does not reach {id}");
    }

    fn enter(&mut self, id: &str) {
        self.tab_to(id);
        self.key("Enter");
    }

    /// Click the words on the screen, whether or not a control takes the click.
    fn click(&mut self, words: &str) {
        let screen = self.0.frame().grid.text();
        let (row, line) = (screen.lines().enumerate())
            .find(|(_, line)| line.contains(words))
            .unwrap_or_else(|| panic!("{words} is not in\n{screen}"));
        let col = line.find(words).unwrap() as i32;
        let (row, kind) = (row as i32, MouseKind::Down);
        self.0.handle_mouse(MouseEvent { kind, col, row }).unwrap();
        self.0.frame();
    }

    #[track_caller]
    fn is(&self, open: &[&str], focus: &str, state: &str) {
        assert_eq!(self.0.companion().open_modals, open);
        assert_eq!(self.0.focused(), Some(self.node(focus)), "focus on {focus}");
        let text = &self.0.snapshot().row::<Text>(self.node("state")).unwrap().1;
        assert_eq!(text.trim_end(), state.trim_end());
    }
}

#[test]
fn a_bound_dialog_over_an_inert_page_takes_keys_and_clicks_and_returns_the_focus() {
    let mut app = App::new();
    let mut closes = String::new();
    type Close = fn(&mut App);
    let ways: [(Close, &str); 5] = [
        (|app| app.key("Enter"), "Afalse;"),
        (|app| app.click("Cancel"), "Afalse;"),
        (|app| app.key("Escape"), "Afalse;"),
        (|app| app.enter("yes"), "Atrue;"),
        (|app| app.click("Leave"), "Afalse;"),
    ];
    for (close, event) in ways {
        app.enter("ask");
        app.is(&["remove"], "cancel", &format!("A {closes}"));
        let order = ["cancel", "yes", "leave", "next", "keep"].map(|id| app.node(id));
        assert_eq!(app.0.focusable_order(), order);
        // Neither a control of the page nor an inert or disabled one takes a click.
        for words in ["Other", "Inert", "Disabled"] {
            app.click(words);
            app.is(&["remove"], "cancel", &format!("A {closes}"));
        }
        close(&mut app);
        closes.push_str(event);
        app.is(&[], "ask", &format!("none {closes}"));
    }
}

#[test]
fn a_prevented_cancel_keeps_the_dialog_and_its_item() {
    let mut app = App::new();
    app.enter("ask");
    app.enter("keep");
    app.key("Escape");
    app.is(&["remove"], "keep", "A");
    app.enter("keep");
    app.key("Escape");
    app.is(&[], "ask", "none Afalse;");
}

#[test]
fn a_replaced_item_opens_the_dialog_anew_and_returns_the_focus_to_the_page() {
    let mut app = App::new();
    app.enter("ask");
    app.enter("next");
    app.is(&["remove"], "cancel", "B");
    app.key("Enter");
    app.is(&[], "ask", "none Bfalse;");
}

#[test]
fn a_command_opens_and_closes_a_dialog_unless_the_press_prevents_it() {
    let mut app = App::new();
    app.enter("stay");
    app.is(&[], "stay", "none");
    app.enter("plain-open");
    app.is(&["plain"], "request", "none");
    app.key("Enter");
    app.is(&[], "plain-open", "none");
    // The action can choose where the focus goes in the dialog.
    app.enter("edit");
    app.is(&["plain"], "name", "none");
    app.key("Escape");
    app.is(&[], "edit", "none");
}

const EDGES: &str = r#"component App:
  state pending: string? = none
  state log = ""
  state off = false
  state kept = false
  state there = false
  state sealed = false
  state turn = 1
  action ask:
    pending = some("A")
  action finish(answer: string?):
    log = `${log}${pending ?? "?"}${answer ?? "-"};`
    if pending == some("A"):
      pending = some("B")
  action cancel:
    if pending == some("B"):
      pending = some("C")
  action hold:
    if kept:
      preventDefault()
  action keep:
    kept = !kept
  action disable:
    off = true
  action nest:
    showModal("outer")
    showModal("inner")
  action under:
    close("outer")
  action reopen:
    if log == "":
      showModal("again")
    log = `${log}again;`
  action stop:
    preventDefault()
  action refocus:
    close("held")
    focus("last")
  action renew:
    close("held")
  action prepare:
    there = true
  action seal:
    sealed = true
  action remount:
    turn = turn + 1
  action reset:
    log = `${log}reset;`
  view:
    column width="100%" height="100%":
      button "First" id="first"
      button "Ask" id="ask" press=ask
      button "Held" id="held-open" commandfor="held" command="show-modal"
      button "Once" id="once" press=disable disabled=off commandfor="held" command="show-modal"
      button "Nest" id="nest" press=nest
      button "Again" id="again-open" commandfor="again" command="show-modal"
      button "Stop" id="stop" press=stop
      button "Last" id="last"
      button "Prepare" id="prepare" press=prepare commandfor="late" command="show-modal"
      button "Seal" id="seal" press=seal commandfor="sealed" command="show-modal"
      button "Turn" id="turn-open" commandfor="turned" command="show-modal"
      text `${pending ?? "none"} ${log}` id="state"
      dialog id="remove" bind=pending cancel=cancel close=finish width="30ch" height="4lh" aria-label="Remove":
        button "No" id="no" commandfor="remove" command="close"
        button "Yes" id="yes" commandfor="remove" command="close" value="yes"
      dialog id="held" cancel=hold width="30ch" height="4lh" aria-label="Held":
        button "Request" id="request" commandfor="held" command="request-close"
        button "Keep" id="keep" press=keep
        button "Refocus" id="refocus" press=refocus
        button "Renew" id="renew" press=renew commandfor="held" command="show-modal"
      dialog id="again" close=reopen width="30ch" height="3lh" aria-label="Again":
        button "Top" id="top"
        button "Shut" id="shut" commandfor="again" command="close"
      dialog id="outer" width="30ch" height="3lh" aria-label="Outer":
        button "Outer" id="outer-button"
      dialog id="inner" width="30ch" height="3lh" aria-label="Inner":
        button "Inner" id="inner-first"
        button "Under" id="under" press=under
        button "Done" id="done" commandfor="inner" command="close"
      if there:
        dialog id="late" width="30ch" height="3lh" aria-label="Late":
          button "Late" id="late-button"
      dialog id="sealed" inert=sealed width="30ch" height="3lh" aria-label="Sealed":
        button "Sealed" id="sealed-button"
      for n in [turn] key=n:
        dialog id="turned" close=reset width="30ch" height="3lh" aria-label="Turned":
          button "Over" id="over-open" commandfor="over" command="show-modal"
      dialog id="over" width="30ch" height="3lh" aria-label="Over":
        button "Remount" id="remount" press=remount commandfor="turned" command="close"
        button "Away" id="away" commandfor="over" command="close"
"#;

#[test]
fn a_second_question_from_the_close_action_starts_the_focus_anew() {
    let mut app = App::of(EDGES);
    app.enter("ask");
    app.enter("yes");
    app.is(&["remove"], "no", "B Ayes;");
    app.enter("yes");
    app.is(&[], "ask", "none Ayes;Byes;");
}

#[test]
fn a_dialog_that_its_close_action_opens_again_starts_the_focus_anew() {
    let mut app = App::of(EDGES);
    app.enter("again-open");
    app.enter("shut");
    app.is(&["again"], "top", "none again;");
    app.tab_to("shut");
    app.key("Escape");
    app.is(&[], "again-open", "none again;again;");
}

#[test]
fn a_cancel_action_that_asks_again_keeps_the_new_question() {
    let mut app = App::of(EDGES);
    app.enter("ask");
    app.key("Escape");
    app.is(&["remove"], "no", "B A-;");
    app.tab_to("yes");
    app.key("Escape");
    app.is(&["remove"], "no", "C A-;");
}

#[test]
fn a_prevented_cancel_also_stops_request_close() {
    let mut app = App::of(EDGES);
    app.enter("held-open");
    app.enter("keep");
    app.enter("request");
    app.is(&["held"], "request", "none");
    app.enter("keep");
    app.enter("request");
    app.is(&[], "held-open", "none");
}

#[test]
fn a_press_that_disables_its_button_runs_no_command() {
    let mut app = App::of(EDGES);
    app.enter("once");
    assert!(app.0.companion().open_modals.is_empty());
}

#[test]
fn a_dialog_closed_under_another_leaves_the_focus_in_the_top_one() {
    let mut app = App::of(EDGES);
    app.enter("nest");
    app.is(&["outer", "inner"], "inner-first", "none");
    app.enter("under");
    app.is(&["inner"], "under", "none");
    app.enter("done");
    app.is(&[], "nest", "none");
}

#[test]
fn an_action_that_closes_a_dialog_chooses_the_focus() {
    let mut app = App::of(EDGES);
    app.enter("held-open");
    app.enter("refocus");
    app.is(&[], "last", "none");
}

#[test]
fn presses_before_the_next_frame_keep_their_answers() {
    let mut app = App::of(EDGES);
    let press = |app: &mut App, id: &str| {
        let node = app.node(id);
        app.0.press_node(node).unwrap();
    };
    app.tab_to("ask");
    // The answer to one press says nothing about the next.
    press(&mut app, "stop");
    press(&mut app, "ask");
    press(&mut app, "yes");
    app.0.frame();
    app.0.frame();
    app.is(&["remove"], "no", "B Ayes;");
    press(&mut app, "yes");
    app.0.frame();
    app.0.frame();
    app.is(&[], "ask", "none Ayes;Byes;");
}

#[test]
fn a_reload_keeps_the_control_that_opened_a_dialog() {
    let mut app = App::of(EDGES);
    app.enter("held-open");
    app.tab_to("keep");
    let more = "      button \"New\" id=\"new\"\n      button \"New 2\" id=\"new2\"\n      button \"First\"";
    let source = EDGES.replace("      button \"First\"", more);
    let before = app.node("held-open");
    let plan = contract::compile_terminal(&source).unwrap();
    app.0.reload_plan_with_carry(plan).unwrap();
    app.0.frame();
    assert_ne!(app.node("held-open"), before);
    app.is(&["held"], "keep", "none");
    app.key("Escape");
    app.is(&[], "held-open", "none");
}

#[test]
fn a_command_opens_the_dialog_that_its_press_mounts() {
    let mut app = App::of(EDGES);
    app.enter("prepare");
    app.is(&["late"], "late-button", "none");
    app.key("Escape");
    app.is(&[], "prepare", "none");
}

#[test]
fn a_command_opens_no_dialog_that_its_press_makes_inert() {
    let mut app = App::of(EDGES);
    app.enter("seal");
    app.is(&[], "seal", "none");
}

#[test]
fn a_command_closes_the_dialog_that_its_press_mounts_again() {
    let mut app = App::of(EDGES);
    app.enter("turn-open");
    app.enter("over-open");
    app.enter("remount");
    app.is(&["over"], "remount", "none reset;");
    app.enter("away");
    app.is(&[], "turn-open", "none reset;");
}

#[test]
fn a_press_that_closes_a_dialog_which_its_command_opens_starts_the_focus_anew() {
    let mut app = App::of(EDGES);
    app.enter("held-open");
    app.enter("renew");
    app.is(&["held"], "request", "none");
    app.key("Escape");
    app.is(&[], "held-open", "none");
}

#[test]
fn a_focus_that_moves_without_a_scene_change_is_drawn() {
    let source = r#"component App:
  action renew:
    close("d")
    showModal("d")
  view:
    column width="100%" height="100%":
      button "Open" id="open" commandfor="d" command="show-modal"
      dialog id="d" width="30ch" height="3lh" aria-label="D":
        button "Top" id="top"
        button "Renew" id="renew" press=renew
"#;
    let mut app = App::of(source);
    app.enter("open");
    app.tab_to("renew");
    let drawn = app.0.generation;
    app.0.handle_key(Key::Named("Enter")).unwrap();
    assert_eq!(app.0.focused(), Some(app.node("top")));
    assert_ne!(app.0.generation, drawn);
}
