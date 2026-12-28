//! Character references (CommonMark 0.31.2 §2.5) read as their characters.

use super::*;

fn drawn(source: &str) -> String {
    let runs = spoken(&pieces(source));
    assert_eq!(runs, plain(source), "{source}");
    runs
}

fn href(source: &str) -> String {
    let runs = pieces(source);
    let link = runs.iter().find(|p| p.role == Role::Link);
    link.unwrap_or_else(|| panic!("no link in {source}"))
        .href
        .clone()
}

/// GitHub's Markdown API gives each of these answers.
#[test]
fn references_read_as_github_reads_them() {
    for (source, text) in [
        ("Use &lt;div&gt; here", "Use <div> here"),
        ("Tom &amp; Jerry", "Tom & Jerry"),
        ("&copy; 2026 &mdash; done", "© 2026 — done"),
        ("&#39;a&#x27; &#X27;b&quot; &apos;", "'a' 'b\" '"),
        ("&hellip;&ndash;&lsquo;&rsquo;&ldquo;&rdquo;", "…–‘’“”"),
        ("&bull;&middot;&times;&deg;&laquo;&raquo;", "•·×°«»"),
        ("&larr;&rarr;&euro;&pound;&trade;&reg;", "←→€£™®"),
        ("**&lt;b&gt;** ~~&lt;~~ *&nbsp;a*", "<b> < \u{a0}a"),
        ("# Q&amp;A", "Q&A"),
        ("[Tom &amp; J](u)", "Tom & J"),
        // A character that was read starts no second reference.
        ("&amp;lt; &#38;lt;", "&lt; &lt;"),
        // These stay as written.
        ("`&lt;` `` &amp; ``", "&lt; &amp;"),
        (r"\&lt;", "&lt;"),
        ("&nosuch; AT&T a&b; &;", "&nosuch; AT&T a&b; &;"),
        (
            "&amp &Amp; &#; &#x; &#+1; &#xg;",
            "&amp &Amp; &#; &#x; &#+1; &#xg;",
        ),
    ] {
        assert_eq!(drawn(source), text, "{source}");
    }
    let fence = "```\n&lt;\n```";
    assert_eq!(spoken(&pieces(fence)), "&lt;");
}

#[test]
fn a_reference_never_makes_markdown() {
    for (source, text) in [
        ("&#42;a&#42;", "*a*"),
        ("&#126;&#126;a&#126;&#126;", "~~a~~"),
        ("&#96;x&#96;", "`x`"),
        ("&#35; no", "# no"),
        ("&#45; no", "- no"),
        ("1&#46; no", "1. no"),
        ("&gt; no", "> no"),
        ("&#91;x](y)", "[x](y)"),
        ("&#33;&#91;x&#93;&#40;y&#41;", "![x](y)"),
        ("&#92;*a*", "\\a"),
    ] {
        assert_eq!(drawn(source), text, "{source}");
        assert!(pieces(source).iter().all(|p| p.href.is_empty()));
        let block = &style(source, None).paragraphs[0];
        assert_eq!(block.kind, ParagraphKind::Body, "{source}");
    }
    assert!(pieces("&#42;a&#42;").iter().all(|p| !p.italic));
    // A line ending would start a paragraph in a piece, and no browser draws one.
    assert_eq!(drawn("a&#10;b&#13;c&#9;d"), "a b c d");
}

#[test]
fn numbers_that_are_no_character_read_as_the_replacement_character() {
    for number in ["0", "x0", "xD800", "xDFFF", "x110000", "1234567"] {
        assert_eq!(drawn(&format!("&#{number};")), "\u{fffd}", "{number}");
    }
    assert_eq!(drawn("&#x10FFFF;"), "\u{10ffff}");
    // CommonMark reads at most seven decimal and six hexadecimal digits.
    for long in ["&#00000039;", "&#x0000027;"] {
        assert_eq!(drawn(long), long);
    }
}

#[test]
fn an_address_is_the_one_its_references_spell() {
    for (source, target) in [
        ("[a](https://e.org/?a=1&amp;b=2)", "https://e.org/?a=1&b=2"),
        ("[a](<x&amp;y> \"t&quot;t\")", "x&y"),
        ("[a](x\\&amp;y)", "x&amp;y"),
        ("[a](x\\&y&amp;z)", "x&y&z"),
        ("<https://e.org/?a=1&amp;b=2>", "https://e.org/?a=1&b=2"),
        // GitHub reads no reference in a bare URL.
        ("https://e.org/?a=1&amp;b=2", "https://e.org/?a=1&amp;b=2"),
    ] {
        assert_eq!(href(source), target, "{source}");
    }
    assert_eq!(drawn("<https://e.org/?a&amp;b>"), "https://e.org/?a&b");
    // GFM ends a bare URL before the references that close it.
    let closed = "&quot; https://e.org/a&nbsp;&gt;&nosuch;.";
    assert_eq!(href(closed), "https://e.org/a");
    assert_eq!(drawn(closed), "\" https://e.org/a\u{a0}>&nosuch;.");
    // A host refuses an address by what this returns, so a scheme cannot hide.
    let plain = "[x](javascript:alert(1))";
    for hidden in [
        "[x](&#106;avascript:alert(1))",
        "[x](&#x6A;avascript&#58;alert(1))",
        "[x](<&#106;avascript:alert(1)>)",
    ] {
        assert_eq!(href(hidden), href(plain), "{hidden}");
    }
}

#[test]
fn a_figure_reads_the_references_of_its_address() {
    let source = "![a](p.png?w=1&amp;h=2)";
    let [Segment::Image { src, .. }] = &segments(source, 0)[..] else {
        panic!("one image");
    };
    assert_eq!(src, "p.png?w=1&h=2");
    let url = "https://www.youtube.com/watch?v=abc&t=9";
    let escaped = url.replace('&', "&amp;");
    for source in [format!("[a]({escaped})"), format!("<{escaped}>")] {
        let [Segment::Embed { embed: found, .. }] = &segments(&source, 0)[..] else {
            panic!("one embed: {source}");
        };
        assert_eq!(Some(found), embed(url).as_ref());
    }
    assert_eq!(drawn(&format!("<{escaped}>")), url);
    assert_eq!(drawn(r"see ![Q&amp;A \&lt;](p.png)"), "see Q&A &lt;");
}

/// One link stays one run, so a host makes one link of it.
#[test]
fn a_reference_joins_the_text_around_it() {
    let runs = pieces("a&lt;b [Q&amp;A](u)");
    let texts: Vec<_> = runs.iter().map(|p| p.text.as_str()).collect();
    assert_eq!(texts, ["a<b ", "Q&A"]);
    assert_eq!(runs[1].source, Some(Range::new(8, 15)));
}

/// A mapped piece's text and source keep the same offsets, except a reference's own.
#[test]
fn a_mapped_reference_is_a_piece_over_its_whole_source() {
    let source = "🌊 10&nbsp;km &lt;&gt; **a&amp;b**";
    let runs = pieces_mapped(source, &Atoms::default());
    assert_eq!(spoken(&runs), plain(source));
    let mut read = Vec::new();
    for p in &runs {
        let written = utf16(source, p.source.unwrap());
        if written != p.text {
            read.push((written, p.text.clone(), p.weight));
        }
    }
    let read: Vec<_> = read
        .iter()
        .map(|(a, b, w)| (a.as_str(), b.as_str(), *w))
        .collect();
    assert_eq!(
        read,
        [
            ("&nbsp;", "\u{a0}", 0),
            ("&lt;", "<", 0),
            ("&gt;", ">", 0),
            ("&amp;", "&", 700)
        ]
    );
}

#[test]
fn cells_read_references_and_an_atom_keeps_its_label() {
    assert_eq!(plain_cell("a&#124;b `&lt;` &lt;"), "a|b &lt; <");
    let table = "| a&#124;b |\n| - |\n| &amp; |";
    assert_eq!(drawn(table), "| a|b |\n| - |\n| & |");
    let atoms = Atoms::parse(r#"[{"name":"person","link":"user:"}]"#, "[]");
    let source = r"hi [Q&amp;A \&lt;](user:1)";
    let runs = pieces_with(source, &atoms);
    let atom = runs.iter().find(|p| p.atom.is_some()).unwrap();
    assert_eq!(atom.text, "Q&amp;A &lt;");
    assert_eq!(style_with(source, None, &atoms).atoms.len(), 1);
    // An atom that starts with a reference takes the whole of it.
    let atoms = Atoms::parse(
        r#"[{"name":"key","prefix":"&"}]"#,
        r#"[{"source":"&lt;x","label":"Left"}]"#,
    );
    let source = "press &lt;x now";
    assert_eq!(spoken(&pieces_with(source, &atoms)), "press Left now");
    assert_eq!(plain_with(source, &atoms), "press Left now");
}

#[test]
fn an_editor_shows_a_reference_and_keeps_an_address() {
    let source = "a &lt; b";
    let styled = style(source, None);
    assert!(styled.hidden.is_empty() && styled.replaced.is_empty());
    // An address that spells a reference still spells it after it is written.
    let written = edit(
        source,
        Range::new(0, 1),
        Command::Link("x?a&copy;b&c".into()),
    )
    .apply(source);
    assert_eq!(href(&written), "x?a&copy;b&c");
    assert!(written.ends_with(" &lt; b"));
    // The browser half of a service reply reads no references.
    let reply = reply_runs("**a** &lt;").unwrap();
    assert_eq!(reply[1].text, " &lt;");
}

/// The caption of `segment` as source and as text. An embed's bare URL has none.
#[track_caller]
fn captions(source: &str) -> (String, String) {
    let parts = segments(source, 0);
    let [part @ (Segment::Image { caption, .. }
    | Segment::Video { caption, .. }
    | Segment::Embed { caption, .. })] = &parts[..]
    else {
        panic!("one figure: {parts:?}");
    };
    (caption.to_string(), part.plain_caption())
}

#[test]
fn a_caption_reads_its_escapes_and_references_once() {
    let forms = |caption: &str| {
        [
            format!("![{caption}](c.png)"),
            format!("![{caption}](c.mp4)"),
            format!("[{caption}](https://youtu.be/abc)"),
        ]
    };
    for (caption, text) in [
        (r"a\*b", "a*b"),
        ("Q&amp;A", "Q&A"),
        // What was read starts no second escape, reference or emphasis.
        ("&amp;lt;", "&lt;"),
        (r"\&lt;", "&lt;"),
        (r"\\&amp;", r"\&"),
        (r"\\\*", r"\*"),
        ("&#92;*", r"\*"),
        ("&#42;a&#42; &#91;b&#93;", "*a* [b]"),
        ("a&#10;b", "a b"),
        // These stay as written.
        (r"a\b &nosuch;", r"a\b &nosuch;"),
        ("^1", "^1"),
    ] {
        for source in forms(caption) {
            assert_eq!(captions(&source), (caption.into(), text.into()), "{source}");
            assert_eq!(drawn(&source), text, "{source}");
        }
        assert_eq!(
            drawn(&format!("see ![{caption}](c.png)")),
            format!("see {text}")
        );
    }
    // A space keeps the last backslash of a caption from the bracket.
    for source in forms(r"a\ ") {
        assert_eq!(captions(&source), (r"a\".into(), r"a\".into()), "{source}");
    }
    // An embed's caption is a link's label.
    let styled = captions("[**Q&amp;A** `&lt;`](https://youtu.be/abc)");
    assert_eq!(styled.1, "Q&A &lt;");
    for source in ["![](c.png)", "https://youtu.be/abc", "**a**"] {
        assert_eq!(segments(source, 0)[0].plain_caption(), "", "{source}");
    }
    // An escaped bracket ends no caption, so this is no image.
    let source = r"![a\](c.png)";
    assert_eq!(segments(source, 0), [Segment::Text(source)]);
    assert_eq!(drawn(source), "![a](c.png)");
}
