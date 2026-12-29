//! Actions of a collection's window that await a motion.
use super::*;

const DECK: &str = r##"type Note = {
  id: string,
  title: string,
}
collection notes: Note key id origin:
  order (id)
component Notebook:
  state away = false
  state ended = 0
  action go:
    away = true
    motion("card", then=count)
  action undo:
    away = false
  action count:
    ended = ended + 1
  view:
    column width=400 height=300:
      button "Go" press=go
      button "Undo" press=undo
      text `Ended ${ended}`
      box id="card" width=48 height=48 opacity=(away ? 0 : 1) transition="opacity 1s linear"
      list virtualized=true height=96 estimated-item-height=48:
        for n in notes:
          row height=48:
            text n.title
"##;

#[test]
fn a_collection_runs_the_action_after_the_motion_and_not_after_an_undo() {
    let project = tempfile::tempdir().unwrap();
    device(project.path(), DECK, Default::default(), |input, pages| {
        let first = wait_for(input, pages, |f| target(f, "Go").is_some());
        let presented = Action::Presented(first.receipt.id);
        input.send(presented).unwrap();
        let [go, undo] = ["Go", "Undo"].map(|title| target(&first, title).unwrap());
        let ended = |f: &Frame, n: usize| {
            let title = format!("Ended {n}");
            f.controls.iter().any(|c| c.title == title.as_str())
        };
        let press = |button| input.send(Action::Press(button)).unwrap();
        let end = |ticket, finished, revision| {
            let ended = worker::Ended {
                ticket,
                finished,
                revision,
            };
            input.send(Action::Moved(ended)).unwrap();
        };
        let follow = |pages: &mut Pages, starts: bool| {
            let revision = Cell::new(0);
            let asked = wait_for(input, pages, |f| {
                revision.set(revision.get().max(f.receipt.revision));
                !f.motions.is_empty()
            });
            let [(ticket, node)] = asked.motions[..] else {
                panic!("{:?}", asked.motions);
            };
            assert_eq!(node != 0, starts);
            (ticket, revision.get())
        };
        press(go);
        let (ticket, revision) = follow(pages, true);
        end(ticket, true, revision);
        let shown = wait_for(input, pages, |f| ended(f, 1));
        input.send(Action::Presented(shown.receipt.id)).unwrap();
        // It changes nothing, so no revision starts a motion.
        press(go);
        let (ticket, _) = follow(pages, false);
        end(ticket, true, shown.receipt.revision);
        let shown = wait_for(input, pages, |f| ended(f, 2));
        input.send(Action::Presented(shown.receipt.id)).unwrap();
        press(undo);
        press(go);
        let (ticket, revision) = follow(pages, true);
        // The motion ends before the window shows the undo.
        press(undo);
        end(ticket, true, revision);
        press(go);
        let (ticket, revision) = follow(pages, true);
        end(ticket, true, revision);
        wait_for(input, pages, |f| {
            assert!(!ended(f, 4));
            ended(f, 3)
        });
    });
}
