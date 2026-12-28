//! Rows of the sparse scene tables that a build carries only when its app uses them.

#[cfg(any(
    exact_text_line_ink,
    not(any(target_os = "android", exact_no_scene_colours))
))]
use super::wire::rgba_to_argb;
use exact_scene::Snapshot;

#[cfg(any(
    exact_text_language,
    not(any(target_os = "android", exact_no_scene_colours))
))]
pub(super) fn text_language(snapshot: &Snapshot, id: u32) -> &str {
    snapshot
        .row::<exact_scene::TextLanguage>(id)
        .map_or("", |(_, tag)| tag)
}

#[cfg(not(any(
    exact_text_language,
    not(any(target_os = "android", exact_no_scene_colours))
)))]
pub(super) fn text_language(_: &Snapshot, _: u32) -> &str {
    ""
}

#[cfg(any(
    exact_scroll_clip,
    not(any(target_os = "android", exact_no_scene_colours))
))]
pub(super) fn scroll_clip(snapshot: &Snapshot, id: u32) -> Option<[f32; 2]> {
    let row = snapshot.row::<exact_scene::ScrollClip>(id)?;
    Some([row.0.x, row.0.y])
}

#[cfg(not(any(
    exact_scroll_clip,
    not(any(target_os = "android", exact_no_scene_colours))
)))]
pub(super) fn scroll_clip(_: &Snapshot, _: u32) -> Option<[f32; 2]> {
    None
}

/// The most that a person can zoom the child of this scroller.
#[cfg(any(
    exact_scroll_zoom,
    not(any(target_os = "android", exact_no_scene_colours))
))]
pub(super) fn max_zoom(snapshot: &Snapshot, id: u32) -> Option<f32> {
    let (zoom, _) = snapshot.row::<exact_scene::ScrollZoom>(id)?;
    Some(zoom.max)
}

#[cfg(not(any(
    exact_scroll_zoom,
    not(any(target_os = "android", exact_no_scene_colours))
)))]
pub(super) fn max_zoom(_: &Snapshot, _: u32) -> Option<f32> {
    None
}

/// The ARGB of the underline and of the line through a text, or zero for one in the colour of the
/// letters. A transparent line has another value. The lines with a colour leave `flags`, whose bits 2 and 3 are the lines that the letters' paint draws.
#[cfg(any(
    exact_text_line_ink,
    not(any(target_os = "android", exact_no_scene_colours))
))]
pub(super) fn line_inks(
    snapshot: &Snapshot,
    id: u32,
    dark: bool,
    flags: &mut u8,
) -> Option<[u32; 2]> {
    let (row, _) = snapshot.row::<exact_scene::TextLineInk>(id)?;
    let pairs = [
        (row.underline_light, row.underline_dark),
        (row.through_light, row.through_dark),
    ];
    let mut inks = [0; 2];
    for (line, (light, on_dark)) in pairs.into_iter().enumerate() {
        if row.lines & (1 << line) != 0 {
            let ink = rgba_to_argb(if dark { on_dark } else { light });
            *flags &= !(4 << line);
            inks[line] = ink.max(1);
        }
    }
    Some(inks)
}

#[cfg(not(any(
    exact_text_line_ink,
    not(any(target_os = "android", exact_no_scene_colours))
)))]
pub(super) fn line_inks(_: &Snapshot, _: u32, _: bool, _: &mut u8) -> Option<[u32; 2]> {
    None
}

/// The picture that an image shows until its own is ready, and the milliseconds of the fade.
#[cfg(any(
    exact_image_fade,
    not(any(target_os = "android", exact_no_scene_colours))
))]
pub(super) fn push_stand_in(buf: &mut Vec<u8>, snapshot: &Snapshot, id: u32) {
    if let Some((image, source)) = snapshot.row::<exact_scene::ImageStandIn>(id) {
        buf.push(0x2e);
        super::push_f32(buf, image.fade);
        super::push_str(buf, source);
    }
}

#[cfg(not(any(
    exact_image_fade,
    not(any(target_os = "android", exact_no_scene_colours))
)))]
pub(super) fn push_stand_in(_: &mut Vec<u8>, _: &Snapshot, _: u32) {}
