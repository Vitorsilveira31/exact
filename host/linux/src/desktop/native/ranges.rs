//! Where a field draws a range of its text, for `rangeFrame` (LLP 1258.001 D3.1).
use super::*;
use exact_core_plan::RangeReader;
use futures_channel::mpsc::UnboundedSender;

/// What an action asks of the GTK thread. The worker waits until this is answered or dropped.
pub struct Ask {
    /// The scene node and its generation.
    field: [u32; 2],
    /// UTF-16 offsets, the first not after the second.
    range: [u32; 2],
    reply: Sender<[f64; 4]>,
}

/// Runs on the worker. A window that has closed drops the question, which ends the wait.
pub fn reader(frames: UnboundedSender<Result<Frame, String>>) -> RangeReader {
    Rc::new(move |field, range| {
        let (reply, answer) = mpsc::channel();
        let ask = Ask {
            field,
            range,
            reply,
        };
        let frame = Frame {
            ranges: Some(ask),
            ..Default::default()
        };
        frames.unbounded_send(Ok(frame)).ok()?;
        answer.recv().ok()
    })
}

impl Ask {
    pub fn answer(self, widgets: &HashMap<Target, Native>) {
        let shown = |(t, _): &(&Target, &Native)| [t.node, t.generation] == self.field;
        let native = widgets.iter().find(shown).map(|(_, native)| native);
        if let Some(rect) = native.and_then(|native| measure(native, self.range)) {
            let _ = self.reply.send(rect);
        }
    }
}

fn measure(native: &Native, range: [u32; 2]) -> Option<[f64; 4]> {
    // A preview has other text than the field's value, which the offsets count in.
    let markdown = native.markdown.as_ref();
    if markdown.is_some_and(|markdown| markdown.previews()) {
        return None;
    }
    let marked = native.edit.as_ref()?.marked.get();
    let entry = native.widget.downcast_ref::<Entry>();
    let (field, area) = if let Some(entry) = entry {
        let text = entry.delegate().and_downcast::<gtk4::Text>()?;
        if !text.property::<bool>("visibility") {
            return None;
        }
        let source = text.text();
        let ends = places(&source, range)?;
        if marked {
            // GTK tells where it draws a caret beside marked text, but not a character. The
            // marked text moves none in or before a line that runs to the right.
            let before: String = source.chars().take(ends[1] as usize).collect();
            if ends[1] > text.position() || ends[0] < ends[1] && !rightward(&before) {
                return None;
            }
        }
        (text.clone().upcast::<Widget>(), line(&text, ends)?)
    } else {
        let view = editor(&native.widget)?;
        let buffer = view.buffer();
        let (first, last) = buffer.bounds();
        let ends = places(&buffer.text(&first, &last, true), range)?;
        if marked && ends[1] > buffer.cursor_position() {
            return None;
        }
        (view.clone().upcast(), body(&view, ends)?)
    };
    if !field.is_mapped() {
        return None;
    }
    let window = field.root().and_downcast::<Window>()?;
    let at = field.compute_point(&aim::viewport(&window)?, &area.top_left())?;
    let [x, y, width, height] = [at.x(), at.y(), area.width(), area.height()];
    Some([x, y, width, height].map(f64::from))
}

/// The characters before each offset. An offset past the end or inside a character has none.
fn places(text: &str, range: [u32; 2]) -> Option<[i32; 2]> {
    let place = |offset: u32| {
        let mut left = offset as usize;
        let mut before = 0;
        for c in text.chars() {
            if left == 0 {
                break;
            }
            left = left.checked_sub(c.len_utf16())?;
            before += 1;
        }
        (left == 0).then_some(before)
    };
    Some([place(range[0])?, place(range[1])?])
}

/// Whether each character of a paragraph that starts with `text` is drawn after the one before.
/// A paragraph without a letter takes its direction from its surroundings.
fn rightward(text: &str) -> bool {
    let turns = |c: char| {
        // The controls that embed, override and isolate a direction.
        matches!(c, '\u{202a}'..='\u{202e}' | '\u{2066}'..='\u{2069}')
            || pango::find_base_dir(c.encode_utf8(&mut [0; 4])) == pango::Direction::Rtl
    };
    pango::find_base_dir(text) == pango::Direction::Ltr && !text.contains(turns)
}

fn line(text: &gtk4::Text, [start, end]: [i32; 2]) -> Option<graphene::Rect> {
    let caret = |at: i32| thin(text.compute_cursor_extents(at as usize).0);
    if start == end {
        return Some(caret(start));
    }
    // The carets around a character do not enclose it where the direction changes, and GTK keeps
    // its layout to itself. The widget makes an equal one.
    let source = text.text();
    let layout = text.create_pango_layout(Some(&source));
    layout.set_attributes(text.attributes().as_ref());
    let index = |at: i32| {
        let mut starts = source.char_indices().map(|(index, _)| index);
        starts.nth(at as usize).unwrap_or(source.len()) as i32
    };
    let parts = layout.line_readonly(0)?.x_ranges(index(start), index(end));
    let points = |x: i32| x as f32 / pango::SCALE as f32;
    let left = points(*parts.iter().min()?);
    let right = points(*parts.iter().max()?);
    let origin = caret(0);
    let shift = origin.x() - points(layout.cursor_pos(0).0.x());
    let (y, height) = (origin.y(), origin.height());
    Some(graphene::Rect::new(shift + left, y, right - left, height))
}

fn body(view: &gtk4::TextView, [start, end]: [i32; 2]) -> Option<graphene::Rect> {
    let place = |r: gdk::Rectangle| {
        let kind = gtk4::TextWindowType::Widget;
        let (x, y) = view.buffer_to_window_coords(kind, r.x(), r.y());
        // The width of a character that runs to the left is negative.
        let [x, y, w, h] = [x, y, r.width(), r.height()].map(|v| v as f32);
        graphene::Rect::new(x.min(x + w), y, w.abs(), h)
    };
    let buffer = view.buffer();
    let mut at = buffer.iter_at_offset(start);
    if start == end {
        return Some(thin(place(view.cursor_locations(Some(&at)).0)));
    }
    let end = buffer.iter_at_offset(end);
    let mut all = place(view.iter_location(&at));
    let (mut paragraph, mut plain) = (at, false);
    while at < end {
        if at >= paragraph {
            let mut first = at;
            first.set_line_offset(0);
            paragraph.forward_line();
            plain = rightward(&buffer.text(&first, &paragraph, true));
        }
        let mut next = at;
        view.forward_display_line(&mut next);
        if next <= at || next > end {
            next = end;
        }
        // The ends of a line enclose it, unless a part of it runs from right to left. To find a
        // character, GTK reads its whole paragraph.
        if plain {
            all = all.union(&place(view.iter_location(&at)));
            at = next;
            at.backward_char();
        }
        while at < next {
            all = all.union(&place(view.iter_location(&at)));
            at.forward_char();
        }
    }
    Some(all)
}

fn thin(caret: graphene::Rect) -> graphene::Rect {
    graphene::Rect::new(caret.x(), caret.y(), 0., caret.height())
}
