//! Where the native editors draw a range of their text, as `rangeFrame` hears it
//! (LLP 1258.001 D3.1).
use super::selection::Shown;
use super::*;
use native::ranges::reader;

type Pages = futures_channel::mpsc::UnboundedReceiver<Result<Frame, String>>;

fn next(pages: &mut Pages) -> Option<Frame> {
    let page = glib::MainContext::default().block_on(futures_util::StreamExt::next(pages));
    page.map(Result::unwrap)
}

/// Ask as a worker does, from its own thread.
fn ask(shown: &Shown, start: u32, end: u32) -> Option<[f64; 4]> {
    let (send, mut pages) = unbounded();
    let field = [shown.field.node, shown.field.generation];
    thread::scope(|scope| {
        let worker = scope.spawn(move || reader(send)(field, [start, end]));
        let ask = next(&mut pages).and_then(|f| f.ranges).unwrap();
        ask.answer(&shown.widgets);
        worker.join().unwrap()
    })
}

fn field(kind: &str, value: &str) -> Shown {
    let source = format!(
        "component Draft:\n  view:\n    column:\n      {kind} value=\"{value}\" aria-label=\"Draft\" id=\"draft\" height=80\n"
    );
    let plan = contract::compile(&source).unwrap();
    let host = Host::boot_product(plan, "/", (), (), (260, 260), api::desktop_links()).unwrap();
    let shown = Shown::new(replies(host, [Action::End]).swap_remove(0).controls);
    semantics::wait_for_focus(&shown.window);
    shown
}

fn near(left: f64, right: f64, what: &str) {
    assert!((left - right).abs() <= 1.5, "{what}: {left} is not {right}");
}

/// The left and right edges of the character at `at` in a line of its own.
fn edges(shown: &Shown, text: &str, at: usize) -> [f64; 2] {
    let layout = shown.editor.create_pango_layout(Some(text));
    let index = text.char_indices().nth(at).unwrap().0;
    let r = layout.index_to_pos(index as i32);
    let ends = [r.x(), r.x() + r.width()].map(|x| f64::from(x) / f64::from(pango::SCALE));
    [ends[0].min(ends[1]), ends[0].max(ends[1])]
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_range_after_an_emoji_encloses_its_characters() {
    // The two letters in the middle of the second text run from right to left.
    for (text, offsets, chars) in [
        ("a\u{1f600} two", 4..7, 3..6),
        ("ab\u{5d0}\u{5d1}cd", 2..3, 2..3),
        ("ab\u{5d0}\u{5d1}cd", 1..3, 1..3),
    ] {
        for kind in ["input", "textarea"] {
            let shown = field(kind, text);
            let what = format!("{kind} {text} {offsets:?}");
            let start = ask(&shown, 0, 0).unwrap();
            let found = ask(&shown, offsets.start, offsets.end).unwrap();
            let each = chars.clone().map(|at| edges(&shown, text, at));
            let [left, right] = each
                .reduce(|p, q| [p[0].min(q[0]), p[1].max(q[1])])
                .unwrap();
            near(found[0] - start[0], left, &what);
            near(found[2], right - left, &what);
            assert_eq!((start[1], start[3]), (found[1], found[3]), "{what}");
            assert!(start[2] == 0. && found[3] > 8., "{what}");
            if text.contains('t') {
                let end = ask(&shown, offsets.end, offsets.end).unwrap();
                near(found[0] + found[2], end[0], &what);
            }
            shown.window.close();
        }
    }
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_range_follows_its_lines_through_scrolling() {
    let lines: String = (10..40).map(|n| format!("\u{1f600} {n}\\n")).collect();
    let shown = field("textarea", &lines);
    let view = shown.editor.downcast_ref::<gtk4::TextView>().unwrap();
    // Each line has six units: the emoji, a space, two digits and the line feed.
    let at = |line: u32| ask(&shown, line * 6 + 3, line * 6 + 5).unwrap();
    let (first, second) = (at(0), at(1));
    let step = second[1] - first[1];
    assert!(step > 8.);
    let both = ask(&shown, 3, 11).unwrap();
    near(both[3], step + second[3], "two lines");
    let scroll = view.vadjustment().unwrap();
    scroll.set_value(120.);
    shown.sync();
    assert_eq!(scroll.value(), 120.);
    // The first line has left the field and still counts.
    near(at(0)[1], first[1] - 120., "a line out of sight");
    near(at(12)[1], first[1] + 12. * step - 120., "a line in sight");
    shown.window.close();
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_range_that_a_field_does_not_show_is_unavailable() {
    for kind in ["input", "textarea"] {
        let shown = field(kind, "a\u{1f600}b");
        assert!(ask(&shown, 0, 4).is_some(), "{kind}");
        assert_eq!(ask(&shown, 4, 5), None, "{kind}: past the end");
        assert_eq!(ask(&shown, 2, 4), None, "{kind}: inside the emoji");
        // GTK draws marked text at the caret, which moves what follows.
        shown.editor.emit_by_name::<()>(
            "move-cursor",
            &[&gtk4::MovementStep::BufferEnds, &-1i32, &false],
        );
        let marked = |text: &str| {
            shown.editor.emit_by_name::<()>("preedit-changed", &[&text]);
        };
        marked("\u{6728}");
        assert!(ask(&shown, 0, 0).is_some(), "{kind}: at the caret");
        assert_eq!(ask(&shown, 0, 1), None, "{kind}: after marked text");
        marked("");
        settle_composition();
        assert!(ask(&shown, 0, 1).is_some(), "{kind}: marked text is gone");
        shown.window.set_visible(false);
        assert_eq!(ask(&shown, 0, 1), None, "{kind}: hidden");
        shown.window.close();
    }
    let secret = field("input type=\"password\"", "tea");
    assert_eq!(ask(&secret, 0, 1), None, "a password");
    secret.window.close();
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_range_over_wrapped_lines_encloses_each_character() {
    // Letters and digits in a paragraph that runs from right to left run from left to right, and a
    // control changes the direction for the lines after it. Both can fill a line of their own.
    let rtl = |part: &str| format!("\u{5d0}\u{5d1}\u{5d2} {}", part.repeat(16));
    for text in [
        "one and two ".repeat(12),
        "one \u{5d0}\u{5d1}\u{5d2} two ".repeat(12),
        rtl("abc. def "),
        rtl("123 - 456 "),
        format!("abc \u{202e}{}", "def ghi. ".repeat(12)),
        format!("{}\\n12 - 34, 56 - 78", rtl("abc. ")),
    ] {
        let shown = field("textarea", &text);
        // The source writes a line feed with two characters.
        let count = text.replace("\\n", "\n").chars().count() as u32;
        for [start, end] in [[0, count], [7, 90]] {
            let found = ask(&shown, start, end).unwrap();
            let each = (start..end).map(|at| {
                let [x, y, w, h] = ask(&shown, at, at + 1).unwrap();
                [x, y, x + w, y + h]
            });
            let [x, y, right, bottom] = each
                .reduce(|p, q| {
                    [
                        p[0].min(q[0]),
                        p[1].min(q[1]),
                        p[2].max(q[2]),
                        p[3].max(q[3]),
                    ]
                })
                .unwrap();
            for (part, all) in found.into_iter().zip([x, y, right - x, bottom - y]) {
                near(part, all, &format!("{text} {start}..{end}"));
            }
            assert!(found[3] > 40., "{text} has wrapped");
        }
        shown.window.close();
    }
}

/// Let GTK's own input method mark a letter at the caret, as Ctrl+Shift+U does.
fn mark(shown: &Shown) -> gtk4::IMContext {
    use gdk::ModifierType as M;
    let controllers = shown.editor.observe_controllers();
    let method = controllers
        .iter::<glib::Object>()
        .filter_map(|c| c.ok()?.downcast::<gtk4::EventControllerKey>().ok())
        .find_map(|keys| keys.im_context());
    let method = method.unwrap();
    let choice = method.downcast_ref::<gtk4::IMMulticontext>().unwrap();
    choice.set_context_id(Some("gtk-im-context-simple"));
    let display = WidgetExt::display(&shown.window);
    let key = display.map_keyval(gdk::Key::U).unwrap()[0];
    let device = display.default_seat().unwrap().keyboard().unwrap();
    let surface = shown.window.surface().unwrap();
    let held = M::CONTROL_MASK | M::SHIFT_MASK;
    assert!(method.filter_key(true, &surface, &device, 0, key.keycode(), held, 0));
    method
}

/// GTK draws the marked letter between the two that run from right to left, which moves both.
#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_range_beside_marked_text_is_where_gtk_draws_it() {
    for kind in ["input", "textarea"] {
        let shown = field(kind, "ab\u{5d0}\u{5d1}cd");
        for (step, count) in [
            (gtk4::MovementStep::BufferEnds, -1i32),
            (gtk4::MovementStep::LogicalPositions, 3),
        ] {
            shown
                .editor
                .emit_by_name::<()>("move-cursor", &[&step, &count, &false]);
        }
        let [latin, aleph, bet] = [(0, 2), (2, 3), (3, 4)].map(|(a, b)| ask(&shown, a, b).unwrap());
        let method = mark(&shown);
        shown.sync();
        assert_eq!(ask(&shown, 0, 2), Some(latin), "{kind}");
        let moved = [bet[0], aleph[1], aleph[2], aleph[3]];
        // An input does not say where it draws a character.
        let drawn = (kind == "textarea").then_some(moved);
        assert_eq!(ask(&shown, 2, 3), drawn, "{kind}");
        method.reset();
        // The field has no marked text from here on, before its composition counts as ended.
        assert_eq!(ask(&shown, 2, 3), Some(aleph), "{kind}");
        settle_composition();
        assert_eq!(ask(&shown, 2, 3), Some(aleph), "{kind}");
        shown.window.close();
    }
}

/// A read-only Markdown text shows no marks, so an offset in its value has no place in it.
#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_range_of_a_markdown_reader_is_unavailable() {
    for (more, shows) in [("", true), (" readonly=true", false)] {
        let kind = format!("textarea markup=\"markdown\"{more}");
        let shown = field(&kind, "**one** two");
        assert_eq!(ask(&shown, 0, 3).is_some(), shows, "{kind}");
        shown.window.close();
    }
}

/// A press asks the window through the worker, and the app shows the answer. A question that the
/// window drops, as it does when it closes, does not hold the worker.
#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_range_reaches_the_action_that_asks() {
    let plan = || {
        contract::compile(
            r#"component Draft:
  state seen = ""
  action look:
    let r = rangeFrame("draft", 4, 7)
    seen = `${r.unavailable} ${r.x} ${r.y} ${r.width} ${r.height};`
  view:
    column:
      button "Look" press=look testId="look"
      text seen
      textarea value="a😀 two" aria-label="Draft" id="draft" height=80
"#,
        )
        .unwrap()
    };
    let links = api::desktop_links();
    let host: Host = Host::boot_product(plan(), "/", (), (), (260, 260), links).unwrap();
    let look = target(&host, "look");
    for answers in [true, false] {
        let (send, mut pages) = unbounded();
        let worker = thread::spawn(move || {
            let actions = [Action::Size(260, 260), Action::Presented(1)];
            let rest = [Action::Press(look), Action::Presented(2), Action::End];
            let actions = actions.into_iter().chain(rest);
            worker_frames(Options::default(), actions, |mut channels| {
                channels.frames = send;
                let font = text::Font {
                    row: 20.,
                    edges: 0.,
                    slider: 0.,
                    round: true,
                    theme: None,
                };
                let open = |_: &exact_plan::Plan| Ok((api::Images::default(), (), ()));
                work::<false, _, ()>(plan(), false, Default::default(), open)(font, channels)
            })
            .map(drop)
        });
        let (mut shown, mut expected, mut seen) = (None, None, String::new());
        while let Some(frame) = next(&mut pages) {
            if let Some(question) = frame.ranges {
                if answers {
                    let shown = shown.as_ref().unwrap();
                    expected = ask(shown, 4, 7);
                    question.answer(&shown.widgets);
                }
                continue;
            }
            let said = |c: &&Control| c.title.ends_with(';');
            if let Some(c) = frame.controls.iter().find(said) {
                seen = c.title.clone();
            }
            if shown.is_none() {
                let window = Shown::new(frame.controls);
                semantics::wait_for_focus(&window.window);
                shown = Some(window);
            }
        }
        worker.join().unwrap().unwrap();
        assert_eq!(expected.is_some(), answers);
        let [x, y, width, height] = expected.unwrap_or_default();
        assert_eq!(seen, format!("{} {x} {y} {width} {height};", !answers));
        shown.unwrap().window.close();
    }
}
