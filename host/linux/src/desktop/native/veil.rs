//! The colour of a dialog's `::backdrop`. GTK draws the page's text and controls as widgets, over
//! the painted frame, so the colour needs a widget above them.
use super::*;

#[derive(Default)]
pub(crate) struct Veil(Option<(gtk4::Box, Background)>);

impl Veil {
    /// Lay `color` over `page` and under the dialog's card, or remove it.
    pub fn set(&mut self, root: &gtk4::Overlay, page: &ScrolledWindow, color: Option<u32>) {
        let Some(color) = color else {
            if let Some((layer, _)) = self.0.take() {
                root.remove_overlay(&layer);
            }
            return;
        };
        let (layer, background) = self.0.get_or_insert_with(|| {
            let layer = gtk4::Box::builder()
                .accessible_role(Ar::Presentation)
                .can_target(false)
                .build();
            root.add_overlay(&layer);
            layer.insert_after(root, Some(page));
            (layer, Background::default())
        });
        background.apply(layer, format!("background: #{color:08x};"));
    }
}
