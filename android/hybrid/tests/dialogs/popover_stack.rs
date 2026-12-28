//! Which open popovers another one hides.

use super::dialog_tests::{boot_popovers, pump_all};

/// The rule of `showPopover()` and `showModal()` in HTML.
#[test]
fn opening_hides_the_popovers_that_it_does_not_come_from() {
    let source = r#"component App:
  state closed = 0
  action gone:
    closed = closed + 1
  view:
    main:
      for name in ["auto", "other", "hint", "tip", "manual", "ask"] key=name:
        button name popovertarget=name testId=`open-${name}`
      text `Closed ${closed}` testId="closed"
      dialog id="auto" popover="auto" closedby="none" close=gone aria-label="auto":
        button "In" popovertarget="inner" testId="open-inner"
        button "Next" popovertarget="next" testId="open-next"
        button "Ask" commandfor="ask" command="show-modal" testId="modal"
        column id="inner" popover="auto" aria-label="inner"
      column id="next" popover="auto" aria-label="next":
        button "Last" popovertarget="last" testId="open-last"
      column id="last" popover="AUTO" aria-label="last"
      dialog id="other" popover="" close=gone aria-label="other"
      column id="hint" popover="hint" aria-label="hint"
      column id="tip" popover="hint" aria-label="tip"
      column id="manual" popover="manual" aria-label="manual"
      dialog id="ask" aria-label="ask"
"#;
    for (presses, open, closed) in [
        (&["open-auto", "open-other"][..], &["other"][..], 1),
        (&["open-other", "open-auto"], &["auto"], 1),
        (&["open-auto", "open-inner"], &["auto", "inner"], 0),
        (
            &["open-auto", "open-next", "open-last"],
            &["auto", "next", "last"],
            0,
        ),
        (
            &["open-auto", "open-next", "open-inner"],
            &["auto", "inner"],
            0,
        ),
        (
            &["open-auto", "open-next", "open-last", "open-other"],
            &["other"],
            1,
        ),
        (
            &["open-manual", "open-auto", "open-other"],
            &["manual", "other"],
            1,
        ),
        (&["open-auto", "open-manual"], &["auto", "manual"], 0),
        (&["open-auto", "open-hint", "open-tip"], &["auto", "tip"], 0),
        (&["open-hint", "open-auto"], &["auto"], 0),
        (
            &["open-manual", "open-auto", "modal"],
            &["manual", "ask"],
            1,
        ),
    ] {
        let (mut session, mut scene) = boot_popovers(source);
        for (now, name) in presses.iter().enumerate() {
            let node = scene.any_by_test_id(name)[0];
            let generation = scene.nodes[&node].generation;
            assert!(session.press(scene.revision, node, generation, now as u64));
            pump_all(&mut session, &mut scene);
        }
        let tail = scene.dialogs.as_ref().unwrap();
        let title = |id| {
            let row = tail.dialogs.iter().find(|row| row.node == id).unwrap();
            row.title.as_str()
        };
        let shown: Vec<_> = tail.open_stack.iter().map(|&id| title(id)).collect();
        assert_eq!(shown, open, "{presses:?}");
        let count = scene.any_by_test_id("closed")[0];
        assert_eq!(
            scene.texts_under(count),
            [format!("Closed {closed}")],
            "{presses:?}"
        );
    }
}
