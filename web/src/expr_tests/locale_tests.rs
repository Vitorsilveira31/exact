use super::{build, engine_texts, open_engine, Answered, Engine, Question};
use serde_json::{json, Value};

const APP: &str = include_str!("../../../apps/web-fixture/expr/languages.contract");
const TAGS: &str = include_str!("../../../engine/stdlib/src/language_tags.tsv");

#[test]
fn a_page_carries_only_the_language_reader_it_calls() {
    let page = build(APP).unwrap();
    assert!(page.contains("$locale(") && page.contains("function langOf("));
    let without = |call: &str, text: &str| build(&APP.replace(call, text)).unwrap();
    assert!(!without("canonicalLocale(word)", "word").contains("$locale"));
    assert!(!without("langOf(id)", "id").contains("langOf"));
}

/// The engine's answers for each tag and each question, for the page to give as well.
pub(super) fn cases() -> Value {
    use exact_engine_api::{Acknowledgement, Event, Verdict};
    let ids = ["tag", "seen"].map(String::from);
    let mut engine = open_engine(APP);
    let find = |engine: &mut exact_core_engine::CoreEngine, id: &str| {
        let q = Question::Find { test_id: id.into() };
        let Ok(Answered::Node(Some(node))) = engine.sync(q) else {
            panic!("{id}")
        };
        node
    };
    let input = find(&mut engine, "word");
    let tags: Vec<_> = TAGS
        .lines()
        .map(|row| row.split('\t').next().unwrap())
        .collect();
    let tags = tags.into_iter().map(|tag| {
        let text = Event::Text {
            node: input,
            text: tag.into(),
        };
        assert_eq!(engine.post(text), Verdict::Queued);
        json!([tag, engine_texts(&mut engine, &ids)["tag"]])
    });
    let tags: Vec<_> = tags.collect();
    let asked = [
        "quote", "deep", "own", "title", "hidden", "missing", "still", "noted",
    ]
    .map(|id| format!("ask-{id}"));
    let presses = asked.iter().map(String::as_str).chain([
        "clear",
        "ask-quote",
        "ask-deep",
        "open",
        "ask-noted",
    ]);
    let presses: Vec<_> = presses
        .map(|id| {
            // An action reads what was last published.
            if let Some(shown) = engine.take_revision().unwrap() {
                let h = shown.header;
                let shown = Acknowledgement::new(h.session, h.revision, h.generation);
                assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
            }
            let node = find(&mut engine, id);
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            json!([id, engine_texts(&mut engine, &ids)["seen"]])
        })
        .collect();
    json!({"html": build(APP).unwrap(), "ids": ids, "tags": tags, "presses": presses})
}
