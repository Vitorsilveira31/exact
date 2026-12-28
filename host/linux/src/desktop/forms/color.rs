//! A button that shows a colour and opens GTK's colour dialog.
use super::*;
use exact_core_engine::forms::Picker;
use gtk4::{gdk::RGBA, gio};

/// Read six hex digits in either case. An empty or malformed value shows black.
fn color(value: &str) -> RGBA {
    let simple = value.len() == 7 && value.starts_with('#');
    let parsed = simple.then(|| RGBA::parse(value).ok()).flatten();
    parsed.unwrap_or(RGBA::BLACK)
}

fn text(color: &RGBA) -> String {
    let part = |part: f32| (part * 255.).round() as u8;
    let [r, g, b] = [color.red(), color.green(), color.blue()].map(part);
    format!("#{r:02x}{g:02x}{b:02x}")
}

pub(super) struct Swatch {
    face: DrawingArea,
    shown: Rc<Cell<RGBA>>,
    dialog: RefCell<Option<gio::Cancellable>>,
}

impl Swatch {
    pub fn new(button: &Button) -> Self {
        let shown = Rc::new(Cell::new(RGBA::BLACK));
        let face = DrawingArea::builder()
            .margin_top(6)
            .margin_bottom(6)
            .margin_start(6)
            .margin_end(6)
            .build();
        let ink = shown.clone();
        face.set_draw_func(move |_, cr, _, _| {
            cr.set_source_color(&ink.get());
            let _ = cr.paint();
        });
        button.set_child(Some(&face));
        Self {
            face,
            shown,
            dialog: RefCell::default(),
        }
    }

    pub fn update(&self, button: &Button, name: &str, value: &str) {
        self.shown.set(color(value));
        self.face.queue_draw();
        let name = if name.is_empty() {
            "Choose color"
        } else {
            name
        };
        button.update_property(&[
            Property::Label(name),
            Property::Description(&text(&self.shown.get())),
            Property::HasPopup(true),
        ]);
    }

    pub fn cancel(&self) {
        if let Some(dialog) = self.dialog.take() {
            dialog.cancel();
        }
    }

    pub fn open(&self, parent: &Window, field: Arc<Picker>, target: Target, tx: Sender<Action>) {
        let open = self.dialog.borrow().clone();
        if open.is_some_and(|dialog| !dialog.is_cancelled()) {
            return;
        }
        let dialog = gtk4::ColorDialog::builder()
            .modal(true)
            .with_alpha(false)
            .build();
        let cancel = gio::Cancellable::new();
        self.dialog.replace(Some(cancel.clone()));
        let from = self.shown.get();
        dialog.choose_rgba(
            Some(parent),
            Some(&from),
            Some(&cancel.clone()),
            move |chosen| {
                let retired = cancel.is_cancelled();
                // The button can open another dialog from here on.
                cancel.cancel();
                let Some(chosen) = chosen.ok().filter(|_| !retired) else {
                    return;
                };
                let value = text(&chosen);
                if value != field.value {
                    let _ = tx.send(Action::Pick(target, field, value));
                }
            },
        );
    }
}
