//! Symbols and vector drawings in the software frame (LLP 1271.003 D2).
use super::*;
use crate::host::artwork::{Art, Artwork, Part, Subject};
use exact_core_engine::VectorNodeRow;

/// Draw the symbol or `svg` at `id` over `rect`, in the colours it has now.
pub(super) fn draw(
    view: &View<'_>,
    frame: &mut Frame,
    id: u32,
    rect: Rect,
    (grid, clip): (crate::frame::Grid, Clip),
    alpha: u32,
    (palette, text): (Palette, u32),
) {
    let Some(artwork) = view.artwork else {
        return;
    };
    let dest = grid.rect(rect);
    let size = (dest.w.max(0) as u32, dest.h.max(0) as u32);
    if size.0 == 0 || size.1 == 0 || clip.within(rect).rect.is_empty() {
        return;
    }
    // A drawing keeps its own proportions, so draw it on equal sides and stretch the result over
    // a grid that a `scale` made denser on one axis. Sides that only round differently are equal.
    let (across, down) = grid.scale();
    let sides = match across.max(down) {
        most if most > across.min(down) * 1.5 => (
            (size.0 as f32 * most / across).round() as u32,
            (size.1 as f32 * most / down).round() as u32,
        ),
        _ => size,
    };
    let mut art = |subject, ink| {
        let art = Art {
            subject,
            ink,
            dark: palette.dark,
            size: sides,
        };
        if let Some(picture) = artwork.artist.borrow_mut().draw(&art) {
            let smooth = crate::frame::Sampling::Smooth;
            frame.blit(&picture, dest, &[], grid.clip(clip), (alpha, 0), smooth);
        }
    };
    if let Some(symbol) = artwork.symbols.get(&id) {
        let source = view
            .companion
            .node(id)
            .and_then(|m| m.image_source.as_ref());
        let Some(name) = source.and_then(|s| s.strip_prefix("symbol:")) else {
            return;
        };
        // `currentColor` where nothing sets a colour arrives as zeros.
        let tint = symbol
            .tint
            .filter(|t| *t != [0; 2] && palette.contrast().is_none())
            .map(|pair| palette.pick(pair))
            .or_else(|| symbol.role.and_then(|role| platform(palette, role.into())));
        art(Subject::Symbol(name), tint.unwrap_or(text));
    } else if let Some(rows) = artwork.vectors.get(&id) {
        let parts = parts(rows, palette, text);
        let subject = Subject::Vector {
            site: rows[0].0.site,
            parts: &parts,
        };
        art(subject, parts[0].current);
    } else if let Some(meta) = view.companion.node(id) {
        if let Some(source) = &meta.image_source {
            // `none` draws the file at its own size.
            let size = match meta.object_fit {
                4 => (u32::MAX, u32::MAX),
                _ => size,
            };
            artwork.artist.borrow_mut().drawn(source, size);
        }
    }
}

/// The parts of a drawing in the colours they have now. `text` stands for a colour that nothing sets.
pub(crate) fn parts(
    rows: &[(VectorNodeRow, Option<u32>)],
    palette: Palette,
    text: u32,
) -> Vec<Part<'_>> {
    let ink = |(kind, light, dark): (u32, u32, u32)| match kind {
        0 => text,
        2 => platform(palette, light).unwrap_or(text),
        _ => palette.pick([light, dark]),
    };
    let parts = rows.iter().map(|(row, parent)| Part {
        node: row.node,
        parent: *parent,
        site: row.site,
        current: ink(row.current),
        fill: ink(row.fill),
        stroke: ink(row.stroke),
        shape: &row.shape,
    });
    parts.collect()
}

fn platform(palette: Palette, role: u32) -> Option<u32> {
    palette.role(exact_scene::ColourRole::of(role)?)
}

/// Draw the symbol of a native button, whose layout has no box for it. The
/// result is the part of the button that its caption is centred in.
#[allow(clippy::too_many_arguments)]
pub(super) fn icon<const HARDWARE: bool>(
    view: &View<'_>,
    frame: &mut Frame,
    button: u32,
    caption: &str,
    (bounds, clip): (Rect, Clip),
    alpha: u32,
    colours: (Palette, u32),
    batch: &mut Option<&mut Vec<Quad>>,
    native: &mut impl Native,
) -> Option<Rect> {
    let artwork: &Artwork = view.artwork.filter(|all| !all.symbols.is_empty())?;
    let mut stack = vec![button];
    let mut after_text = false;
    let (id, symbol) = loop {
        let id = stack.pop()?;
        if view.snapshot.display_none(id) {
            continue;
        }
        if let Some(symbol) = artwork.symbols.get(&id) {
            break (id, symbol);
        }
        let item = view.snapshot.item(id)?;
        let words = view.snapshot.row::<Text>(id);
        after_text |= words.is_some_and(|(_, text)| !text.trim().is_empty());
        stack.extend(item.children.iter().rev());
    };
    finish::<HARDWARE>(frame, batch, native);
    let (side, axis) = (pixel(symbol.side), symbol.caption.unwrap_or_default());
    // What the symbol takes from the caption's part, and the caption's own extent.
    let (taken, text) = match caption.is_empty() {
        true => (0, 0),
        false => {
            let (width, height) = native.caption_size(view, button, caption);
            let text = if axis.column { height } else { width };
            (pixel(symbol.side + axis.gap), pixel(text))
        }
    };
    let flags = view.snapshot.item(button)?.node.flags;
    let mirrored = !axis.column && flags & flag::LAYOUTRTL != 0;
    let last = taken > 0 && (after_text ^ mirrored);
    let start = |room: i32| {
        let after = if last { text + taken - side } else { 0 };
        (room - taken.max(side) - text) / 2 + after
    };
    let (mut rect, mut rest) = (Rect::new(0, 0, side, side), bounds);
    let before = if last { 0 } else { taken };
    if axis.column {
        rect.x = bounds.x + (bounds.w - side) / 2;
        rect.y = bounds.y + start(bounds.h);
        rest.y += before;
        rest.h -= taken;
    } else {
        // An aligned title can use the entire remaining width. Keep its symbol
        // at the corresponding edge even when the title wraps.
        #[cfg(windows)]
        let aligned = view.caption_alignment(button) != 2;
        #[cfg(not(windows))]
        let aligned = false;
        let offset = if cfg!(windows)
            && (aligned || text.saturating_add(taken).saturating_add(24) > bounds.w)
        {
            if last {
                bounds.w - side - 12
            } else {
                12
            }
        } else {
            start(bounds.w)
        };
        rect.x = bounds.x + offset.clamp(0, (bounds.w - side).max(0));
        rect.y = bounds.y + (bounds.h - side) / 2;
        rest.x += before;
        rest.w -= taken;
    }
    let at = (native.grid(), clip.within(bounds));
    draw(view, frame, id, rect, at, alpha, colours);
    Some(rest)
}
