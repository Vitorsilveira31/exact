//! The grammars in `editors/` are what the compiler tables generate (LLP 1209.009 D3).
//!
//! `EXACT_BLESS=1 cargo test -p contract-lower --test editor_grammars` writes them.

use contract_lower::editor_grammar as grammar;
use std::path::Path;

fn files() -> [(&'static str, String); 3] {
    let textmate = serde_json::to_string_pretty(&grammar::generate_textmate_grammar()).unwrap();
    [
        ("vscode/contract.tmLanguage.json", textmate + "\n"),
        (
            "tree-sitter/grammar.js",
            grammar::generate_treesitter_grammar(),
        ),
        (
            "zed/languages/contract/highlights.scm",
            grammar::generate_treesitter_highlights(),
        ),
    ]
}

/// The files whose committed text is not the generated one.
fn stale(committed: impl Fn(&str, &str) -> String) -> Vec<&'static str> {
    let differs = |(name, text): &(&str, String)| {
        let found = committed(name, text);
        if name.ends_with(".json") {
            // Another package in the build can change the order of the keys.
            let json = |text: &str| serde_json::from_str::<serde_json::Value>(text).ok();
            json(&found) != json(text)
        } else {
            found != *text
        }
    };
    files().into_iter().filter(differs).map(|f| f.0).collect()
}

#[test]
fn committed_grammars_match_the_compiler_tables() {
    let read = |name: &str, generated: &str| {
        let editors = Path::new(env!("CARGO_MANIFEST_DIR")).join("../../editors");
        if std::env::var_os("EXACT_BLESS").is_some() {
            std::fs::write(editors.join(name), generated).unwrap();
        }
        std::fs::read_to_string(editors.join(name)).unwrap_or_default()
    };
    assert_eq!(
        stale(read),
        [""; 0],
        "Run EXACT_BLESS=1 cargo test -p contract-lower --test editor_grammars. If grammar.js \
         changes, build its parser too: EXACT_BLESS=1 cargo test -p exact-zed"
    );
}

#[test]
fn seeded_missing_words_are_refused() {
    let without = |word: &str| stale(|_, generated| generated.replacen(word, "", 1));
    assert_eq!(
        without("blockquote"),
        [
            "vscode/contract.tmLanguage.json",
            "zed/languages/contract/highlights.scm"
        ]
    );
    assert_eq!(without("\"===\", "), ["tree-sitter/grammar.js"]);
}
