//! The parser that Zed compiles is the one Tree-sitter builds from `grammar.js`.
//!
//! `EXACT_BLESS=1 cargo test -p exact-zed` writes it.

use std::path::Path;
use tree_sitter_generate::{generate_parser_in_directory, OptLevel};

#[test]
fn committed_parser_matches_the_grammar() {
    let package = Path::new(env!("CARGO_MANIFEST_DIR")).join("../tree-sitter");
    let out = Path::new(env!("CARGO_TARGET_TMPDIR")).join("contract-parser");
    std::fs::create_dir_all(&out).unwrap();
    let grammar = package.join("grammar.js");
    // Version 14 of the parser format also loads in editors with an older Tree-sitter.
    generate_parser_in_directory(
        out.clone(),
        Some(out.clone()),
        Some(grammar),
        14,
        None,
        Some("bun"),
        true,
        OptLevel::default(),
        &mut Vec::new(),
    )
    .unwrap();
    for file in ["parser.c", "tree_sitter/parser.h"] {
        let generated = std::fs::read_to_string(out.join(file)).unwrap();
        let committed = package.join("src").join(file);
        if std::env::var_os("EXACT_BLESS").is_some() {
            std::fs::write(&committed, &generated).unwrap();
        }
        assert!(
            std::fs::read_to_string(&committed).unwrap_or_default() == generated,
            "{file} is stale. Run EXACT_BLESS=1 cargo test -p exact-zed"
        );
    }
}
