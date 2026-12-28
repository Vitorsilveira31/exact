use super::meter_text;
use crate::failure_tests::{Host, Op};
use exact_engine_api::Engine;

#[test]
fn the_words_of_a_meter_fill_only_an_absent_text() {
    let plan = contract::compile(
        r#"component App:
  view:
    column:
      box role="meter" aria-valuenow=6 aria-valuetext="On track" testId="words"
      box role="meter" aria-valuenow=6 aria-valuetext="" testId="empty"
"#,
    )
    .unwrap();
    let mut host = Host::new(&plan);
    host.engine.open("/").unwrap();
    host.apply(&Op::Present);
    for (name, words) in [("words", Some("On track")), ("empty", None)] {
        let node = host.node(name);
        let set = host.engine.properties(node).unwrap().carried();
        let read = |text: Option<&str>| meter_text(text.map(Into::into), set.as_deref()).unwrap();
        assert_eq!(read(None).as_deref(), words, "{name}");
        // An empty text marks a paragraph that AppKit reads as one selection.
        for held in ["", "Notes"] {
            assert_eq!(read(Some(held)).as_deref(), Some(held), "{name}");
        }
    }
}
