//! `resize` in a collection, including a presenter without commands.
use super::*;

#[test]
fn seeded_collection_hears_the_first_size_once() {
    let saved = saved_by_controls(
        r#"  action sized(w: number, h: number):
    write notes.add(Note(title=`${w} by ${h}`, updatedAt=1))"#,
        // An inert box has a size too.
        r#"scroll width=40 height=20 padding=2 box-sizing="border-box" inert=true resize=sized:
          text "Mark""#,
        |list, input| {
            for next in 1..=2 {
                let shown = Action::Presented(list.receipt.id + next);
                input.send(shown).unwrap();
            }
        },
    );
    assert_eq!(saved, ["36 by 16"]);
}

/// The write makes the element taller, which it does not hear. The reply puts the height back,
/// which it hears.
#[test]
fn seeded_collection_hears_the_size_that_a_reply_changes() {
    let project = tempfile::tempdir().unwrap();
    let source = with_controls(
        r#"  state heard = ""
  action sized(w: number, h: number):
    let before = heard
    heard = `${before} ${h}`
    if before == "":
      write marked = notes.add(Note(title="Mark", updatedAt=1))"#,
        r#"column width=40 height=(pending(marked) ? 30 : 20) flex-shrink=0 resize=sized
        text heard testId="heard""#,
    );
    device(
        project.path(),
        &source,
        LaunchUrl::default(),
        |input, pages| {
            wait_for(input, pages, |f| {
                f.controls.iter().any(|c| c.title == "20 20")
            });
        },
    );
}
