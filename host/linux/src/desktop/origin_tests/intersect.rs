//! Observers in a collection, including a presenter without commands.
use super::*;

#[test]
fn seeded_collection_hears_an_element_in_view_once() {
    let saved = saved_by_controls(
        r#"  action seen(e: IntersectionObserverEntry):
    write notes.add(Note(title=`${e.isIntersecting ? "in" : "out"} ${e.intersectionRatio}`, updatedAt=1))"#,
        // An inert box is in view too.
        r#"column width=40 height=20 inert=true intersect=seen:
          text "Mark""#,
        |list, input| {
            let shown = Action::Presented(list.receipt.id + 1);
            input.send(shown).unwrap();
        },
    );
    assert_eq!(saved, ["in 1"]);
}

#[test]
fn seeded_collection_rechecks_the_next_observer_after_a_layout_change() {
    let saved = saved_by_controls(
        r#"  state shifted = false
  action shift(e: IntersectionObserverEntry):
    shifted = true
  action seen(e: IntersectionObserverEntry):
    write notes.add(Note(title=(e.isIntersecting ? "in" : "out"), updatedAt=1))"#,
        r#"column height=60 overflow="hidden":
          view height=(shifted ? 80 : 20) flex-shrink=0 intersect=shift
          view height=20 flex-shrink=0 intersect=seen"#,
        |list, input| {
            for next in 1..=3 {
                input
                    .send(Action::Presented(list.receipt.id + next))
                    .unwrap();
            }
        },
    );
    assert_eq!(saved, ["out"]);
}

#[test]
fn seeded_collection_scroll_crosses_an_edge_without_a_refill() {
    let root = tempfile::tempdir().unwrap();
    let source = with_controls(
        r#"  state log = ""
  action seen(e: IntersectionObserverEntry):
    log = log + (e.isIntersecting ? "+" : "-")"#,
        r#"text `Seen ${log}`
        list virtualized=true estimated-item-height=20 height=60 testId="sample" flex-shrink=0:
          for i in range(200) key=i:
            row height=20 flex-shrink=0:
              text `Row ${i}`
              if i == 4:
                view width=40 height=20 intersect=seen intersect-margin="0px 0px -1px 0px""#,
    );
    device(
        root.path(),
        &source,
        LaunchUrl::default(),
        |input, pages| {
            let mut show = |log| {
                let frame = wait_for(input, pages, |f| target(f, log).is_some());
                input.send(Action::Presented(frame.receipt.id)).unwrap();
                frame
            };
            let first = show("Seen -");
            let list = first
                .controls
                .iter()
                .find(|c| c.meta.test_id.as_deref() == Some("sample"))
                .unwrap();
            let scroll = |offset| {
                let position = exact_engine_api::ScrollPosition {
                    offset,
                    maximum: 3940.,
                };
                input.send(Action::Scroll(list.target, position)).unwrap();
            };
            let rows = |f: Frame| {
                f.controls
                    .into_iter()
                    .filter(|c| c.title.starts_with("Row "))
                    .map(|c| c.target)
                    .collect::<Vec<_>>()
            };
            scroll(30.);
            let mounted = rows(show("Seen -+"));
            assert!(!mounted.is_empty());
            scroll(19.);
            assert_eq!(rows(show("Seen -+-")), mounted);
            scroll(20.);
            scroll(21.);
            assert_eq!(rows(show("Seen -+-+")), mounted);
        },
    );
}
