//! Edits of a Markdown field lay out only the lines they reach.
use super::*;

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_markdown_edit_keeps_distant_styles_and_rebuilds_one_line() -> Result<()> {
    markdown_edit("*Report* on visits to the museum")
}

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_windows_paths_keep_markdown_edits_local() -> Result<()> {
    markdown_edit(r"*Report* at C:\reports\order_id if 0 < count && price > 2")
}

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_identifiers_keep_markdown_edits_local() -> Result<()> {
    markdown_edit("*Report* for order_id: count * price ~20")
}

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_link_keeps_distant_markdown_edits_local() -> Result<()> {
    markdown_edit("*Report* on visits to the [museum](https://example.org)")
}

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_inline_code_keeps_distant_markdown_edits_local() -> Result<()> {
    markdown_edit("*Report* on visits to the `museum`")
}

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_fenced_code_keeps_markdown_edits_local() -> Result<()> {
    markdown_edit("~~~rust")
}

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_checklist_keeps_markdown_edits_local() -> Result<()> {
    markdown_edit("- [ ] *Report* on visits to the museum")
}

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_headings_keep_unfinished_markdown_edits_local() -> Result<()> {
    markdown_edit("## Museum visits")
}

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_indented_blanks_keep_unfinished_markdown_edits_local() -> Result<()> {
    markdown_edit("Status *pending")
}

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_quoted_blanks_keep_unfinished_markdown_edits_local() -> Result<()> {
    markdown_edit("> Status *pending")
}

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_inline_backticks_leave_markdown_headings_independent() -> Result<()> {
    markdown_edit("## Visiting ```the museum```")
}

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_edits_before_a_distant_fence_stay_local() -> Result<()> {
    markdown_edit("## Visit report")
}

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_closed_fences_keep_markdown_edits_local() -> Result<()> {
    markdown_edit("## Code examples")
}

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_prose_between_tables_keeps_markdown_edits_local() -> Result<()> {
    markdown_edit("## Visit summary")
}

#[cfg(feature = "markdown")]
#[test]
#[ignore = "measure local Markdown edits on a signed-in Windows desktop"]
fn seeded_table_edits_stay_in_their_row() -> Result<()> {
    markdown_edit("Report | Visits")
}

#[cfg(feature = "markdown")]
fn markdown_edit(first_row: &str) -> Result<()> {
    use exact_windows_editor::tsf::{Binding, Motion};
    use std::fmt::Write;

    let _desktop = isolated::enter()?;
    let window = desktop::window()?;
    let hwnd = window.0;
    unsafe {
        SetWindowPos(
            hwnd,
            None,
            0,
            0,
            780,
            550,
            SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE,
        )?;
    }
    desktop::show(hwnd)?;
    let area = RECT {
        left: 14,
        top: 12,
        right: 718,
        bottom: 452,
    };
    let field = Field {
        session: 1,
        generation: 1,
        node: 2,
    };
    let mut source = String::with_capacity(1 << 20);
    writeln!(source, "{first_row:<58}00000").unwrap();
    let table = first_row.contains('|');
    let appendix = first_row == "## Visit report";
    let examples = first_row == "## Code examples";
    let summaries = first_row == "## Visit summary";
    let sections = first_row.starts_with("## ");
    let indented = first_row.ends_with("Status *pending");
    let fenced = first_row.starts_with("~~~");
    let prefix = if first_row.starts_with("- [ ] ") {
        "- [ ] "
    } else if first_row.starts_with("> ") {
        "> "
    } else {
        ""
    };
    let identifiers = first_row.contains("order_id");
    let row = if identifiers {
        first_row.to_owned()
    } else if table {
        "*Report* | Visits".to_owned()
    } else {
        format!("{prefix}*Report* on visits to the museum")
    };
    for i in 1..16384 {
        // Leave an outline after the last example to check that parsing
        // can restart there even without a separating blank line.
        let sample = examples && i < 16384 - 128;
        // Put a table on each side of the edited section.
        let offset = i % 8192;
        if summaries && (4096..4099).contains(&offset) {
            let rows = ["City | Visits", "--- | ---", "~~~ | *two*"];
            writeln!(source, "{:<63}", rows[offset - 4096]).unwrap();
            continue;
        }
        if table && i == 1 {
            writeln!(source, "{:<63}", "--- | ---").unwrap();
            continue;
        }
        if (fenced && i == 16383)
            || (sample && i % 4 == 3)
            || (appendix && matches!(i, 16376 | 16383))
        {
            writeln!(source, "{:<63}", "~~~").unwrap();
            continue;
        }
        if indented && i % 8 == 7 {
            writeln!(source, "{prefix:62}\r").unwrap();
            continue;
        }
        let text = match i % 8 {
            0 | 4 if sample => &row,
            1 | 5 if sample => "~~~rust",
            2 | 6 if sample => "let name = 7;",
            6 if indented => first_row,
            0 if sections => first_row,
            7 if sections => "Status *pending",
            _ => &row,
        };
        writeln!(source, "{text:<58}{i:05}").unwrap();
    }
    assert_eq!(source.len(), 1 << 20);
    let edited = 8192 + usize::from(sections && !examples);
    let point = edited * 64 + prefix.len() + 2;
    let mut doc = Document::new(field, 1, &source).unwrap().with_markdown();
    doc.select(point..point).unwrap();
    let mut view = doc.markdown().unwrap();
    if identifiers {
        assert_eq!(view.context(edited), 8192..8224);
    } else if table {
        assert_eq!(view.context(edited), 8192..8193);
    } else if examples {
        assert_eq!(view.context(16321), 16320..16328);
        assert_eq!(view.context(edited), 8192..8194);
    } else if sections || indented {
        assert_eq!(view.context(edited), 8192..8200);
    }
    let store = Store::multiline(hwnd, doc);
    store.enable_history();
    let _binding = Binding::focus(&store)?;
    let line = Line::interactive(hwnd)?;
    let first = line.draw(&store, area, 96, 0)?;
    assert_eq!(first, 22);
    let pixels = || -> Result<_> {
        unsafe { HideCaret(Some(hwnd))? };
        let image = readback::pixels_across(hwnd, area, area.right - area.left);
        unsafe { ShowCaret(Some(hwnd))? };
        image
    };
    let before = pixels()?;
    let mut samples = Vec::new();
    for i in 0..220 {
        let start = Instant::now();
        store.navigate(Motion::Left, true)?;
        store.insert(if i % 2 == 0 { "X" } else { "R" })?;
        let rebuilt = line.draw(&store, area, 96, 0)?;
        unsafe { GdiFlush().ok()? };
        let elapsed = start.elapsed();
        assert_eq!(rebuilt, 1);
        let edit = store.take_edits();
        assert_eq!(edit.len(), 1);
        assert_eq!(edit[0].replaced, point - 1..point);
        if i == 0 {
            assert!(pixels()? != before);
        }
        if i >= 20 {
            samples.push(elapsed);
        }
    }
    samples.sort_unstable();
    println!(
        "Markdown edit through flush, n=200 p50={:?} p95={:?} max={:?}",
        samples[99], samples[189], samples[199]
    );
    assert!(before == pixels()?);
    store.invalidate_layout();
    assert_eq!(line.draw(&store, area, 96, 0)?, first);
    assert!(before == pixels()?);
    let runs = view.line(edited);
    if fenced {
        assert_eq!(view.context(edited), 8192..8193);
        assert_eq!(runs.len(), 1);
        assert_eq!(runs[0].range, 0..63);
        assert_eq!(runs[0].rgba, 0x126553ff);
    } else {
        assert!(view.context(edited).len() <= 64);
        let start = prefix.len() + 1;
        assert_eq!(
            runs.iter().find(|s| s.italic).unwrap().range,
            start..start + 6
        );
    }
    Ok(())
}
