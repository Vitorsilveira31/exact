//! Apply source ranges to one native buffer. Edits, selection and undo all
//! operate on the original Markdown, including characters hidden by a tag.
use exact_engine_api::MarkdownSelection;
use exact_markdown::{self as md, ParagraphKind, Range};
use gtk4::{glib, pango, prelude::*, TextBuffer, TextTag, TextView};
use std::{
    cell::{Cell, RefCell},
    rc::Rc,
};

/// Hears the formats at the selection.
pub(super) type Tell = Box<dyn Fn(MarkdownSelection)>;

pub(super) struct Editor {
    tags: Rc<Tags>,
    preview: Option<String>,
}

struct Tags {
    view: glib::WeakRef<TextView>,
    enabled: Cell<bool>,
    pending: Cell<bool>,
    // GTK character offsets, including the caret at the end of the paragraph.
    revealed: Cell<Option<(i32, i32)>>,
    /// Present on a field with a `select` action.
    formats: Option<Formats>,
}

struct Formats {
    tell: Tell,
    /// What the app heard last while the field has the focus.
    told: RefCell<Option<md::Selection>>,
}

impl Formats {
    fn update(&self, buffer: &TextBuffer, (a, b): (i32, i32)) {
        let (first, last) = buffer.bounds();
        let source = buffer.text(&first, &last, true);
        // GTK counts scalars, the shared parser counts UTF-16 code units.
        let units = |end: i32| {
            let before = source.chars().take(end as usize);
            before.map(|c| c.len_utf16() as u32).sum()
        };
        let now = md::selection(&source, Range::new(units(a), units(b)));
        if self.told.borrow().as_ref() == Some(&now) {
            return;
        }
        self.told.replace(Some(now.clone()));
        (self.tell)(MarkdownSelection {
            formats: now.formats,
            mixed: now.mixed,
            link: now.link,
            unavailable: now.unavailable,
        });
    }
}

impl Tags {
    /// Tell the formats again at the next update, also if they are the same.
    fn forget(&self) {
        if let Some(formats) = &self.formats {
            formats.told.take();
        }
    }

    fn refresh(self: &Rc<Self>) {
        if !self.enabled.get() || self.pending.replace(true) {
            return;
        }
        // A paste can move both marks and change the text in a single GTK
        // operation. Wait until its iterators have been released.
        let tags = self.clone();
        glib::idle_add_local_once(move || {
            if let Some(view) = tags.view.upgrade().filter(|_| tags.enabled.get()) {
                tags.update(&view);
            }
            tags.pending.set(false);
        });
    }

    fn update(&self, view: &TextView) {
        let buffer = view.buffer();
        let selection = (view.is_editable() && view.has_focus()).then(|| {
            buffer.selection_bounds().map_or_else(
                || (buffer.cursor_position(), buffer.cursor_position()),
                |(a, b)| (a.offset(), b.offset()),
            )
        });
        if let (Some(formats), Some(ends)) = (&self.formats, selection) {
            formats.update(&buffer, ends);
        }
        if let (Some((a, b)), Some((start, end))) = (selection, self.revealed.get()) {
            if start <= a && b <= end {
                return;
            }
        }
        self.revealed.set(render(&buffer, selection));
    }
}

impl Editor {
    pub fn new(view: &TextView, tell: Option<Tell>) -> Self {
        let tags = Rc::new(Tags {
            view: view.downgrade(),
            enabled: Cell::new(false),
            pending: Cell::new(false),
            revealed: Cell::new(None),
            formats: tell.map(|tell| Formats {
                tell,
                told: RefCell::default(),
            }),
        });
        let changed = tags.clone();
        view.buffer().connect_changed(move |_| {
            changed.revealed.set(None);
            changed.refresh();
        });
        let moved = tags.clone();
        view.buffer().connect_mark_set(move |b, _, mark| {
            if *mark == b.get_insert() || *mark == b.selection_bound() {
                moved.refresh();
            }
        });
        let focus = tags.clone();
        view.connect_has_focus_notify(move |view| {
            // Two fields can share a toolbar, so each tells its formats when it gets the focus.
            if !view.has_focus() {
                focus.forget();
            }
            focus.refresh();
        });
        Self {
            tags,
            preview: None,
        }
    }

    /// Whether the view has the text without its marks.
    pub fn previews(&self) -> bool {
        self.preview.is_some()
    }

    pub fn show(&mut self, view: &TextView, markup: bool, source: &str) {
        let buffer = view.buffer();
        let enabled = markup && view.is_editable();
        let changed = self.tags.enabled.replace(enabled) != enabled;
        if changed {
            self.tags.revealed.set(None);
            self.tags.forget();
        }
        if markup && !enabled {
            if self.preview.as_deref() != Some(source) {
                preview(&buffer, source);
                self.preview = Some(source.to_owned());
            }
        } else {
            if self.preview.take().is_some()
                || buffer.text(&buffer.start_iter(), &buffer.end_iter(), true) != source
            {
                super::native::replace_text(view, source);
            } else if changed && !enabled {
                buffer.remove_all_tags(&buffer.start_iter(), &buffer.end_iter());
                super::native::keep_language(&buffer);
            }
            if changed && enabled {
                self.tags.refresh();
            }
        }
    }
}

fn preview(buffer: &TextBuffer, source: &str) {
    // A reader exposes the same character offsets to the screen reader and
    // GTK. Invisible syntax would give the two APIs different lengths.
    let pieces = md::pieces(source);
    buffer.set_text(&md::spoken(&pieces));
    let tags = buffer.tag_table();
    let mut start = buffer.start_iter();
    for p in pieces {
        let mut end = start;
        end.forward_chars(p.text.chars().count() as i32);
        let name = format!(
            "preview-{}-{}-{}-{}-{}-{:?}",
            p.weight, p.scale, p.italic, p.mono, p.strike, p.role
        );
        let tag = tags.lookup(&name).unwrap_or_else(|| {
            let mut t = TextTag::builder()
                .name(name)
                .scale(p.scale as f64)
                .strikethrough(p.strike);
            if p.weight != 0 {
                t = t.weight(p.weight as i32);
            }
            if p.mono {
                t = t.family("monospace");
            }
            if p.italic {
                t = t.style(pango::Style::Italic);
            }
            match p.role {
                md::Role::Link => t = t.underline(pango::Underline::Single),
                md::Role::Marker | md::Role::Quote => t = t.foreground("#777777"),
                _ => {}
            }
            let tag = t.build();
            tags.add(&tag);
            tag
        });
        buffer.apply_tag(&tag, &start, &end);
        start = end;
    }
}

fn render(buffer: &TextBuffer, selection: Option<(i32, i32)>) -> Option<(i32, i32)> {
    let (start, end) = buffer.bounds();
    let source = buffer.text(&start, &end, true);
    buffer.remove_all_tags(&start, &end);
    super::native::keep_language(buffer);
    // GTK counts scalars, the shared parser counts UTF-16 code units.
    let mut offsets = Vec::with_capacity(source.len() + 1);
    offsets.push(0);
    for c in source.chars() {
        offsets.push(offsets.last().unwrap() + c.len_utf16() as u32);
    }
    let reveal = selection.map(|(a, b)| Range {
        start: offsets[a as usize],
        end: offsets[b as usize],
    });
    let styled = md::style_with_block_markers(&source, reveal);
    let offset = |i| offsets.partition_point(|&v| v < i) as i32;
    let at = |i| buffer.iter_at_offset(offset(i));
    let tags = buffer.tag_table();
    let apply =
        |range: Range, name: &str, make: &dyn Fn(gtk4::builders::TextTagBuilder) -> TextTag| {
            let tag = tags.lookup(name).unwrap_or_else(|| {
                let tag = make(TextTag::builder().name(name));
                tags.add(&tag);
                tag
            });
            buffer.apply_tag(&tag, &at(range.start), &at(range.end));
        };
    let code = |tag: gtk4::builders::TextTagBuilder| tag.family("monospace").build();
    let mut revealed = None;
    for p in styled.paragraphs {
        // The styler reveals a whole paragraph. Keep its bounds only when
        // both ends are inside it: a wider selection can reveal other markers.
        if reveal.is_some_and(|r| p.range.start <= r.start && r.end <= p.range.end) {
            revealed = Some((offset(p.range.start), offset(p.range.end)));
        }
        match p.kind {
            ParagraphKind::Heading(level) => {
                let scale = [1.65, 1.42, 1.25, 1.16, 1.1, 1.0][level as usize - 1];
                apply(p.range, &format!("h{level}"), &|tag| {
                    tag.weight(700).scale(scale).pixels_above_lines(6).build()
                });
            }
            ParagraphKind::Code(_) | ParagraphKind::Table => apply(p.range, "code", &code),
            ParagraphKind::Task(true) => {
                apply(p.range, "done", &|tag| tag.strikethrough(true).build())
            }
            _ => {}
        }
        if p.quote > 0 {
            apply(p.range, "quote", &|tag| {
                tag.left_margin(24).style(pango::Style::Italic).build()
            });
        }
    }
    let marker = |tag: gtk4::builders::TextTagBuilder| tag.foreground("#777777").build();
    for s in styled.spans {
        if s.style & md::BOLD != 0 {
            apply(s.range, "bold", &|tag| tag.weight(700).build());
        }
        if s.style & md::ITALIC != 0 {
            apply(s.range, "italic", &|tag| {
                tag.style(pango::Style::Italic).build()
            });
        }
        if s.style & md::CODE != 0 {
            apply(s.range, "code", &code);
        }
        if s.style & md::STRIKE != 0 {
            apply(s.range, "done", &|tag| tag.strikethrough(true).build());
        }
        if s.style & (md::LINK | md::IMAGE) != 0 {
            apply(s.range, "link", &|tag| {
                tag.underline(pango::Underline::Single).build()
            });
        }
        if s.style & md::MARKER != 0 {
            apply(s.range, "marker", &marker);
        }
    }
    // GTK has no glyph for these, so their source stays.
    for r in styled.replaced {
        apply(r.range, "marker", &marker);
    }
    for range in styled.hidden {
        // GTK drops invisible text from clipboard and accessibility reads.
        // Collapse the glyphs while retaining source offsets and copy semantics.
        apply(range, "hidden", &|tag| {
            tag.scale(0.001)
                .foreground_rgba(&gtk4::gdk::RGBA::TRANSPARENT)
                .build()
        });
    }
    revealed
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_markdown_keeps_tags_within_the_revealed_paragraph() {
    use std::time::{Duration, Instant};

    let view = TextView::new();
    let window = gtk4::Window::builder().child(&view).build();
    window.present();
    view.grab_focus();
    // Wayland can deliver focus after the first idle callback.
    let timeout = Duration::from_secs(5);
    let deadline = Instant::now() + timeout;
    let wake = glib::timeout_add_local_once(timeout, || {});
    let context = glib::MainContext::default();
    while !view.has_focus() {
        context.iteration(true);
        assert!(Instant::now() < deadline, "editor did not receive focus");
    }
    wake.remove();
    let mut editor = Editor::new(&view, None);
    let buffer = view.buffer();
    // On X11 a late loss of the primary selection collapses the next one.
    let primary = view.primary_clipboard();
    buffer.remove_selection_clipboard(&primary);
    let applied = Rc::new(Cell::new(0));
    let count = applied.clone();
    buffer.connect_apply_tag(move |_, _, _, _| count.set(count.get() + 1));
    let at = |i| buffer.iter_at_offset(i);
    let move_to = |a, b| {
        buffer.select_range(&at(a), &at(b));
        while context.iteration(false) {}
        applied.replace(0)
    };
    let source = "*🌎*\n# **Train**";
    editor.show(&view, true, source);
    assert!(move_to(2, 2) > 0);
    let hidden = buffer.tag_table().lookup("hidden").unwrap();
    assert!(at(6).has_tag(&hidden));
    assert_eq!(move_to(3, 1), 0);
    assert_eq!(move_to(3, 3), 0);
    assert!(move_to(1, 6) > 0);
    assert!(!at(6).has_tag(&hidden));
    assert!(move_to(3, 3) > 0);
    // The first line ends at character 3, UTF-16 offset 4.
    assert!(move_to(4, 4) > 0);
    assert!(!at(6).has_tag(&hidden));
    assert!(at(0).has_tag(&hidden));
    assert!(move_to(1, 6) > 0);
    assert!(!at(0).has_tag(&hidden));
    assert!(move_to(5, 6) > 0);
    assert!(at(0).has_tag(&hidden));
    gtk4::prelude::GtkWindowExt::set_focus(&window, None::<&gtk4::Widget>);
    while context.iteration(false) {}
    assert!(at(6).has_tag(&hidden));
    view.grab_focus();
    assert!(move_to(5, 6) > 0);
    assert!(!at(6).has_tag(&hidden));
    buffer.place_cursor(&at(6));
    buffer.set_text(source);
    assert!(move_to(6, 6) > 0);
    assert!(at(0).has_tag(&hidden));
    editor.show(&view, false, source);
    assert!(!at(0).has_tag(&hidden));
    editor.show(&view, true, source);
    assert!(move_to(6, 6) > 0);
    assert!(at(0).has_tag(&hidden));
    // The view removes this clipboard when it closes.
    buffer.add_selection_clipboard(&primary);
    window.close();
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_markdown_reveals_the_selected_paragraph_without_changing_the_source() {
    let buffer = TextBuffer::default();
    let source = "# 🌎 Trip\n**Train** and `ferry`";
    buffer.set_text(source);
    let visible = || {
        source
            .chars()
            .enumerate()
            .filter_map(|(i, c)| {
                (!buffer
                    .iter_at_offset(i as i32)
                    .tags()
                    .iter()
                    .any(|t| t.scale() < 0.01))
                .then_some(c)
            })
            .collect::<String>()
    };
    render(&buffer, None);
    assert_eq!(visible(), "# 🌎 Trip\nTrain and ferry");
    // At the line break a one-unit shift would reveal the next paragraph.
    render(&buffer, Some((8, 8)));
    assert_eq!(visible(), "# 🌎 Trip\nTrain and ferry");
    let train = buffer.iter_at_offset(12);
    assert!(train.tags().iter().any(|tag| tag.weight() >= 700));
    buffer.place_cursor(&train);
    render(&buffer, Some((12, 12)));
    assert_eq!(visible(), "# 🌎 Trip\n**Train** and `ferry`");
    assert_eq!(buffer.cursor_position(), 12);
    assert_eq!(
        buffer.text(&buffer.start_iter(), &buffer.end_iter(), true),
        source
    );
    assert!(!buffer.can_undo());
    assert_eq!(
        buffer.text(&buffer.start_iter(), &buffer.end_iter(), false),
        source
    );
    let list = "# 🌎 Trip\n- [ ] **Train** and `ferry`";
    preview(&buffer, list);
    assert_eq!(
        buffer.text(&buffer.start_iter(), &buffer.end_iter(), false),
        md::spoken(&md::pieces(list))
    );
    assert!(buffer
        .start_iter()
        .tags()
        .iter()
        .any(|tag| tag.weight() >= 700));
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_markdown_keeps_block_markers_visible_away_from_the_caret() {
    let buffer = TextBuffer::default();
    let quote = "> > Quoted **line**.\n> > Next line.";
    let blocks = [
        "# 🌎 Trip",
        quote,
        "- [x] Pack",
        "1. Go",
        "***",
        "```",
        "a",
        "```",
        "[^1]: Note",
    ];
    let source = format!("Reply above the quote.\n\n{}", blocks.join("\n\n"));
    buffer.set_text(&source);
    let has = |at: usize, name: &str| {
        let at = source[..at].chars().count() as i32;
        let tag = buffer.tag_table().lookup(name);
        tag.is_some_and(|tag| buffer.iter_at_offset(at).has_tag(&tag))
    };
    for selection in [None, Some((0, 0))] {
        render(&buffer, selection);
        let mut from = 0;
        for marker in [
            "# ", "> > ", "> > ", "- [x] ", "1. ", "***", "```", "```", "[^1]:",
        ] {
            let at = from + source[from..].find(&format!("\n{marker}")).unwrap() + 1;
            from = at + marker.len();
            for at in at..at + marker.trim_end().len() {
                assert!(!has(at, "hidden"), "{marker} at {at} is collapsed");
                assert!(has(at, "marker"), "{marker} at {at} is not dimmed");
            }
        }
        // The marks inside a line still collapse away from the caret.
        let bold = source.find("**line").unwrap();
        assert!(has(bold, "hidden") && has(bold + 2, "bold"));
        assert!(!has(source.find("Quoted").unwrap(), "marker"));
    }
}
