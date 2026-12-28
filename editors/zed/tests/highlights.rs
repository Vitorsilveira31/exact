//! The colours that `highlights.scm` gives with the committed parser.

use std::path::Path;
use std::process::Command;
use tree_sitter::{Language, Parser, Query, QueryCursor, StreamingIterator};
use tree_sitter_language::LanguageFn;

fn language() -> Language {
    let source = Path::new(env!("CARGO_MANIFEST_DIR")).join("../tree-sitter/src");
    let library = Path::new(env!("CARGO_TARGET_TMPDIR")).join("contract-parser.so");
    let built = Command::new("cc")
        .args(["-shared", "-fPIC", "-I"])
        .arg(&source)
        .arg(source.join("parser.c"))
        .arg("-o")
        .arg(&library)
        .status()
        .unwrap();
    assert!(built.success());
    // SAFETY: The library is the parser just built, and it stays loaded.
    unsafe {
        let library = Box::leak(Box::new(libloading::Library::new(library).unwrap()));
        let function = library.get(b"tree_sitter_contract").unwrap();
        Language::new(LanguageFn::from_raw(*function))
    }
}

/// The words of `source` that are coloured as a tag, with their lines.
fn tags(source: &str) -> Vec<(usize, &str)> {
    let language = language();
    let mut parser = Parser::new();
    parser.set_language(&language).unwrap();
    let tree = parser.parse(source, None).unwrap();
    assert!(!tree.root_node().has_error(), "{}", tree.root_node());
    let query = Query::new(
        &language,
        include_str!("../languages/contract/highlights.scm"),
    )
    .unwrap();
    let mut cursor = QueryCursor::new();
    let mut captures = cursor.captures(&query, tree.root_node(), source.as_bytes());
    let mut found = Vec::new();
    while let Some((matched, index)) = captures.next() {
        let capture = matched.captures()[*index];
        if query.capture_names()[capture.index as usize] == "tag" {
            let line = capture.node.start_position().row + 1;
            found.push((line, &source[capture.node.byte_range()]));
        }
    }
    found
}

#[test]
fn a_word_that_opens_a_block_is_a_tag_with_or_without_its_colon() {
    let source = "\
type Item:
  label: string
component App:
  view:
    column:
      row gap=8:
        text \"a\"
      header: // The top.
        button \"b\" press={ label: 1 }
    section:\r
      list:
";
    assert_eq!(
        tags(source),
        [
            (5, "column"),
            (6, "row"),
            (7, "text"),
            (8, "header"),
            (9, "button"),
            (10, "section"),
            (11, "list"),
        ]
    );
}
