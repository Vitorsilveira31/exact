//! A page without what the renderer does not draw.
use crate::{Page, Pictures, Scheme, Vectors, lower};
use exact_painted::{Clipper, Drawing, SHADOW, VIEWS};

/// Lowers a page as [`lower`] does, without the drawings that it refuses, and gives why it refused
/// them. It gives no reason for what the host's own views show: controls, a video and the like,
/// and shadows.
pub fn lower_rest(
    mut display: Vec<Drawing>,
    clippers: &[Clipper],
    pictures: &Pictures,
    vectors: &Vectors,
    scheme: Scheme,
    scale: f32,
) -> (Option<Page>, Vec<String>) {
    let lowered = |list: &[Drawing]| lower(list, clippers, pictures, vectors, scheme, scale);
    if let Ok(page) = lowered(&display) {
        return (Some(page), vec![]);
    }
    let mut refused = vec![];
    display.retain_mut(|drawing| {
        drawing.unread.take_if(|what| *what == SHADOW);
        let own_view = drawing.unread.is_some_and(|what| VIEWS.contains(&what));
        drawing.drawn_by_role.is_none() && !own_view
    });
    display.retain(|drawing| {
        let why = lowered(std::slice::from_ref(drawing)).err();
        let draws = why.is_none();
        refused.extend(why);
        draws
    });
    let page = lowered(&display).map_err(|why| refused.push(why)).ok();
    (page, refused)
}
