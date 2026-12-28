//! The labels of a GTK window, with the text that the worker measured.
use super::*;
pub(super) use crate::shaped::*;
#[cfg(feature = "wayland-desktop")]
use exact_core_engine::ParagraphFacts;
use exact_scene::{Role, Text};

/// The least height of a control, and what an entry adds above and below its text.
#[allow(deprecated)]
pub(super) fn theme_row(skip: bool) -> [f32; 2] {
    // Only text, fields and symbols use the theme's row height.
    if skip {
        return [0.; 2];
    }
    let vertical = gtk4::Orientation::Vertical;
    let entry = Entry::new();
    let row = Button::with_label("M")
        .measure(vertical, -1)
        .0
        .max(entry.measure(vertical, -1).0);
    let style = entry.style_context();
    let (border, padding) = (style.border(), style.padding());
    let edges = border.top() + border.bottom() + padding.top() + padding.bottom();
    [row, edges.into()].map(|n: i32| n as f32)
}

/// The end of a title without the room after its last word.
fn seen(title: &str, spaces: &[inline::Piece]) -> usize {
    let room = spaces.iter().rev().filter(|p| p.space.height == 0.);
    room.fold(title.len(), |end, p| {
        let byte = p.space.byte as usize;
        if byte + JOIN.len() == end {
            byte
        } else {
            end
        }
    })
}

pub(super) fn runs(
    scene: &exact_scene::Snapshot,
    companion: &exact_core_engine::TerminalCompanion,
    palette: crate::paint::Palette,
    node: u32,
    title: &mut String,
    visit: u64,
    parts: &mut inline::Parts,
    moves: bool,
) -> Vec<Run> {
    let inline::Parts {
        spans,
        spaces,
        line_inks,
    } = parts;
    let owners = |id| native::hover::ink_owners(scene, companion, id);
    let own = owners(node);
    let own_ink = palette.enter(companion, node).text_ink(scene, node);
    let mut runs = Vec::new();
    let mut first = Some((node, palette, 0, None::<usize>));
    let mut stack = Vec::new();
    while let Some((id, inherited, around, close)) = first.take().or_else(|| stack.pop()) {
        if let Some(i) = close {
            spans[i].end = title.len() as i32;
            continue;
        }
        let Some(item) = scene.item(id) else { continue };
        if id != node && scene.display_none(id) {
            continue;
        }
        let palette = inherited.enter(companion, id);
        let meta = companion.nodes.get(&id);
        let hears = meta.is_some_and(|m| m.has_hover && !m.pointer_ignored);
        let paint = palette.box_paint(scene, id).filter(inline::shows);
        if id != node && (hears || paint.is_some()) {
            stack.push((id, palette, 0, Some(spans.len())));
            spans.push(inline::Span {
                target: Target {
                    node: id,
                    visit,
                    generation: item.node.generation,
                },
                start: title.len() as i32,
                end: 0,
                hears,
                paint: paint.unwrap_or_default(),
            });
        }
        // The lines of a text go on under the runs inside it.
        let lines = around | meta.map_or(0, |m| m.text_decoration_line);
        let children = item.children.iter().rev();
        stack.extend(children.map(|&id| (id, palette, lines, None)));
        let [height, after, width, before] = companion.insets.get(&id).copied().unwrap_or_default();
        let image = id != node
            && companion
                .nodes
                .get(&id)
                .is_some_and(|m| m.image_source.is_some());
        if image {
            append_spaced(title, JOIN, [before, after], height, |space| {
                spaces.push(inline::Piece {
                    space,
                    node: id,
                    width,
                    graphic: None,
                })
            });
            continue;
        }
        let Some((_, raw)) = scene.row::<Text>(id) else {
            continue;
        };
        let Some(m) = companion.nodes.get(&id) else {
            continue;
        };
        if id == node && item.children.is_empty() && raw.len() <= 128 {
            title.reserve(raw.len());
            runs.reserve_exact(1);
        }
        let room = if id == node { [0.; 2] } else { [before, after] };
        let end = seen(title, spaces);
        if room == [0.; 2] && end == title.len() {
            exact_core_plan::presentation::append_caption(title, raw, m.white_space);
        } else {
            // A space collapses into the one before the room between them.
            let mut body: String = title[..end].chars().next_back().into_iter().collect();
            let start = body.len();
            exact_core_plan::presentation::append_caption(&mut body, raw, m.white_space);
            let room = if raw.is_empty() { [0.; 2] } else { room };
            append_spaced(title, &body[start..], room, 0., |space| {
                spaces.push(inline::Piece {
                    space,
                    node: id,
                    width: 0.,
                    graphic: None,
                })
            });
        }
        let ink = palette.text_ink(scene, id);
        // A run that changes with the whole text takes its colour from the widget.
        let inherits = || {
            std::iter::successors(Some(id), |&id| scene.parent(id))
                .take_while(|&id| id != node)
                .all(|id| companion.nodes.get(&id).is_none_or(|m| !m.own_ink))
        };
        let moving = || moves && ink == own_ink && inherits();
        let follows = (own != [None; 3] || moving()) && owners(id) == own;
        let mut run = from_meta(
            m,
            title.len() as u32,
            ink.filter(|_| !follows),
            language(scene, id),
        );
        let (shown, inks) = palette.text_lines(scene, id, lines);
        run.decoration = shown;
        if let Some(inks) = inks {
            run.decoration |= COLOURED;
            line_inks.push((runs.len(), inks));
        }
        runs.push(run);
    }
    let space = companion.nodes.get(&node).map(|m| m.white_space);
    if !matches!(space, Some(2 | 3)) {
        let end = seen(title, spaces);
        let kept = title[..end].trim_end_matches(' ').len();
        title.replace_range(kept..end, "");
        let place = |at: usize| {
            if at < end {
                at.min(kept)
            } else {
                at - (end - kept)
            }
        };
        for space in spaces.iter_mut() {
            space.space.byte = place(space.space.byte as usize) as u32;
        }
        for span in spans.iter_mut() {
            span.start = place(span.start as usize) as i32;
            span.end = place(span.end as usize) as i32;
        }
        for run in &mut runs {
            run.end = place(run.end as usize) as u32;
        }
    }
    runs
}

pub(super) fn attrs(c: &Control) -> pango::AttrList {
    let attrs = pango::AttrList::new();
    for part in inline::parts(c).into_iter().flat_map(|p| &p.spaces) {
        part.space.apply(&attrs, &c.title);
    }
    let mut start = 0;
    let inks = c.inner.as_ref().map_or(&[][..], |i| &i.parts.line_inks);
    let mut inks = inks.iter().peekable();
    for (i, run) in c.runs.iter().enumerate() {
        run.apply(&attrs, start);
        if let Some((_, inks)) = inks.next_if(|(run, _)| *run == i) {
            run.colour_lines(&attrs, start, inks);
        }
        start = run.end;
    }
    if c.runs.is_empty() {
        let ink = c.ink.filter(|_| !native::hover::inked(c));
        let mut run = from_meta(&c.meta, u32::MAX, ink, c.language);
        run.face.size = c.font.unwrap_or_default();
        if let Some(style) = c.style {
            run.face.weight = style.weight as u16;
        }
        run.apply(&attrs, 0);
    }
    if c.role == Role::Link {
        attrs.insert(pango::AttrInt::new_underline(pango::Underline::Single));
    }
    attrs
}

/// Break a presenter's own layout exactly where the measurement did, and
/// return how far across its width the text sits.
#[cfg(feature = "wayland-desktop")]
pub(super) fn fit(layout: &pango::Layout, c: &Control, width: f32) -> (f32, ParagraphFacts) {
    let face = c
        .meta
        .paragraph
        .or_else(|| c.runs.first().map(|r| r.face))
        .unwrap_or_default();
    let alignment = c.style.map_or(0, |s| s.alignment);
    let cut = match ellipsize(&c.meta, face.clamp) {
        // The title of a control has no `text-overflow` of its own.
        pango::EllipsizeMode::None if c.kind != Kind::Text && !wraps(&c.meta) => {
            pango::EllipsizeMode::End
        }
        cut => cut,
    };
    (
        crate::shaped::fit(layout, &c.meta, (&face, cut), alignment, width),
        face,
    )
}

pub(super) fn draw_caption(
    snapshot: &gtk4::Snapshot,
    rect: crate::Rect,
    layout: &pango::Layout,
    ink: &gdk::RGBA,
) {
    layout.set_width(rect.w.saturating_mul(pango::SCALE));
    let (_, logical) = layout.pixel_extents();
    // A right-to-left line already has an offset inside its layout.
    let x = rect.x + (rect.w - logical.width()).div_euclid(2) - logical.x();
    let y = rect.y + (rect.h - logical.height()).div_euclid(2) - logical.y();
    snapshot.save();
    snapshot.translate(&graphene::Point::new(x as f32, y as f32));
    snapshot.append_layout(layout, ink);
    snapshot.restore();
}

/// The width of a label and the alignment of its lines. Halfway through a pixel, a box can be a
/// pixel nearer than a line that fits it. A line that is too long keeps the edges of its box, and
/// it runs on from the start of the box, as in CSS.
fn placed(label: &Label, c: &Control, cut: pango::EllipsizeMode, alignment: u32) -> (i32, u32) {
    let width = c.rect.w.max(offered(c.span));
    if wraps(&c.meta) || (width == c.rect.w && alignment < 2) {
        return (width, alignment);
    }
    let line = label.layout().copy();
    line.set_ellipsize(pango::EllipsizeMode::None);
    line.set_width(-1);
    if line.size().0 <= units(width as f32) {
        return (width, alignment);
    }
    let cut = cut != pango::EllipsizeMode::None;
    (c.rect.w, if cut { alignment } else { 0 })
}

pub(super) fn apply(label: &Label, c: &Control) {
    let attrs = attrs(c);
    if label.attributes().as_ref() != Some(&attrs) {
        label.set_attributes(Some(&attrs));
    }
    if c.kind != Kind::Text {
        return;
    }
    let face = c.meta.paragraph.unwrap_or_default();
    label.set_wrap(wraps(&c.meta));
    label.set_wrap_mode(pango::WrapMode::WordChar);
    label.set_lines(if face.clamp == 0 {
        -1
    } else {
        face.clamp.min(i32::MAX as u32) as i32
    });
    let cut = ellipsize(&c.meta, face.clamp);
    label.set_ellipsize(cut);
    label.set_overflow(if c.spills {
        gtk4::Overflow::Visible
    } else {
        gtk4::Overflow::Hidden
    });
    let alignment = c.style.map_or(0, |s| s.alignment);
    let (width, alignment) = placed(label, c, cut, alignment);
    label.set_width_request(width);
    label.set_max_width_chars(1);
    label.set_selectable(!c.meta.pointer_ignored);
    // A selectable label can trap Tab even when its focusable flag is off.
    label.set_can_focus(false);
    label.set_xalign(crate::font::xalign(alignment, face.rtl == Some(true)));
    if face.balance {
        let layout = label.layout().copy();
        layout.set_width(units(width as f32));
        label.set_width_request(balanced(&layout, width));
    }
}

#[cfg(test)]
#[path = "../../tests/desktop/text.rs"]
mod tests;
