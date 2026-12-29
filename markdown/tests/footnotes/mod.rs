use super::*;

#[test]
fn footnotes_ignore_literal_and_split_openers_before_numbering_definitions() {
    let source = "[^orphan]: No references.\n\n`[^code]` and \\[^escaped] and ![^image](u).\n\n> [\n> ^split]\n\n- First[^b]\n\n[^b]: Definition refers[^a].\n\nLater [link[^a]](u) and[^b].\n\n[^a]: A.";
    let styled = style(source, None);
    let notes: Vec<_> = styled
        .footnotes
        .iter()
        .map(|f| {
            (
                f.label.as_str(),
                f.ordinal,
                f.references.len(),
                f.definition.is_some(),
            )
        })
        .collect();
    assert_eq!(
        notes,
        [("b", 1, 2, true), ("a", 2, 2, true), ("orphan", 3, 0, true)]
    );
    for note in &styled.footnotes {
        for &reference in &note.references {
            assert_eq!(utf16(source, reference), format!("[^{}]", note.label));
        }
    }
    assert_eq!(
        style(source, Some(Range::new(0, source.len() as u32))).footnotes,
        styled.footnotes
    );
}

#[test]
fn footnotes_in_later_content_ranges_keep_utf16_positions_and_reference_order() {
    let source =
        "> [\n> ^split]\n> 😀 later[^é]\n\n[^unused]: plain\n[^é]: cites[^tail]\n[^tail]: end";
    let styled = style(source, None);
    let notes: Vec<_> = styled
        .footnotes
        .iter()
        .map(|f| {
            (
                f.label.as_str(),
                f.ordinal,
                f.references.len(),
                f.definition.is_some(),
            )
        })
        .collect();
    assert_eq!(
        notes,
        [
            ("é", 1, 1, true),
            ("tail", 2, 1, true),
            ("unused", 3, 0, true)
        ]
    );
    let reference = styled.footnotes[0].references[0];
    assert_eq!(utf16(source, reference), "[^é]");
    assert_eq!(style(source, Some(reference)).footnotes, styled.footnotes);
}

#[test]
fn many_distinct_footnotes_keep_first_reference_order() {
    for count in [4_000, 16_000] {
        let mut source = String::from("[^unused]: unused\n\n[^f0]: first\n\n");
        for i in (0..count).rev() {
            source.push_str(&format!("[^f{i}] "));
        }
        source.push_str("[^f0]\n\n[^last]: unused last");
        let styled = style(&source, None);
        assert_eq!(styled.footnotes.len(), count + 2);
        assert_eq!(styled.footnotes[0].label, format!("f{}", count - 1));
        assert_eq!(styled.footnotes[count - 1].label, "f0");
        assert_eq!(styled.footnotes[count - 1].references.len(), 2);
        assert_eq!(styled.footnotes[count].label, "unused");
    }
}
