//! The work of dialogs: their order, and the plans and changes that look for none.

use super::*;

#[test]
fn dialog_commands_follow_action_order_across_closes_and_reopens() {
    use crate::failure_tests::{Host, Op};
    use exact_engine_api::{
        DialogAction::{Close, ShowModal},
        DialogCommands,
    };

    let plan = contract::compile(
        r#"component App
  action cycle
    close("editor")
    showModal("editor")
    showModal("other")
    close("other")
    close("other")
  view
    column
      button press=cycle testId="cycle"
        text "Reopen"
      dialog id="editor" testId="editor"
        text "Edit"
      dialog id="other" testId="other"
        text "Details"
"#,
    )
    .unwrap();
    let mut host = Host::new(&plan);
    assert!(host.engine.select_dialog_commands().unwrap());
    host.apply(&Op::Open("/"));
    assert!(host.apply(&Op::Present).starts_with("taken"));
    let editor = host.node("editor");
    let other = host.node("other");
    for open in [true, false] {
        host.engine.set_presented_dialogs(if open {
            std::slice::from_ref(&editor)
        } else {
            &[]
        });
        host.apply(&Op::Press("cycle"));
        let revision = host.engine.take_revision().unwrap().unwrap();
        host.scene.apply(&revision).unwrap();
        let h = revision.header;
        let ack = Acknowledgement::new(h.session, h.revision, h.generation);
        let commands = host.engine.acknowledge_dialogs(ack).unwrap();
        let expected = [
            (editor, Close),
            (editor, ShowModal),
            (other, ShowModal),
            (other, Close),
        ];
        let actual: Vec<_> = commands.iter().map(|c| (c.target, c.action)).collect();
        assert_eq!(actual, expected[usize::from(!open)..]);
    }
}

#[test]
fn only_a_plan_with_a_bound_dialog_looks_for_one() {
    use crate::failure_tests::{Host, Op};
    use exact_engine_api::DialogCommands;
    use exact_scene::NativeEvent;

    for bind in [false, true] {
        let attr = if bind { "bind=item " } else { "" };
        let plan = contract::compile(&format!(
            r#"component App
  state item: string? = none
  state closes = 0
  action ask
    item = some("A")
    showModal("editor")
  action finish
    closes = closes + 1
  view
    column
      button press=ask testId="ask"
        text "Ask"
      dialog id="editor" {attr}close=finish testId="editor"
        text "Edit"
      text `${{closes}}`
"#
        ))
        .unwrap();
        let mut host = Host::new(&plan);
        assert!(host.engine.select_dialog_commands().unwrap());
        host.apply(&Op::Open("/"));
        assert!(host.apply(&Op::Present).starts_with("taken"));
        let editor = host.node("editor");
        host.apply(&Op::Press("ask"));
        let revision = host.engine.take_revision().unwrap().unwrap();
        host.scene.apply(&revision).unwrap();
        let h = revision.header;
        let ack = Acknowledgement::new(h.session, h.revision, h.generation);
        assert!(!host.engine.acknowledge_dialogs(ack).unwrap().is_empty());
        host.engine.set_presented_dialogs(&[editor]);
        host.engine.set_presented_dialogs(&[]);
        let generation = host.scene.item(editor).unwrap().node.generation;
        let target = exact_scene::Target::new(h.revision, editor, generation);
        let close = exact_engine_api::Event::Native {
            target,
            kind: NativeEvent::Close,
            request: 0,
            value: String::new(),
        };
        assert_eq!(host.engine.post(close), Verdict::Queued);
        assert_eq!(host.engine.run(), Verdict::Accepted);
        let checks = host.engine.view.dialogs.bind_checks.get();
        assert_eq!(checks > 0, bind, "{checks} lookups");
    }
}

#[cfg(exact_host_appkit)]
#[test]
fn list_changes_do_not_compare_the_window_for_an_unrelated_dialog() {
    use crate::failure_tests::{Host, Op};
    let mut counts = Vec::new();
    for retained in [8, 160] {
        let plan = contract::compile(&format!(
            r#"component App
  state count = 0
  state extra = false
  state title = "Commands"
  state details = false
  state menu = true
  action rename
    title = "Help"
  action expand
    details = !details
  action toggle
    menu = !menu
  action advance
    count = count + 1
  action swap
    extra = !extra
  action aim
    count = 0
  view
    column
      button press=advance testId="advance"
        text "Next"
      button press=swap testId="swap"
        text "Toggle"
      button press=rename testId="rename"
        text "Rename"
      button press=expand testId="expand"
        text "Details"
      button press=toggle testId="toggle"
        text "Menu"
      column width=200 height=40 contextmenu=aim contextPopover="menu"
        if extra
          row background-color="red"
            text "Unread" color="white"
            text "Today" color="yellow"
      dialog id="help"
        text title
        if details
          text "More commands"
      if menu
        column id="menu" popover="auto" role="menu"
          button press=aim popovertarget="menu" popovertargetaction="hide"
            text "Reset"
{}      row contextmenu=aim contextPopover="menu" background-color=(count == 1 ? "red" : "blue")
        text `Thread ${{count}}`
      if extra
        row contextmenu=aim contextPopover="menu"
          text "Another thread"
"#,
            "      text \"retained\"\n".repeat(retained)
        ))
        .unwrap();
        let mut expected = Vec::new();
        for full in [true, false] {
            let mut host = Host::new(&plan);
            host.apply(&Op::Open("/"));
            assert!(host.apply(&Op::Present).starts_with("taken"));
            assert!(host.engine.view.sites.dialogs);
            assert!(host.engine.view.scene.acknowledged_tables().is_none());
            if full {
                host.engine.tests.seed = Seed::FullProjection;
            }
            let mut work = Vec::new();
            let steps = [
                ("advance", 2),
                ("swap", 3),
                ("advance", 3),
                ("swap", 2),
                ("rename", 2),
                ("expand", 2),
                ("toggle", 0),
                ("swap", 0),
                ("toggle", 3),
                ("swap", 2),
            ];
            for (index, (op, menus)) in steps.into_iter().enumerate() {
                host.engine
                    .view
                    .last
                    .as_mut()
                    .unwrap()
                    .dialogs
                    .refuse_rebuild = !full && matches!(op, "advance" | "swap");
                // A live design edit discards the projection before the next walk.
                if !full && op == "rename" && retained == 8 {
                    host.engine.view.last = None;
                }
                host.apply(&Op::Press(op));
                let before = host.engine.table_work().unwrap();
                let mut revision = host.engine.take_revision().unwrap().unwrap();
                host.scene.apply(&revision).unwrap();
                let h = revision.header;
                let ack = Acknowledgement::new(h.session, h.revision, h.generation);
                assert_eq!(host.engine.acknowledge(ack), Verdict::Accepted);
                revision.header.generation = 0;
                if full {
                    expected.push(revision);
                } else {
                    assert_eq!(revision, expected[index]);
                }
                assert_eq!(host.scene.tables().sides.context_menus.len(), menus);
                let after = host.engine.table_work().unwrap();
                let compared = after.entries_compared - before.entries_compared;
                println!("{op}, {retained} retained, full {full}: {compared} entries");
                in_place_equals_rebuild(&mut host.engine);
                if matches!(op, "advance" | "swap") {
                    assert!(
                        host.engine.view.scene.acknowledged_tables().is_none(),
                        "{op} retained a second copy of the projection"
                    );
                    assert!(host.engine.view.scene.based());
                    work.push(compared);
                }
            }
            counts.push(work);
        }
    }
    assert_ne!(
        counts[0], counts[2],
        "full comparisons must expose the extra rows"
    );
    assert_eq!(counts[1], counts[3], "unrelated rows entered the delta");
}
