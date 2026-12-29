//! Header buttons, the back command and the guards that stand before it.

use super::*;

#[test]
fn back_follows_cancel_from_a_press_to_one_discard_invocation() {
    for presentation in ["modal", ""] {
        check_cancel(presentation);
    }
}

fn check_cancel(presentation: &str) {
    use exact_engine_api::{DialogAction, DialogCommands, Engine};
    let mut host = presented(
        &r#"routes nav:
  home "/":
    editor "/editor" PRESENTATION
component App:
  state dirty = false
  state locked = true
  state mounted = true
  action toggle:
    mounted = !mounted
  action open:
    nav = push(nav, "/editor")
  action leave:
    nav = back(nav)
  action edit:
    dirty = true
  action unlock:
    locked = false
  view:
    main navigationBack="cancel" navigationKey=`${top(nav).id}`:
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=`${e.id}`:
            button "Open" press=open testId="open"
        if e.name == "editor":
          column navigationKey=`${e.id}` navigationBar="auto":
            header:
              if dirty:
                button "Cancel" id="cancel" testId="cancel" commandfor="discard" command="show-modal" disabled=locked
              else:
                button "Cancel" id="cancel" testId="cancel" press=leave
              h1 "Edit"
              button "Done" press=leave
            button "Edit" press=edit testId="edit"
            button "Unlock" press=unlock testId="unlock"
            button "Toggle" press=toggle testId="toggle"
            if mounted:
              dialog id="discard" testId="discard" aria-label="Discard?":
                text "Discard?"
"#.replace("PRESENTATION", presentation),
    );
    for (step, guards) in [
        ("open", true),
        ("edit", true),
        ("unlock", true),
        ("toggle", false),
        ("toggle", true),
    ] {
        assert_eq!(host.apply(&Op::Press(step)), "(Queued, Accepted)");
        host.apply(&Op::Present);
        let cancel = if guards { host.node("cancel") } else { 0 };
        let entry = host
            .scene
            .entries()
            .into_iter()
            .max_by_key(|(e, _)| e.visit)
            .unwrap()
            .0;
        assert_eq!(entry.back_guarded(), guards, "after {step}");
        assert_eq!(host.scene.row::<Chrome>(entry.node).unwrap().0.back, cancel);
        if step == "edit" {
            assert_eq!(host.apply(&Op::Back), "(Queued, Dropped)");
        }
    }
    // Replace the target on either side of Back in the same publication.
    for back_first in [true, false] {
        let original = host.node("discard");
        if back_first {
            assert_eq!(host.apply(&Op::Back), "(Queued, Accepted)");
        }
        for _ in 0..2 {
            assert_eq!(host.apply(&Op::Press("toggle")), "(Queued, Accepted)");
        }
        if !back_first {
            assert_eq!(host.apply(&Op::Back), "(Queued, Dropped)");
        }
        assert!(host.apply(&Op::Take).starts_with("taken"));
        assert_ne!(host.node("discard"), original);
        assert!(host
            .engine
            .acknowledge_dialogs(host.last.take().unwrap())
            .unwrap()
            .is_empty());
    }
    assert_eq!(host.apply(&Op::Back), "(Queued, Accepted)");
    assert_eq!(host.engine.url(), "/editor");
    assert!(host.apply(&Op::Take).starts_with("taken"));
    let commands = host.engine.acknowledge_dialogs(host.last.unwrap()).unwrap();
    assert_eq!(commands.len(), 1);
    assert_eq!(commands[0].target, host.node("discard"));
    assert_eq!(commands[0].action, DialogAction::ShowModal);
    assert!(host.engine.take_revision().unwrap().is_none());
}

#[test]
fn a_shared_cancel_guards_the_keyed_editor_sheet() {
    use exact_engine_api::{DialogAction, DialogCommands, Engine};
    let source = r#"routes nav:
  home "/":
    editor "/editor" modal
component App:
  state dirty = false
  action edit:
    dirty = true
  action leave:
    nav = back(nav)
  action open:
    nav = push(nav, "/editor")
  view:
    main navigationBack="CONTROL" navigationKey=`${top(nav).id}`:
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}`:
          if e.name == "home":
            button "Edit" press=open testId="open" id="other"
          else:
            button "Edit draft" testId="edit" press=edit
      if dirty:
        button "Cancel" id="shared" commandfor="discard" command="show-modal"
      else:
        button "Cancel" id="shared" press=leave
      dialog id="discard" testId="prompt":
        text "Discard?"
"#;
    let open_sheet = |control: &str| {
        let mut host = presented(&source.replace("CONTROL", control));
        assert_eq!(host.apply(&Op::Press("open")), "(Queued, Accepted)");
        host.apply(&Op::Present);
        assert_eq!(host.apply(&Op::Press("edit")), "(Queued, Accepted)");
        host.apply(&Op::Present);
        let sheet = *host
            .scene
            .entries()
            .into_iter()
            .map(|(entry, _)| entry)
            .find(|entry| entry.modal_group != 0)
            .unwrap();
        assert_ne!(sheet.node, sheet.outlet);
        (host, sheet)
    };
    // A matching control in the covered home visit cannot guard the editor.
    assert!(!open_sheet("other").1.back_guarded());
    let (mut host, sheet) = open_sheet("shared");
    // UIKit posts Back for a guarded swipe and dismisses the group otherwise.
    if sheet.back_guarded() {
        assert_eq!(host.apply(&Op::Back), "(Queued, Accepted)");
    } else {
        host.engine.dismiss_modal(sheet.visit);
    }
    assert_eq!(host.engine.url(), "/editor");
    assert!(host.apply(&Op::Take).starts_with("taken"));
    let commands = host.engine.acknowledge_dialogs(host.last.unwrap()).unwrap();
    assert_eq!(commands.len(), 1);
    assert_eq!(commands[0].target, host.node("prompt"));
    assert_eq!(commands[0].action, DialogAction::ShowModal);
}

#[test]
fn an_inert_ancestor_disables_the_shared_sheet_guard() {
    let mut host = presented(
        r#"routes nav:
  home "/":
    editor "/editor" modal
component App:
  state locked = false
  action open:
    nav = push(nav, "/editor")
  action toggle:
    locked = !locked
  view:
    column inert=locked:
      main navigationBack="cancel":
        for e in stack(nav) key=e.id:
          column navigationKey=`${e.id}`:
            if e.name == "home":
              button "Edit" press=open testId="open"
            else:
              button "Toggle" press=toggle testId="toggle"
        button "Cancel" id="cancel" commandfor="discard" command="show-modal"
        dialog id="discard":
          text "Discard?"
"#,
    );
    for (step, guarded) in [("open", true), ("toggle", false), ("toggle", true)] {
        assert_eq!(host.apply(&Op::Press(step)), "(Queued, Accepted)");
        host.apply(&Op::Present);
        let (sheet, _) = host
            .scene
            .entries()
            .into_iter()
            .find(|(entry, _)| entry.modal_group != 0)
            .unwrap();
        assert_eq!(host.engine.find_active_back_guard().is_some(), guarded);
        assert_eq!(sheet.back_guarded(), guarded);
    }
}

const CANCEL: &str = r#"routes nav:
  home "/"
  editor "/editor"
component App:
  state locked = false
  action lock:
    locked = true
  view:
    main navigationBack="cancel" navigationKey=`${top(nav).id}`:
      button "Cancel" id="cancel" commandfor="discard" command="show-modal" disabled=locked
      button "Lock" testId="lock" press=lock
      dialog id="discard" testId="prompt":
        text "Discard?"
"#;

#[test]
fn a_header_default_survives_validation_and_cancel_replacement() {
    let mut host = presented(include_str!(
        "../../../apps/apple-navigation/sheet-editor/app.contract"
    ));
    for (op, disabled) in [
        (Op::Press("edit"), true),
        (Op::Type("name", "Notes".into()), false),
        (Op::Type("name", "".into()), true),
    ] {
        assert!(host.apply(&op).contains("Accepted"));
        host.apply(&Op::Present);
        let done = host.node("done");
        let item = host.scene.row::<ChromeItem>(done).unwrap().0;
        assert_ne!(item.flags & (1 << 12), 0);
        assert_eq!(item.flags & 2 != 0, disabled);
        let cancel = host.node("cancel");
        let cancel = host.scene.row::<ChromeItem>(cancel).unwrap().0;
        assert_eq!(cancel.flags & (1 << 12), 0);
    }
}

#[test]
fn a_header_search_carries_the_requests_of_its_field_and_scopes() {
    let source = |field: &str, scopes: &str| {
        format!(
            r#"routes nav:
  home "/"
component App:
  state scope = "book"
  action choose(value: string):
    scope = value
  view:
    main navigationKey=`${{top(nav).id}}`:
      for e in stack(nav) key=e.id:
        column navigationKey=`${{e.id}}`:
          header:
            h2 "Words"
            input id="q" type="search" aria-label="Find" testId="find" {field}
            select value=scope change=choose aria-controls="q" aria-label="Search in" toolbarPlacement="search" testId="scopes" {scopes}:
              option "Book" value="book"
          text "Body"
"#
        )
    };
    let late = r#"searchScopeActivation="text-entry""#;
    let stacked = r#"searchBarPlacement="stacked""#;
    let automatic = r#"searchBarPlacement="automatic""#;
    for (field, scopes, bits) in [
        ("", "", [0, 0]),
        ("", late, [0, 1 << 15]),
        (stacked, "", [1 << 16, 0]),
        (automatic, "", [0, 0]),
    ] {
        let mut host = presented(&source(field, scopes));
        let flags = ["find", "scopes"].map(|id| {
            let node = host.node(id);
            host.scene.row::<ChromeItem>(node).unwrap().0.flags & (3 << 15)
        });
        assert_eq!(flags, bits);
    }
}

#[cfg(exact_host_appkit)] // The portable host admits no `toggle`.
#[test]
fn scrolling_popover_receives_its_close_toggle() {
    use exact_engine_api::{Engine, Event, Verdict};
    use exact_scene::{NativeEvent, Target};
    let mut host = presented(
        r#"component App:
  state label = "open"
  action changed(e: ToggleEvent):
    label = e.newState
  view:
    column:
      text label testId="label"
      scroll height=100 popover="auto" id="panel" testId="panel" toggle=changed:
        text "Options"
"#,
    );
    let panel = host.node("panel");
    let generation = host.scene.item(panel).unwrap().node.generation;
    let event = Event::Native {
        target: Target::new(host.scene.header.revision, panel, generation),
        kind: NativeEvent::Toggle,
        value: "open,closed".into(),
        request: 0,
    };
    assert_eq!(host.engine.post(event), Verdict::Queued);
    assert_eq!(host.engine.run(), Verdict::Accepted);
    host.apply(&Op::Present);
    let id = host.node("label");
    let label = host.scene.row::<exact_scene::Text>(id);
    assert_eq!(label.unwrap().1, "closed");
}

#[cfg(exact_host_appkit)]
#[test]
fn a_header_search_reports_its_state_and_closes_by_id() {
    use exact_engine_api::{DialogAction, DialogCommands, Engine, Event, Verdict};
    use exact_scene::{NativeEvent, Target};
    let mut host = presented(
        r#"routes nav:
  home "/"
component App:
  state pad = "never"
  state locked = false
  action lock:
    locked = true
  action changed(e: ToggleEvent):
    pad = `${e.oldState} ${e.newState}`
  action done:
    close("q")
  action other:
    close("done")
  view:
    main navigationKey=`${top(nav).id}`:
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}`:
          header:
            h2 "Words"
            input id="q" type="search" aria-label="Find" testId="find" toggle=changed disabled=locked
          text pad testId="pad"
          button "Done" id="done" testId="done" press=done
          button "Other" testId="other" press=other
          button "Lock" testId="lock" press=lock
"#,
    );
    let find = host.node("find");
    for (value, disabled) in [("closed,open", false), ("open,closed", true)] {
        if disabled {
            assert!(host.apply(&Op::Press("lock")).contains("Accepted"));
            assert!(host.apply(&Op::Present).starts_with("taken"));
        }
        let generation = host.scene.item(find).unwrap().node.generation;
        let target = Target::new(host.scene.header.revision, find, generation);
        let event = Event::Native {
            target,
            kind: NativeEvent::Toggle,
            value: value.into(),
            request: 0,
        };
        assert_eq!(host.engine.post(event), Verdict::Queued);
        assert_eq!(host.engine.run(), Verdict::Accepted);
        assert!(host.apply(&Op::Present).starts_with("taken"));
        let node = host.node("pad");
        let pad = host.scene.row::<exact_scene::Text>(node);
        assert_eq!(pad.unwrap().1, value.replace(',', " "));
    }
    assert!(!host.apply(&Op::Press("other")).contains("Accepted"));
    assert!(host.apply(&Op::Press("done")).contains("Accepted"));
    host.apply(&Op::Take);
    let commands = host.engine.acknowledge_dialogs(host.last.unwrap()).unwrap();
    assert_eq!(commands.len(), 1);
    assert_eq!(
        (commands[0].target, commands[0].action),
        (find, DialogAction::Close)
    );
}

#[test]
fn a_role_names_a_header_button_and_follows_its_action() {
    let editor = include_str!("../../../apps/apple-navigation/sheet-editor/app.contract")
        .replacen(r#""Cancel""#, r#"-exact-button-role="cancel""#, 1)
        .replacen(
            r#""Cancel""#,
            r#"-exact-button-role="close" aria-label="Close Draft""#,
            1,
        )
        .replace(r#""Done""#, r#"-exact-button-role="confirm""#);
    let mut host = presented(&editor);
    for (op, role, words) in [
        (Op::Press("edit"), 1, "0:0:11:Close Draft"),
        (Op::Type("name", "Notes".into()), 2, "0:0:0:"),
        (Op::Type("name", "".into()), 1, "0:0:11:Close Draft"),
    ] {
        assert!(host.apply(&op).contains("Accepted"));
        host.apply(&Op::Present);
        let (cancel, done) = (host.node("cancel"), host.node("done"));
        let (item, spec) = host.scene.row::<ChromeItem>(cancel).unwrap();
        assert_eq!((item.flags >> 13, spec.as_str()), (role, words));
        let (item, spec) = host.scene.row::<ChromeItem>(done).unwrap();
        assert_eq!((item.flags >> 13, spec.as_str()), (3, "0:0:0:"));
    }
}

#[test]
fn queued_back_requires_enabled_mounts() {
    use exact_engine_api::DialogCommands;
    for source in [
        CANCEL.to_owned(),
        CANCEL.replace("disabled", "inert"),
        CANCEL.replace("dialog id", "dialog inert=locked id"),
    ] {
        let mut host = presented(&source);
        assert_eq!(host.apply(&Op::Back), "(Queued, Accepted)");
        assert_eq!(host.apply(&Op::Press("lock")), "(Queued, Accepted)");
        assert!(host.apply(&Op::Take).starts_with("taken"));
        let commands = host.engine.acknowledge_dialogs(host.last.unwrap()).unwrap();
        assert!(commands.is_empty(), "{source}: {commands:?}");
    }
}

#[test]
fn back_fences_a_second_dismissal_until_publication() {
    use exact_engine_api::{Engine, Verdict};
    let mut host = presented(CANCEL);
    assert_eq!(host.apply(&Op::Back), "(Queued, Accepted)");
    assert!(host.engine.has_pending_dialog_show());
    #[cfg(all(exact_canvas_pans, exact_dialogs))]
    assert!(!host.engine.begin_pan_request(false));
    let mut second = host.engine.post_back_fenced(None);
    if second == Verdict::Queued {
        second = host.engine.run();
    }
    assert_eq!(second, Verdict::Dropped);
}

#[test]
fn back_command_selection_uses_the_resolved_action() {
    let required =
        |s: &str| exact_core_plan::dialog_commands_required(&contract::compile(s).unwrap());
    let mixed = CANCEL.replace("show-modal", "Show-Modal");
    let mut host = presented(&mixed);
    assert_eq!(host.apply(&Op::Back), "(Queued, Accepted)");
    let press = CANCEL.replace("disabled=locked", "press=lock");
    let unrelated = CANCEL.replace("id=\"cancel\"", r#"id=(locked ? "first" : "other")"#);
    let possible = CANCEL.replace("id=\"cancel\"", r#"id=(locked ? "first" : "cancel")"#);
    assert!(!required(&press));
    assert!(!required(&unrelated));
    assert!(required(&possible));
}

#[test]
fn back_respects_the_order_of_discard_commands() {
    use exact_engine_api::{
        DialogAction::{Close, ShowModal},
        DialogCommands,
    };
    let source = CANCEL.replace("locked = true", r#"close("discard")"#);
    for (back_first, expected) in [(false, &[ShowModal][..]), (true, &[ShowModal, Close][..])] {
        let mut host = presented(&source);
        let mut steps = [Op::Press("lock"), Op::Back];
        if back_first {
            steps.reverse();
        }
        for op in steps {
            assert_eq!(host.apply(&op), "(Queued, Accepted)");
        }
        assert!(host.apply(&Op::Take).starts_with("taken"));
        let commands = host.engine.acknowledge_dialogs(host.last.unwrap()).unwrap();
        assert_eq!(
            commands.iter().map(|c| c.action).collect::<Vec<_>>(),
            expected
        );
    }
}

#[test]
fn a_press_guard_is_complete_when_bars_are_built() {
    for help in [
        "",
        r#"button "Help" commandfor="discard" command="show-modal""#,
    ] {
        let host = presented(&CANCEL.replace(
            r#"commandfor="discard" command="show-modal" disabled=locked"#,
            &format!("press=lock\n      {help}"),
        ));
        let mut engine = host.engine;
        assert!(!engine.view.sites.modal_back);
        let projection = engine.view.last.as_mut().unwrap();
        let sides = &mut projection.tables.sides;
        let nav = projection.nav.as_mut().unwrap();
        let deferred = nav
            .publish(
                engine.session.as_ref().unwrap().core(),
                &engine.session.as_ref().unwrap().reader(),
                &engine.view.numbers,
                sides,
                &engine.view.entries.pushed,
                &engine.plan,
            )
            .unwrap();
        assert!(deferred.is_empty());
        assert_ne!(sides.chrome.values().next().unwrap().0.back, 0);
    }
}

/// UIKit reports a sheet that was swiped down with `dismiss_modal`.
#[test]
fn a_swiped_picker_returns_nothing_and_opens_again_as_a_new_visit() {
    use exact_engine_api::{Answered, Engine, Question};
    let source = include_str!("../../../apple/tool/tests/navigation/visit_picker.contract");
    let mut host = presented(source);
    let draft = |host: &mut Host| {
        let node = host.node("draft-0");
        match host.engine.sync(Question::Text { node }) {
            Ok(Answered::Texts(texts)) => texts.concat(),
            other => panic!("{other:?}"),
        }
    };
    let typed = Op::Type("title-0", "Unsaved".into());
    assert_eq!(host.apply(&typed), "(Queued, Accepted)");
    assert_eq!(host.apply(&Op::Press("show-0")), "(Queued, Accepted)");
    host.apply(&Op::Present);
    let mut entries = host.scene.entries().into_iter();
    let (sheet, _) = entries.find(|(e, _)| e.modal_group != 0).unwrap();
    let visit = sheet.visit;
    drop(entries);
    let select = host.node("select-1");
    host.engine.dismiss_modal(visit);
    assert_eq!(host.engine.url(), "/");
    // The press was on its way when the sheet left.
    assert_ne!(host.apply(&Op::PressNode(select)), "(Queued, Accepted)");
    assert_eq!(draft(&mut host), "Unsaved / Inbox");
    host.apply(&Op::Present);

    assert_eq!(host.apply(&Op::Press("show-0")), "(Queued, Accepted)");
    host.apply(&Op::Present);
    assert_ne!(host.apply(&Op::PressNode(select)), "(Queued, Accepted)");
    assert_eq!(draft(&mut host), "Unsaved / Inbox");
    assert_eq!(host.apply(&Op::Press("select-2")), "(Queued, Accepted)");
    assert_eq!(host.engine.url(), "/");
    assert_eq!(draft(&mut host), "Unsaved / Travel");
}

#[test]
fn bar_axis_changes_without_replacing_the_action() {
    let mut host = presented(
        r#"routes nav:
  home "/"
component App:
  state reset = false
  action play:
    reset = !reset
  view:
    main navigationKey=`${top(nav).id}`:
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}`:
          header:
            h2 "Review"
            button "12 of 40" testId="count" press=play toolbarPlacement="pinned-trailing" -exact-bar-axis="horizontal-only" -exact-visibility-priority=(reset ? "standard" : "high")
            button "Archive" testId="archive" disabled=true toolbarPlacement="overflow" press=play
          row role="toolbar" toolbarPlacement="bottom":
            button "Play" testId="play" press=play -exact-bar-axis=(reset ? "automatic" : "vertical-preferred") -exact-visibility-priority="low"
"#,
    );
    let archive = host.node("archive");
    let flags = host.scene.row::<ChromeItem>(archive).unwrap().0.flags;
    assert_eq!((flags >> 23 & 3, flags & 2), (2, 2));
    let count = host.node("count");
    assert_eq!(
        host.scene.row::<ChromeItem>(count).unwrap().0.flags >> 23 & 3,
        1
    );
    let play = host.node("play");
    for expected in [2, 0, 2] {
        let axis = |id| (host.scene.row::<ChromeItem>(id).unwrap().0.flags >> 18) & 3;
        assert_eq!((axis(count), axis(play)), (1, expected));
        let priority = |id| (host.scene.row::<ChromeItem>(id).unwrap().0.flags >> 21) & 3;
        assert_eq!((priority(count), priority(play)), (expected, 1));
        assert!(host.apply(&Op::Press("play")).contains("Accepted"));
        host.apply(&Op::Present);
    }
}

#[test]
fn search_tokens_report_ids_in_option_order_without_editing_the_query() {
    use exact_scene::{state, Authored, FormControl, Text};
    let mut host = presented(
        r#"routes nav:
  home "/"
type Token = { id: string, label: string, active: bool }
component App:
  state tokens = [Token(id="a", label="Study", active=true), Token(id="b", label="Study", active=true), Token(id="語", label="Tag", active=false)]
  state query = "海辺"
  state result = ""
  action edit(value: string):
    query = value
  action filters(ids: string[]):
    tokens = tokens.map(t => t with { active: ids.includes(t.id) })
    result = ids.join(",")
  view:
    main navigationKey=`${top(nav).id}`:
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}`:
          header:
            h2 "Words"
            input id="q" type="search" value=query input=edit aria-label="Search" testId="q"
            select multiple change=filters aria-controls="q" toolbarPlacement="search" testId="tokens":
              for t in tokens key=t.id:
                option t.label value=t.id selected=t.active
          text result testId="ids"
"#,
    );
    let tokens = host.node("tokens");
    let query = host.node("q");
    let ids = host.node("ids");
    assert_ne!(
        host.scene.row::<ChromeItem>(tokens).unwrap().0.flags & 1024,
        0
    );
    assert_eq!(host.scene.row::<FormControl>(tokens).unwrap().0.flags, 288);
    let children = &host.scene.item(tokens).unwrap().children;
    for (&child, (id, title)) in
        children
            .iter()
            .zip([("a", "Study"), ("b", "Study"), ("語", "Tag")])
    {
        let value = &host.scene.row::<exact_scene::Label>(child).unwrap().1;
        assert_eq!(value.split('\0').next(), Some(id));
        assert_eq!(host.scene.row::<Text>(child).unwrap().1, title);
    }
    for stale in ["b", "b\0a\0", "absent\0", "a\0a\0"] {
        assert_eq!(
            host.apply(&Op::Type("tokens", stale.into())),
            "(Queued, Dropped)"
        );
    }
    for (wire, expected, flags) in [
        ("b\0", "b", [false, true, false]),
        ("a\0b\0語\0", "a,b,語", [true; 3]),
        ("", "", [false; 3]),
    ] {
        assert_eq!(
            host.apply(&Op::Type("tokens", wire.into())),
            "(Queued, Accepted)"
        );
        host.apply(&Op::Present);
        assert_eq!(host.scene.row::<Text>(query).unwrap().1, "海辺");
        assert_eq!(
            host.scene.row::<Text>(ids).map_or("", |r| r.1.as_str()),
            expected
        );
        let children = &host.scene.item(tokens).unwrap().children;
        assert!(children
            .iter()
            .map(|id| host
                .scene
                .row::<Authored>(*id)
                .is_some_and(|r| r.0.state & state::CHECKED != 0))
            .eq(flags));
    }
}

#[test]
fn search_tokens_allow_one_empty_id_and_refuse_ambiguous_values() {
    let source = r#"component App:
  state other = ""
  state result = ""
  action edit(value: string):
    other = value
  action filters(ids: string[]):
    result = ids.join(",")
  view:
    column:
      input id="q" type="search" value=other input=edit aria-label="Search" testId="q"
      select multiple change=filters aria-controls="q" toolbarPlacement="search" testId="tokens":
        option "Study" value="a" selected=true
        option "Study" value=other selected=false
      text result testId="result"
"#;
    let mut host = presented(source);
    let tokens = host.node("tokens");
    assert_eq!(
        host.apply(&Op::Type("tokens", "a\0\0".into())),
        "(Queued, Accepted)"
    );
    host.apply(&Op::Present);
    let result = host.node("result");
    assert_eq!(host.scene.row::<exact_scene::Text>(result).unwrap().1, "a,");
    assert!(
        host.scene
            .row::<exact_scene::Authored>(tokens)
            .is_some_and(|r| r.0.state & exact_scene::state::HIDDEN != 0),
        "exposed inline picker"
    );
    let results = ["a", "b\0c"].map(|invalid| {
        let mut host = presented(source);
        let edit = host.apply(&Op::Type("q", invalid.into()));
        let next = host.apply(&Op::Take);
        format!("{edit} {next}")
    });
    assert!(
        results
            .iter()
            .all(|r| r.contains("distinct") && r.contains("NUL")),
        "{results:?}"
    );
}

#[test]
fn a_pushed_route_shows_the_title_of_its_back_control() {
    let source = r#"routes nav:
  home "/":
    edit "/edit"
component App:
  state word = "Cancel"
  state shown = true
  action open:
    nav = push(nav, "/edit")
  action leave:
    nav = back(nav)
  action rename:
    word = word == "Cancel" ? "Discard" : (word == "Discard" ? " " : "Cancel")
  action hide:
    shown = !shown
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" ROOT:
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=`${e.id}`:
            header:
              button "Close" id="back" testId="close" press=leave
              h2 "Home"
            button "Open" testId="open" press=open
        else:
          column navigationKey=`${e.id}` ROUTE:
            header:
              button id="back" testId="back" press=leave:
                image "symbol:close"
                text word
              h2 "Edit"
            button "Rename" testId="rename" press=rename
            button "Hide" testId="hide" press=hide
"#;
    let text = r#"navigationBackDisplay="text""#;
    let chosen = r#"navigationBackDisplay=(shown ? "text" : "automatic")"#;
    let title = |host: &mut Host| {
        let back = host.node("back");
        let row = host.scene.row::<ChromeItem>(back);
        row.filter(|(item, _)| item.flags & (1 << 20) != 0)
            .map(|(item, spec)| {
                assert_eq!(item.header, 0, "the bar has no second item for Back");
                spec.clone()
            })
    };
    let open = |source: &str, root: &str, route: &str| {
        let mut host = presented(&source.replace("ROOT", root).replace("ROUTE", route));
        let close = host.node("close");
        let close = host.scene.row::<ChromeItem>(close).unwrap().0;
        assert_eq!(close.flags & (1 << 20), 0, "the first page has no Back");
        assert!(host.apply(&Op::Press("open")).contains("Accepted"));
        host.apply(&Op::Present);
        host
    };
    let cancel = Some("6:Cancel0:0:".to_owned());
    for (root, route, expected) in [
        ("", "", None),
        ("", text, cancel.clone()),
        (text, "", cancel.clone()),
        (text, r#"navigationBackDisplay="automatic""#, None),
        (
            "",
            r#"navigationBackDisplay="text" navigationBar="none""#,
            None,
        ),
    ] {
        assert_eq!(
            title(&mut open(source, root, route)),
            expected,
            "{root} / {route}"
        );
    }
    // An image makes a change to the title refresh the whole button.
    let inline = source
        .replace(
            "header:\n              button id",
            "row:\n              button id",
        )
        .replace(r#"image "symbol:close""#, "");
    for (view, root, route) in [
        (source, "", chosen),
        (source, chosen, ""),
        (inline.as_str(), "", chosen),
    ] {
        let mut host = open(view, root, route);
        for (press, expected) in [
            ("hide", None),
            ("hide", cancel.clone()),
            ("rename", Some("7:Discard0:0:".to_owned())),
            ("rename", Some("0:0:0:".to_owned())),
            ("rename", cancel.clone()),
        ] {
            assert!(host.apply(&Op::Press(press)).contains("Accepted"));
            host.apply(&Op::Present);
            assert_eq!(title(&mut host), expected, "{press}");
        }
    }
}

#[cfg(exact_host_appkit)]
#[test]
fn hidden_window_commands_leave_the_native_toolbar() {
    let mut host = presented(
        r#"component App:
  state step = 0
  action next:
    step = step + 1
  view:
    main:
      row role="toolbar" toolbarPlacement="window" id="mail" display=(step == 2 ? "none" : "flex") testId="bar":
        button "Archive" id="archive" press=next
        button "Share" id="share" press=next display=(step == 1 ? "none" : "flex")
      button "Next" press=next testId="next"
"#,
    );
    let bar = host.node("bar");
    let mut states = Vec::new();
    for step in 0..4 {
        if step != 0 {
            assert!(host.apply(&Op::Press("next")).contains("Accepted"));
            host.apply(&Op::Present);
        }
        states.push((
            host.scene.rows::<ChromeItem>().len(),
            host.scene.row::<exact_scene::Covered>(bar).is_some(),
        ));
    }
    assert_eq!(states, [(2, true), (1, true), (0, false), (2, true)]);
}

#[test]
fn named_bar_actions_keep_their_group_and_disabled_state() {
    use exact_scene::{state, Authored, Label};
    for compact in [false, true] {
        let source = r#"routes nav:
  home "/"
component App:
  state size = 12
  action reset:
    size = 16
  view:
    main navigationKey=`${top(nav).id}`:
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}`:
          header:
            h2 "Reader"
            row role="group" aria-label="Text size" testId="group" PLACEMENT:
              button "Smaller" testId="small" disabled=(size <= 12) press=reset
              button "Reset" testId="reset" press=reset
              button "Larger" testId="large" press=reset
"#
        .replace(
            "PLACEMENT",
            if compact {
                r#"toolbarPlacement="menu""#
            } else {
                ""
            },
        );
        let mut host = presented(&source);
        let group = host.node("group");
        let bits = host.scene.row::<Authored>(group).unwrap().0.state;
        assert_ne!(bits & state::HORIZONTALGROUP, 0);
        assert_eq!(bits & state::COMPACTGROUP != 0, compact);
        assert_eq!(
            host.scene.row::<Label>(group).unwrap().1.as_str(),
            "Text size"
        );
        for id in ["small", "reset", "large"] {
            let node = host.node(id);
            assert_eq!(host.scene.parent(node), Some(group));
            assert_eq!(
                host.scene.row::<ChromeItem>(node).unwrap().0.flags & 2 != 0,
                id == "small"
            );
        }
        assert!(host.apply(&Op::Press("reset")).contains("Accepted"));
        host.apply(&Op::Present);
        let small = host.node("small");
        assert_eq!(host.scene.row::<ChromeItem>(small).unwrap().0.flags & 2, 0);
    }
}
