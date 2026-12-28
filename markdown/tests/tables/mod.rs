//! A pipe table's cells are separate inline runs within one source paragraph.

use super::*;

#[test]
fn links_in_table_cells_keep_their_targets_and_source_ranges() {
    let source = "| 🌲 | [**map**](https://example.org/m) |\r\n\
                  | :- | -: |\r\n\
                  | a \\| b | https://example.org/x|";
    let runs = pieces(source);
    assert_eq!(
        spoken(&runs),
        "| 🌲 | map |\r\n| :- | -: |\r\n| a | b | https://example.org/x|"
    );
    let links: Vec<_> = runs.iter().filter(|p| p.role == Role::Link).collect();
    assert_eq!(links.len(), 2);
    let map = links[0];
    assert_eq!(map.text, "map");
    assert_eq!(map.weight, 700);
    assert_eq!(map.href, "https://example.org/m");
    let range = map.source.unwrap();
    assert_eq!(utf16(source, range), "map");
    assert_eq!(selection(source, range).link, map.href);
    assert_eq!(links[1].href, "https://example.org/x");
    assert_eq!(utf16(source, links[1].source.unwrap()), links[1].text);
    assert!(style(source, Some(range)).hidden.is_empty());
}

#[test]
fn a_link_cannot_span_table_cells_or_rows() {
    let source = "| [a | b](x) |\n| - | - |\n| c | [d |\n| e](y) | `[f](z)` |";
    assert!(style(source, None).links.is_empty());
    assert_eq!(spoken(&pieces(source)), source.replace('`', ""));
}

#[test]
fn footnotes_in_table_cells_keep_document_order() {
    let source = "a | b\n- | -\n[^y] | [^x]\n\nRef[^y]\n\n[^x]: X\n[^y]: Y";
    let refs = style(source, None).footnotes;
    assert_eq!(refs.len(), 2);
    assert_eq!(refs[0].label, "y");
    assert_eq!(refs[0].references.len(), 2);
    assert_eq!(refs[1].label, "x");
}

/// The table cell `cell` as each reader shows it: in a whole document, as a
/// single styled row, and apart from its table.
fn shown(cell: &str) -> String {
    let source = format!("| h |\n| - |\n| {cell} |");
    let hide = |source: &str, hidden: &[Range]| {
        let mut units: Vec<u16> = source.encode_utf16().collect();
        for r in hidden.iter().rev() {
            units.drain(r.start as usize..r.end as usize);
        }
        String::from_utf16(&units).unwrap()
    };
    let whole = plain(&source);
    let text = whole.strip_prefix("| h |\n| - |\n| ").unwrap();
    let text = text.strip_suffix(" |").unwrap().to_owned();
    assert_eq!(spoken(&pieces(&source)), whole);
    assert_eq!(hide(&source, &style(&source, None).hidden), whole);
    let segments = segments(&source, 0);
    let [Segment::Table { rows }] = segments.as_slice() else {
        panic!("{segments:?}");
    };
    assert_eq!(rows[1], [cell]);
    assert_eq!(plain_cell(rows[1][0]), text);
    assert_eq!(spoken(&pieces_cell(rows[1][0], &Atoms::default())), text);
    let styled = style_cell(rows[1][0], &Atoms::default());
    assert_eq!(hide(rows[1][0], &styled.hidden), text);
    assert!(styled.replaced.is_empty());
    let kinds: Vec<_> = styled.paragraphs.iter().map(|p| &p.kind).collect();
    assert_eq!(kinds, [&ParagraphKind::Body]);
    text
}

#[test]
fn a_cell_holds_no_block_syntax() {
    for (cell, text) in [
        ("# h", "# h"),
        ("- x", "- x"),
        ("> q", "> q"),
        ("1. x", "1. x"),
        ("- [ ] x", "- [ ] x"),
        ("---", "---"),
        ("~~~", "~~~"),
        ("# **h** `c`", "# h c"),
        ("- *x* [y](z)", "- x y"),
        (r"> \* a\|b", "> * a|b"),
        ("", ""),
    ] {
        assert_eq!(shown(cell), text, "{cell}");
    }
    let runs = pieces_cell("# **h**", &Atoms::default());
    let looks: Vec<_> = runs.iter().map(|p| (&*p.text, p.weight, p.scale)).collect();
    assert_eq!(looks, [("# ", 0, 1.0), ("h", 700, 1.0)]);
}

// Each expected text is what GitHub's renderer shows (GFM §4.10, example 200).
#[test]
fn an_escaped_pipe_is_a_pipe_everywhere_in_a_cell() {
    for (cell, text) in [
        (r"`a \|\| b`", "a || b"),
        (r"`\|`", "|"),
        (r"` \| `", "|"),
        (r"`` `\|` ``", "`|`"),
        (r"**`a\|b`**", "a|b"),
        (r"🌲 `a\|b`", "🌲 a|b"),
        // Only the backslash next to the pipe goes.
        (r"`a\\|b`", r"a\|b"),
        (r"`a\\\|b`", r"a\\|b"),
        (r"x\\|y", "x|y"),
        (r"x\\\|y", r"x\|y"),
        (r"`a\nb\`", r"a\nb\"),
        (r"<https://e.org/a\b>", r"https://e.org/a\b"),
        (r"<https://e.org/a\|b>", "https://e.org/a|b"),
        (r"<a\|b@example.org>", "a|b@example.org"),
        (r"https://e.org/a\|b", "https://e.org/a|b"),
        (r"https://e.org/a\|", "https://e.org/a|"),
        // Apart from its table, a cell that is one figure still reads as the cell.
        (r"https://youtu.be/a?b=c\|d", "https://youtu.be/a?b=c|d"),
        (r"<https://youtu.be/a?b=c\|d>", "https://youtu.be/a?b=c|d"),
        (r"![a\|b](c.png)", "a|b"),
        (r"![a\\|b](c.png)", "a|b"),
    ] {
        assert_eq!(shown(cell), text, "{cell}");
    }
}

#[test]
fn an_escaped_pipe_in_code_keeps_its_backslash_outside_a_table() {
    for source in [r"`a \| b`", r"<https://e.org/a\|b>", r"https://e.org/a\|b"] {
        let text = source.trim_matches(['`', '<', '>']);
        assert_eq!(plain(source), text);
        assert_eq!(spoken(&pieces(source)), text);
    }
}

#[test]
fn an_escaped_pipe_in_a_cell_keeps_source_ranges_and_leaves_link_targets() {
    let source = "| 🌲 `a \\| b` | <https://e.org/a\\|b> | <a\\|b@example.org> |\n| - | - | - |";
    let runs = pieces(source);
    let code: Vec<_> = runs.iter().filter(|p| p.text == "| b").collect();
    assert_eq!(code.len(), 1);
    assert_eq!(utf16(source, code[0].source.unwrap()), "| b");
    let mut targets: Vec<_> = runs.iter().map(|p| p.href.as_str()).collect();
    targets.retain(|h| !h.is_empty());
    targets.dedup();
    assert_eq!(targets, ["https://e.org/a|b", "mailto:a|b@example.org"]);
    // An editor shows the whole source of the table that the selection touches.
    assert!(style(source, Some(Range::caret(6))).hidden.is_empty());
    let row = source.lines().next().unwrap();
    assert!(style_table_row(row).hidden.is_empty());
}

#[test]
fn a_link_target_in_a_cell_loses_the_backslashes_of_its_pipes() {
    for (cell, target) in [
        (r"[a](/b\|c)", "/b|c"),
        (r"[a](/b\\|c)", "/b|c"),
        (r"[a](</b\\|c>)", "/b|c"),
        (r"[a](/b\\\|c)", r"/b\|c"),
        (r"https://youtu.be/a?b=c\|d", "https://youtu.be/a?b=c|d"),
    ] {
        let source = format!("| h |\n| - |\n| {cell} |");
        for pieces in [pieces(&source), pieces_cell(cell, &Atoms::default())] {
            let mut targets: Vec<_> = pieces.iter().map(|p| p.href.as_str()).collect();
            targets.retain(|h| !h.is_empty());
            targets.dedup();
            assert_eq!(targets, [target], "{cell}");
        }
    }
}
