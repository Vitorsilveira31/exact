use super::{build, engine_texts, open_engine, Answered, Engine, Question};
use serde_json::{json, Value};

const HINT: &str = include_str!("../../../apps/web-fixture/expr/graphemes.contract");

#[test]
fn a_literal_prefix_needs_no_browser_helper() {
    let page = |hint: &str| build(&HINT.replace("firstGraphemes(word, shown)", hint)).unwrap();
    assert!(!page(r#"word + firstGraphemes("👩‍💻A", 1)"#).contains("$graphemes"));
    assert!(page("firstGraphemes(word, shown)").contains("$graphemes"));
}

/// Beside the hint, prefixes take a fraction, a count of 0 or less and no number at all,
/// and the word goes through each call that reads Unicode data.
pub(super) fn source() -> String {
    HINT.replace(
        "      button",
        "      text firstGraphemes(word, (shown - 2) * 1.9) testId=\"fraction\"\n      \
         text firstGraphemes(word, (shown - 1) / (shown - 1) * -1) testId=\"none\"\n      \
         text word.normalize() testId=\"nfc\"\n      \
         text word.normalize(\"NFKD\") testId=\"nfkd\"\n      \
         text foldAccents(word) testId=\"fold\"\n      \
         text graphemes(word).map(g => `${g.index}:${g.segment.length}:${isIdeographic(g.segment)}`).join(\" \") testId=\"parts\"\n      button",
    )
}

/// The engine's texts after each edit, for the page to show after the same edit.
pub(super) fn cases() -> Value {
    use exact_engine_api::{Event, Verdict};
    let ids = ["hint", "fraction", "none", "nfc", "nfkd", "fold", "parts"].map(String::from);
    let source = source();
    let mut engine = open_engine(&source);
    let [input, more] = ["word", "more"].map(|id| {
        let q = Question::Find { test_id: id.into() };
        let Ok(Answered::Node(Some(node))) = engine.sync(q) else {
            panic!("{id}")
        };
        node
    });
    let words = [
        "がく",
        "か\u{3099}く",
        "👩‍💻A",
        "",
        "🇯🇵🇫🇷🇮",
        "👨‍👩‍👧‍👦👍🏽",
        "\u{1112}\u{1161}\u{11ab}글",
        "क्षि\u{200d}क",
        "e\u{301}\u{302}x",
        "plain",
        "ｶﾞ ﬁ Å",
        "葛\u{e0100}か\u{3099}𠮷葛",
        "Việt ßøł 한\u{301}",
    ];
    let mut turns = Vec::new();
    for _ in 1..=3 {
        let hints = words.map(|word| {
            let text = Event::Text {
                node: input,
                text: word.into(),
            };
            assert_eq!(engine.post(text), Verdict::Queued);
            json!([word, engine_texts(&mut engine, &ids)])
        });
        turns.push(json!(hints));
        assert_eq!(engine.post(Event::Press { node: more }), Verdict::Queued);
    }
    json!({"html": build(&source).unwrap(), "ids": ids, "turns": turns})
}
