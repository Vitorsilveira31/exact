//! Project the scene into GTK widgets. Each activation belongs to one shown target.
pub(super) mod aim;
pub(super) mod hover;
use super::*;
use exact_scene::{state, Role};
use gtk4::{
    accessible::State, AccessibleRole as Ar, AccessibleTristate as Tri, InputHints, InputPurpose,
    ProgressBar, ScrolledWindow, Spinner, StateFlags as Flags, TextView,
};
use std::cell::LazyCell;
use std::fmt::Write;

#[cfg(feature = "glass-trial")]
mod glass;

/// GTK keeps a direction for each widget, so the parts of a control do not follow it by themselves.
fn turn(widget: &Widget, direction: gtk4::TextDirection) {
    widget.set_direction(direction);
    let mut next = widget.first_child();
    while let Some(child) = next {
        turn(&child, direction);
        next = child.next_sibling();
    }
}

pub(super) struct DialogSlot {
    root: gtk4::Overlay,
    widgets: std::cell::OnceCell<DialogWidgets>,
}

pub(super) struct DialogWidgets {
    pub card: gtk4::Frame,
    pub content: gtk4::Overlay,
    popup: Fixed,
}

impl DialogSlot {
    pub(super) fn new(root: &gtk4::Overlay) -> Self {
        Self {
            root: root.clone(),
            widgets: Default::default(),
        }
    }

    pub(super) fn is_open(&self) -> bool {
        self.widgets.get().is_some_and(|d| d.card.get_visible())
    }

    pub(super) fn popup(&self) -> &Fixed {
        &self.widgets.get().expect("modal frame").popup
    }

    pub(super) fn display(&self, page: &ScrolledWindow, visible: bool) -> Option<&DialogWidgets> {
        let dialog = if visible {
            self.widgets.get_or_init(|| {
                let popup = Fixed::new();
                let content = dialog_content(&popup);
                let card = gtk4::Frame::builder()
                    .accessible_role(Ar::Dialog)
                    .child(&content)
                    .visible(false)
                    .halign(gtk4::Align::Center)
                    .valign(gtk4::Align::Center)
                    .build();
                card.add_css_class("background");
                self.root.add_overlay(&card);
                // Menus and notices can already be above the page.
                card.insert_after(&self.root, Some(page));
                DialogWidgets {
                    card,
                    content,
                    popup,
                }
            })
        } else {
            self.widgets.get()?
        };
        // A hidden parent must not prevent dismissal.
        if dialog.card.get_visible() != visible {
            dialog.card.set_visible(visible);
            page.set_sensitive(!visible);
            page.update_state(&[State::Hidden(visible)]);
        }
        visible.then_some(dialog)
    }
}

// GtkFixed measures wrapped labels at their minimum width. The worker
// already sized the dialog using the line breaks at the displayed width.
pub(super) fn dialog_content(popup: &Fixed) -> gtk4::Overlay {
    let content = gtk4::Overlay::new();
    content.add_overlay(popup);
    content.set_margin_top(12);
    content.set_margin_bottom(12);
    content.set_margin_start(12);
    content.set_margin_end(12);
    content
}

pub(super) fn wheel_step(
    shift: i32,
    mut events: impl Iterator<Item = (gdk::ScrollUnit, bool)>,
) -> bool {
    // A shifted document still needs its rows from the worker.
    shift == 0 && events.any(|(unit, stop)| unit == gdk::ScrollUnit::Wheel && !stop)
}

#[derive(Default)]
pub(super) struct Background(Option<(gtk4::CssProvider, String)>);

impl Background {
    pub fn apply(&mut self, w: &impl IsA<Widget>, properties: String) {
        self.set(w, properties, gtk4::STYLE_PROVIDER_PRIORITY_APPLICATION);
    }

    /// Style the widget over what `apply` gives it.
    pub fn cover(&mut self, w: &Widget, properties: String) {
        self.set(w, properties, gtk4::STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
    }

    // Keep the provider local to the widget and its session.
    fn set(&mut self, w: &impl IsA<Widget>, properties: String, priority: u32) {
        let sheet = if properties.is_empty() {
            properties
        } else {
            format!("* {{{properties}}}")
        };
        self.load(w, sheet, priority);
    }

    /// Replace what `apply` gave the widget with a whole style sheet.
    fn style(&mut self, w: &impl IsA<Widget>, sheet: String) {
        self.load(w, sheet, gtk4::STYLE_PROVIDER_PRIORITY_APPLICATION);
    }

    #[allow(deprecated)]
    fn load(&mut self, w: &impl IsA<Widget>, sheet: String, priority: u32) {
        if sheet.is_empty() && self.0.is_none() {
            return;
        }
        let (css, old) = self.0.get_or_insert_with(|| {
            let css = gtk4::CssProvider::new();
            w.style_context().add_provider(&css, priority);
            (css, String::new())
        });
        if sheet != *old {
            css.load_from_string(&sheet);
            // Clearing the last declaration can leave a cached background
            // in the next child snapshot, even after the style is empty.
            if sheet.is_empty() {
                w.queue_draw();
            }
            *old = sheet;
        }
    }
}

#[cfg(test)]
#[path = "../../tests/desktop/native.rs"]
mod tests;

fn push_fill(css: &mut String, kind: Kind, rgba: u32) {
    write!(css, "background: #{rgba:08x};").unwrap();
    if kind == Kind::Pressable {
        // The scene owns the fill, including any intermediate colors.
        css.push_str(" transition: none;");
    }
}

// A percentage of a box that is not square, and a corner that follows the box around it, can have
// another radius down than across.
pub(super) fn push_radii(css: &mut String, p: &exact_scene::Paint) {
    write!(
        css,
        "border-radius: {}px {}px {}px {}px / {}px {}px {}px {}px;",
        p.top_left_x,
        p.top_right_x,
        p.bottom_right_x,
        p.bottom_left_x,
        p.top_left_y,
        p.top_right_y,
        p.bottom_right_y,
        p.bottom_left_y
    )
    .unwrap();
}

// Insets keep GTK from adding border widths to the engine's allocation.
fn push_insets(css: &mut String, p: &exact_scene::Paint) {
    let start = css.len();
    for (x, y, colour) in [
        (0., p.top, p.top_light),
        (-p.right, 0., p.right_light),
        (0., -p.bottom, p.bottom_light),
        (p.left, 0., p.left_light),
    ] {
        if (x != 0. || y != 0.) && colour & 255 != 0 {
            let prefix = if css.len() == start {
                "box-shadow: "
            } else {
                ", "
            };
            write!(css, "{prefix}inset {x}px {y}px 0 #{colour:08x}").unwrap();
        }
    }
    if css.len() != start {
        css.push(';');
    }
}

pub(super) struct Native {
    #[cfg(feature = "providers")]
    pub child: Option<views::Mount>,
    pub widget: Widget,
    #[cfg(feature = "commands")]
    pub kept: Option<forms::Kept>,
    #[cfg(feature = "commands")]
    picker: Option<forms::picker::Field>,
    #[cfg(feature = "commands")]
    markdown: Option<markdown::Editor>,
    #[cfg(feature = "reader")]
    reader: Option<reader::Mount>,
    #[cfg(feature = "showcase")]
    pub(super) region: Option<Box<regions::Mount>>,
    pub parent: Option<Target>,
    content: Option<Fixed>,
    pub scroll: Option<scroll::Scroll>,
    background: Background,
    drawing: raster::Drawing,
    pub pose: Option<Rc<Cell<photo::Pose>>>,
    pub menu: Option<Box<layers::Command>>,
    #[cfg(all(feature = "commands", feature = "origin"))]
    pub link: Option<std::sync::Arc<origin::links::Link>>,
    handle: Option<Box<height::Mount>>,
    dataset: Option<String>,
    pub kind: Kind,
    role: Role,
    mouse_press: bool,
    asks_context: bool,
    pressed_state: bool,
    /// None until the control first says whether it is expanded.
    expanded_state: Option<bool>,
    described: bool,
    widget_facts: Option<Box<exact_core_engine::WidgetFacts>>,
    applying: LazyCell<Rc<Cell<bool>>>,
    edit: Option<Rc<FieldEdit>>,
    tint: Option<gtk4::CssProvider>,
}

fn label(halign: gtk4::Align) -> Label {
    Label::builder()
        .halign(halign)
        .ellipsize(pango::EllipsizeMode::End)
        .build()
}

fn captioned_symbol(button: &Button, c: &Control) {
    let row = button
        .child()
        .and_downcast::<gtk4::Box>()
        .filter(|row| {
            row.first_child()
                .is_some_and(|w| w.is::<gtk4::Image>() == c.symbol.is_some())
        })
        .unwrap_or_else(|| {
            let row = gtk4::Box::new(gtk4::Orientation::Horizontal, 4);
            let icon: Widget = if c.symbol.is_some() {
                gtk4::Image::new().upcast()
            } else {
                DrawingArea::new().upcast()
            };
            icon.set_accessible_role(gtk4::AccessibleRole::Presentation);
            icon.set_halign(gtk4::Align::Center);
            icon.set_valign(gtk4::Align::Center);
            row.append(&icon);
            let text = label(gtk4::Align::Center);
            row.append(&text);
            row.set_can_target(false);
            row.set_halign(gtk4::Align::Center);
            button.set_child(Some(&row));
            row
        });
    let tab = c.role == Role::Tab;
    row.set_orientation(if tab {
        gtk4::Orientation::Vertical
    } else {
        gtk4::Orientation::Horizontal
    });
    row.set_spacing(if tab { 0 } else { 4 });
    let icon = row.first_child().unwrap();
    if let Some(name) = c.symbol {
        icon.downcast_ref::<gtk4::Image>()
            .unwrap()
            .set_icon_name(Some(name));
    } else if let Some(graphic) = &c.graphic {
        graphic.apply(&icon, c.palette.dark);
    }
    icon.set_size_request(16, 16);
    let text = row.last_child().and_downcast::<Label>().unwrap();
    text.set_text(&c.title);
    text::apply(&text, c);
}

// A semantic container must leave its empty space available to controls
// underneath it. Disabling targeting on the whole widget also blocks children.
glib::wrapper! {
    struct Group(ObjectSubclass<GroupData>)
        @extends Fixed, Widget,
        @implements gtk4::Accessible, gtk4::Buildable, gtk4::ConstraintTarget;
}

#[derive(Default)]
struct GroupData {
    #[cfg(feature = "glass-trial")]
    surface: Cell<glass::Surface>,
    passive: Cell<bool>,
    single: Cell<bool>,
    // A previous frame may have installed a controller that stays attached.
    bound: Cell<bool>,
}

#[glib::object_subclass]
impl ObjectSubclass for GroupData {
    const NAME: &'static str = "ExactDesktopGroup";
    type Type = Group;
    type ParentType = Fixed;
}

impl ObjectImpl for GroupData {}
impl FixedImpl for GroupData {}
// SAFETY: A group has no class structure of its own, so its subclass inherits only that of `Fixed`.
unsafe impl IsSubclassable<fading::FadingData> for Group {}
// SAFETY: As above.
unsafe impl IsSubclassable<lined::RowData> for Group {}
// SAFETY: As above.
unsafe impl IsSubclassable<lined::FadingRowData> for Group {}
impl WidgetImpl for GroupData {
    #[cfg(feature = "glass-trial")]
    fn snapshot(&self, frame: &gtk4::Snapshot) {
        if glass::snapshot(&self.obj(), frame).is_none() {
            self.parent_snapshot(frame);
        }
    }

    fn contains(&self, x: f64, y: f64) -> bool {
        !self.passive.get() && self.parent_contains(x, y)
    }
}

fn gesture_data(c: &Control) -> Option<&String> {
    c.meta.dataset.as_ref().filter(|_| c.meta.has_gesture)
}

fn selection_keys(button: &Button) {
    let keys = gtk4::EventControllerKey::new();
    keys.connect_key_pressed(|keys, key, _, mods| {
        let forward = match key {
            gdk::Key::Left | gdk::Key::Up => false,
            gdk::Key::Right | gdk::Key::Down => true,
            _ => return glib::Propagation::Proceed,
        };
        if mods.intersects(gtk4::accelerator_get_default_mod_mask()) {
            return glib::Propagation::Proceed;
        }
        let current = keys.widget().unwrap();
        let parent = current.parent().unwrap();
        let mut next = current.clone();
        loop {
            let sibling = if forward {
                next.next_sibling().or_else(|| parent.first_child())
            } else {
                next.prev_sibling().or_else(|| parent.last_child())
            };
            let Some(widget) = sibling else { break };
            if widget == current {
                break;
            }
            // A button on its way out takes no focus.
            if widget.accessible_role() == current.accessible_role()
                && widget.is_sensitive()
                && widget.can_focus()
            {
                if let Some(button) = widget.downcast_ref::<Button>() {
                    button.grab_focus();
                    button.emit_clicked();
                    return glib::Propagation::Stop;
                }
            }
            next = widget;
        }
        glib::Propagation::Proceed
    });
    button.add_controller(keys);
}

// Input methods can use the surface's unmap notification to dismiss their
// popups. Keep the editor realized until those handlers have returned.
pub(super) async fn destroy(window: &Window) {
    // GTK still uses the window of a file dialog that has just opened (`files::Chooser::open`).
    window.set_sensitive(false);
    glib::timeout_future_with_priority(glib::Priority::LOW, std::time::Duration::ZERO).await;
    if let Some(surface) = window.surface() {
        let (send, unmapped) = futures_channel::oneshot::channel();
        let send = Cell::new(Some(send));
        let handler = surface.connect_mapped_notify(move |surface| {
            if !surface.is_mapped() {
                if let Some(send) = send.take() {
                    let _ = send.send(());
                }
            }
        });
        // Closing before the first map can cancel both notifications.
        let limit = if surface.is_mapped() { 250 } else { 0 };
        window.set_visible(false);
        let timeout = glib::timeout_future(std::time::Duration::from_millis(limit));
        let _ = select(unmapped, timeout).await;
        surface.disconnect(handler);
    }
    window.destroy();
}

pub(super) type Siblings = HashMap<Fixed, (Widget, Vec<Widget>)>;

// A lone bare button has no projected descendants to retire. If a later
// sibling arrives this frame, the button still heads the physical children.
pub(super) fn record(order: &mut Siblings, parent: &Fixed, child: &Widget) {
    if let Some(group) = parent.downcast_ref::<Group>() {
        let only = &group.imp().single;
        if only.take() {
            order.insert(parent.clone(), (parent.first_child().unwrap(), Vec::new()));
        } else if child.is::<Pressable>()
            && child.next_sibling().is_none()
            && parent.first_child().as_ref() == Some(child)
        {
            only.set(true);
            return;
        }
    }
    if let Some((_, rest)) = order.get_mut(parent) {
        rest.push(child.clone());
    } else {
        order.insert(parent.clone(), (child.clone(), Vec::new()));
    }
}

pub(super) fn restack<'a>(
    siblings: Siblings,
    retired: impl IntoIterator<Item = &'a Widget, IntoIter: Clone>,
    root: &gtk4::Overlay,
    editors: &Editors,
) {
    // GTK picks the next pointer target at unmap. A button can leave before
    // its row, so find the surviving container while the tree is intact.
    let retired = retired.into_iter();
    let mut pending = HashMap::new();
    for gone in retired.clone() {
        let flags = gone.state_flags();
        if !flags.intersects(Flags::PRELIGHT | Flags::ACTIVE | Flags::FOCUSED) {
            continue;
        }
        if let Some(parent) = std::iter::successors(gone.parent(), WidgetExt::parent)
            .filter_map(|w| w.downcast::<Fixed>().ok())
            .find(|parent| siblings.contains_key(parent))
        {
            if gone.is::<Button>() && gone.is_focus() {
                scroll::retire_press(gone, &parent);
            }
            *pending.entry(parent).or_insert(Flags::empty()) |=
                flags & (Flags::PRELIGHT | Flags::ACTIVE);
        }
    }
    for (parent, flags) in pending {
        if flags == Flags::PRELIGHT {
            let layout = parent.layout_manager().unwrap();
            layout.allocate(&parent, parent.width(), parent.height(), parent.baseline());
        }
    }
    for gone in retired {
        editors.forget(gone);
        let parent = gone.parent();
        if parent.as_ref() == Some(root.upcast_ref()) {
            root.remove_overlay(gone);
        } else if let Some(parent) = parent.and_downcast::<Fixed>() {
            parent.remove(gone);
        }
    }
    // A departing sibling can make every following child look out of order.
    for (container, (first, children)) in siblings {
        let mut previous = None;
        for child in std::iter::once(&first).chain(&children) {
            if child.prev_sibling().as_ref() != previous {
                child.insert_after(&container, previous);
            }
            previous = Some(child);
        }
    }
}

pub(super) mod content;
mod fading;
mod fields;
mod hints;
mod lined;
mod pressable;
#[cfg(feature = "commands")]
pub(super) mod ranges;
mod roles;
mod rows;
mod sets;
pub(super) mod veil;
use content::replace_entry;
pub(super) use content::{draw_input, mark_paint, replace_text};
pub(super) use fields::{editor, focused_node, keep_language, Editors};
use fields::{field_hints, field_state, FieldEdit};
pub(super) use pressable::{plain_caption, solid};
use pressable::{ButtonLook, Pressable};
pub(super) use roles::structure;
#[cfg(feature = "wayland-desktop")]
pub(super) use roles::structures;
use roles::{role, standalone_image};
pub(super) use rows::{plain as plain_row, Mounts};
pub(super) mod history;

impl Native {
    pub fn container(&self) -> &Fixed {
        self.scroll
            .as_ref()
            .map(|scroll| &scroll.content)
            .or(self.content.as_ref())
            .unwrap_or_else(|| self.widget.downcast_ref().unwrap())
    }

    pub fn holds_text(&self) -> bool {
        self.edit.is_some()
    }

    pub fn reusable(&self, c: &Control) -> bool {
        #[cfg(all(feature = "commands", feature = "origin"))]
        if self.link != c.link {
            return false;
        }
        #[cfg(feature = "providers")]
        if let Some(child) = &self.child {
            return self.parent == c.parent
                && c.child_data().is_ok_and(|(tag, _)| child.tag == tag);
        }
        #[cfg(feature = "showcase")]
        if !self.same_region(c) {
            return false;
        }
        let canvas =
            cfg!(any(feature = "canvas-trial", feature = "surfaces")) && c.kind == Kind::Canvas;
        (self.kind != Kind::Text
            || self.widget.is::<inline::Paragraph>() == inline::needs_paragraph(c))
            && self.menu == c.menu
            && self.mouse_press == c.meta.mouse_press
            && self.asks_context == layers::asks_context(&c.meta)
            && self.handle.as_ref().map(|m| &m.binding) == c.handle.as_ref().map(|h| &h.binding)
            && self.dataset.as_ref() == gesture_data(c)
            && self.content.is_some() == (c.group && (c.kind == Kind::Pressable || canvas))
            && self.kind == c.kind
            && self.role == c.role
            && (!canvas && standalone_image(c)) == self.widget.is::<DrawingArea>()
            && self.parent == c.parent
            && (c.fades && c.port.is_none()) == fading::fades(&self.widget)
            && lined::fits(&self.widget, c.row.is_some())
            && (c.multiline || c.port.is_some()) == self.widget.is::<ScrolledWindow>()
            && (c.kind != Kind::Progress
                || self.widget.is::<ProgressBar>() == (c.state & state::VALUED != 0))
    }

    #[cfg(feature = "reader")]
    pub fn ask(&mut self, ask: crate::host::asks::Ask) {
        if let Some(reader) = &mut self.reader {
            reader.ask(ask);
        }
    }

    pub(super) fn bind(
        c: &Control,
        tx: Sender<Action>,
        serial: Rc<Cell<u64>>,
        mounts: &Mounts,
        revealed: Option<Widget>,
        #[cfg(feature = "providers")] views: &views::Registry,
    ) -> Result<Self, String> {
        let applying: LazyCell<Rc<Cell<bool>>> = LazyCell::default();
        let edit = (c.kind == Kind::Field)
            .then(|| FieldEdit::new(c.target, serial.clone(), tx.clone(), mounts));
        let target = c.target;
        let motion = tx.clone();
        #[cfg(feature = "context-menus")]
        let context = tx.clone();
        #[cfg(feature = "commands")]
        let contacts = tx.clone();
        let drag = (tx.clone(), serial);
        let scroll = c
            .port
            .as_ref()
            .map(|_| scroll::Scroll::new(target, tx.clone()));
        let mut content = None;
        #[cfg(feature = "reader")]
        let reader =
            (c.kind == Kind::WebView).then(|| reader::Mount::new(tx.clone(), mounts.pages.clone()));
        #[cfg(feature = "commands")]
        let picker = c
            .picker
            .as_ref()
            .map(|_| forms::picker::Field::new(target, tx.clone()));
        #[cfg(feature = "commands")]
        let kept = forms::Kept::new(c, &tx, &applying);
        #[cfg(feature = "providers")]
        let mut child = None;
        let fresh = revealed.is_none();
        let widget: Widget = match c.kind {
            #[cfg(feature = "surfaces")]
            Kind::Canvas if let Some(drawn) = &c.drawn => {
                let view = mounts.surfaces.mount(c, drawn, &tx);
                content = Some(view.clone().upcast());
                view.upcast()
            }
            #[cfg(feature = "canvas-trial")]
            Kind::Canvas => {
                let layer = gtk4::Overlay::new();
                let drawing = DrawingArea::new();
                drawing.set_accessible_role(Ar::Presentation);
                drawing.set_can_target(false);
                layer.set_child(Some(&drawing));
                #[cfg(exact_canvas_draw)]
                let children = canvas::container();
                #[cfg(not(exact_canvas_draw))]
                let children = Fixed::new();
                layer.add_overlay(&children);
                layer.set_overflow(gtk4::Overflow::Hidden);
                content = Some(children);
                layer.upcast()
            }
            #[cfg(feature = "providers")]
            Kind::NativeView => {
                let mount = views.mount(c.child_data()?.0, target, tx.clone())?;
                let widget = mount.frame.clone().upcast();
                child = Some(mount);
                widget
            }
            #[cfg(feature = "commands")]
            Kind::Date | Kind::Time | Kind::File | Kind::Color => {
                picker.as_ref().unwrap().button.clone().upcast()
            }
            #[cfg(feature = "commands")]
            Kind::Select | Kind::Range => kept.as_ref().unwrap().widget(),
            #[cfg(feature = "commands")]
            Kind::Checkbox | Kind::Switch => forms::input(c, tx.clone(), applying.clone())?,
            #[cfg(feature = "reader")]
            Kind::WebView => reader.as_ref().unwrap().widget(),
            _ if standalone_image(c) => DrawingArea::new().upcast(),
            Kind::Scroll => scroll.as_ref().unwrap().window.clone().upcast(),
            Kind::Field if c.multiline => {
                let field = hints::new();
                let editor = edit.as_ref().unwrap();
                let observe = editor.observe(tx.clone(), field.upcast_ref(), applying.clone());
                field.connect_preedit_changed(move |_, text| observe(text));
                let (weak, writes) = (Rc::downgrade(editor), applying.clone());
                field.buffer().connect_insert_text(move |b, at, text| {
                    let Some(edit) = weak.upgrade() else { return };
                    let value = || b.text(&b.start_iter(), &b.end_iter(), true);
                    let Some(fits) = edit.cut(value, text, &writes) else {
                        return;
                    };
                    b.stop_signal_emission_by_name("insert-text");
                    b.insert(at, &text[..fits]);
                });
                editor.watch_buffer(&field.buffer(), applying.clone());
                ScrolledWindow::builder()
                    .child(&field)
                    .has_frame(true)
                    .build()
                    .upcast()
            }
            Kind::Field => {
                let field = Entry::new();
                field.set_width_chars(1);
                let text = field
                    .delegate()
                    .and_downcast::<gtk4::Text>()
                    .ok_or("GTK entry needs its text delegate")?;
                // GTK 4.14 uses the single-line drop length for its accessibility range.
                #[cfg(feature = "transfers")]
                text.set_truncate_multiline(true);
                let editor = edit.as_ref().unwrap();
                let observe = editor.observe(tx.clone(), text.upcast_ref(), applying.clone());
                text.connect_preedit_changed(move |_, text| observe(text));
                let (weak, writes) = (Rc::downgrade(editor), applying.clone());
                text.connect_insert_text(move |field, text, at| {
                    let Some(edit) = weak.upgrade() else { return };
                    let Some(fits) = edit.cut(|| field.text(), text, &writes) else {
                        return;
                    };
                    field.stop_signal_emission_by_name("insert-text");
                    field.insert_text(&text[..fits], at);
                });
                let changed = editor.changed(applying.clone());
                field.connect_changed(move |v| changed(v.text().into()));
                let submit = tx.clone();
                let weak = Rc::downgrade(editor);
                field.connect_activate(move |entry| {
                    let Some(editor) = weak.upgrade() else { return };
                    let _ = submit.send(Action::Submit(target, editor.focus_serial.get()));
                    if editor.advance.get() {
                        if let Some(root) = entry.root().and_then(|r| r.downcast::<Window>().ok()) {
                            root.child_focus(gtk4::DirectionType::TabForward);
                        }
                    }
                });

                field.upcast()
            }
            Kind::Text => {
                let text = label(gtk4::Align::Fill);
                text.set_xalign(0.);
                content::keep_measured(&text);
                if inline::needs_paragraph(c) {
                    inline::Paragraph::new(text, motion.clone()).upcast()
                } else {
                    text.upcast()
                }
            }
            Kind::Progress if c.state & state::VALUED != 0 => ProgressBar::new().upcast(),
            Kind::Progress => {
                let spinner = Spinner::new();
                spinner.start();
                spinner.upcast()
            }
            _ if c.group && !matches!(c.kind, Kind::Pressable | Kind::Button) => {
                revealed.unwrap_or_else(|| mounts.group(c))
            }
            _ if c.symbol.is_some() && !matches!(c.kind, Kind::Pressable | Kind::Button) => {
                gtk4::Image::from_icon_name(c.symbol.unwrap()).upcast()
            }
            _ => {
                let button = if c.kind == Kind::Pressable
                    && (c.row.is_some() || c.role == Role::Button && !c.group)
                {
                    let new = || mounts.button(c.row.is_some());
                    revealed.map_or_else(new, |w| w.downcast::<Button>().unwrap())
                } else {
                    Button::builder().has_frame(c.kind == Kind::Button).build()
                };
                if c.group {
                    let child = Fixed::new();
                    child.set_can_target(false);
                    button.set_child(Some(&child));
                    content = Some(child);
                }
                if c.parent.is_some() && matches!(c.role, Role::Radio | Role::Tab) {
                    selection_keys(&button);
                }
                let release = aim::button_release(&button, c)?;
                let menu = c.menu.clone();
                #[cfg(all(feature = "commands", feature = "origin"))]
                let link = c.link.clone();
                let click = move |_button: &Button| {
                    let release = release.as_ref().and_then(|read| read());
                    #[cfg(all(feature = "commands", feature = "origin"))]
                    if let Some(link) = &link {
                        return link.activate(_button, target, release, &tx);
                    }
                    let action = match (&menu, release) {
                        (Some(cmd), release) => Action::Menu(target, cmd.clone(), release),
                        (None, Some(release)) => Action::Click(target, release),
                        (None, None) => Action::Press(target),
                    };
                    let _ = tx.send(action);
                };
                if let Some(bare) = button.downcast_ref::<Pressable>() {
                    bare.imp().click.get_or_init(|| Box::new(click));
                } else {
                    button.connect_clicked(click);
                }
                button.upcast()
            }
        };
        #[cfg(feature = "commands")]
        if c.meta.semantic_tag.as_deref() == Some("label") {
            forms::label_click(&widget);
        }
        if c.meta.has_hover {
            let controller = gtk4::EventControllerMotion::new();
            let enter = motion.clone();
            controller.connect_enter(move |controller, _, _| {
                if let Some(r) = controller.widget().and_then(|w| aim::bounds(&w)) {
                    let _ = enter.send(Action::Hover(
                        target,
                        Some([r.x(), r.y(), r.width(), r.height()]),
                    ));
                }
            });
            controller.connect_leave(move |_| {
                let _ = motion.send(Action::Hover(target, None));
            });
            widget.add_controller(controller);
        }
        #[cfg(feature = "commands")]
        if c.meta.pointer.any() {
            let slider = match &kept {
                Some(forms::Kept::Range(slide)) => Some(slide.trail.clone()),
                _ => None,
            };
            contacts::attach(&widget, target, c.meta.pointer, slider, contacts.clone());
        }
        #[cfg(feature = "commands")]
        if let Some(paragraph) = widget.downcast_ref::<inline::Paragraph>() {
            if c.meta.hears_selection {
                paragraph.report_selection(target, contacts);
            }
        }
        #[cfg(feature = "context-menus")]
        if layers::asks_context(&c.meta) {
            layers::watch_context(&widget, target, c.kind == Kind::Field, &context);
        }
        if c.kind == Kind::Box && c.meta.tab_index == Some(0) {
            mounts.focus_ring(&widget);
            let click = gtk4::GestureClick::new();
            click.set_propagation_phase(gtk4::PropagationPhase::Capture);
            click.connect_pressed(|click, _, x, y| {
                let Some(group) = click.widget() else { return };
                let hit = group.pick(x, y, gtk4::PickFlags::DEFAULT);
                // A selectable label reports focusable even when it cannot take focus.
                let mut path = std::iter::successors(hit, WidgetExt::parent);
                let owner = path.find(|w| w.can_focus() && w.is_focusable());
                if owner.as_ref() == Some(&group) {
                    group.grab_focus();
                }
            });
            widget.add_controller(click);
        }
        fields::name_node(&widget, target);
        if let Some(role) = role(c).filter(|_| fresh) {
            let text = inline::label(&widget).map(|text| text.upcast_ref());
            text.unwrap_or(&widget).set_accessible_role(role);
        }
        Ok(Self {
            #[cfg(feature = "providers")]
            child,
            #[cfg(feature = "reader")]
            reader,
            #[cfg(feature = "commands")]
            kept,
            #[cfg(feature = "commands")]
            picker,
            #[cfg(feature = "commands")]
            markdown: None,
            handle: c
                .handle
                .as_ref()
                .map(|h| height::attach(&widget, h, target, drag)),
            widget,
            content,
            scroll,
            #[cfg(feature = "showcase")]
            region: None,
            background: Background::default(),
            drawing: raster::Drawing::default(),
            parent: c.parent,
            pose: None,
            dataset: gesture_data(c).cloned(),
            kind: c.kind,
            mouse_press: c.meta.mouse_press,
            asks_context: layers::asks_context(&c.meta),
            menu: c.menu.clone(),
            #[cfg(all(feature = "commands", feature = "origin"))]
            link: c.link.clone(),
            role: c.role,
            pressed_state: false,
            expanded_state: None,
            described: false,
            widget_facts: None,
            applying,
            edit,
            tint: None,
        })
    }

    #[allow(deprecated)]
    pub fn apply(&mut self, c: &Control, ack: u64, sources: &mut raster::Sources) {
        let w = &self.widget;
        if let Some(row) = c.row {
            lined::set(w, row.line);
        }
        if let (Some(mount), Some(handle)) = (&self.handle, &c.handle) {
            mount.displayed.set((handle.height, handle.deliveries));
        }
        if let Some(group) = w.downcast_ref::<Group>() {
            #[cfg(feature = "glass-trial")]
            glass::apply(group, c);
            if !rows::plain(c) {
                group.imp().bound.set(true);
            }
            if c.meta.tab_index == Some(0) {
                group.set_focusable(!c.hidden);
            }
            // What such an element holds can still tell it of the pointer.
            let ignored = c.meta.pointer_ignored && layers::hears_pointer(&c.meta);
            group.imp().passive.set(c.passive || ignored);
            group.imp().single.set(false);
            // Fixed clips by default, including a child's shadow and focus ring.
            w.set_overflow(if (c.passive || c.spills) && !c.meta.height_owner {
                gtk4::Overflow::Visible
            } else {
                gtk4::Overflow::Hidden
            });
        } else if c.meta.height_owner {
            w.set_overflow(gtk4::Overflow::Hidden);
        }
        if let (Some(scroll), Some(port)) = (&self.scroll, &c.port) {
            scroll.apply(port);
        }
        let mut properties = String::new();
        let pressable = w.downcast_ref::<Pressable>();
        if w.is::<Button>() {
            w.set_focus_on_click(!c.meta.retain_focus);
            if pressable.is_none() {
                // The allocated box includes the authored padding.
                properties.push_str("padding: 0; min-width: 0; min-height: 0; border-width: 0;");
            }
        }
        if let Some(icon) = w.downcast_ref::<gtk4::Image>() {
            if icon.icon_name().as_deref() != c.symbol {
                icon.set_icon_name(c.symbol);
            }
            icon.set_pixel_size(c.rect.w.min(c.rect.h));
            icon.set_direction(if c.rtl {
                gtk4::TextDirection::Rtl
            } else {
                gtk4::TextDirection::None
            });
        }
        if matches!(
            c.kind,
            Kind::Range | Kind::Switch | Kind::Select | Kind::Progress
        ) {
            let direction = match c.rtl {
                true => gtk4::TextDirection::Rtl,
                false => gtk4::TextDirection::Ltr,
            };
            if w.direction() != direction {
                turn(w, direction);
            }
        }
        if self.content.is_some() {
            properties.push_str("padding: 0; border: 0;");
        }
        if c.kind == Kind::Field {
            if let Some(size) = c.font.filter(|&size| size > 0.) {
                write!(properties, "font-size: {size}px;").unwrap();
            }
            text::from_meta(&c.meta, 0, None, c.language).push_face(&mut properties);
            if let Some(pair) = c.palette.caret {
                write!(properties, "caret-color: #{:08x};", c.palette.pick(pair)).unwrap();
            }
        }
        let look = ButtonLook::of(c);
        let prominent = look == ButtonLook::Prominent && c.enabled && !c.meta.destructive;
        let tinted = prominent && c.palette.accent.is_some();
        // GTK draws the face without an accent of the app, and the face of a disabled button.
        let themed = !tinted && (look == ButtonLook::Prominent || look == ButtonLook::Flat);
        if !themed && (c.palette.styled || (c.kind == Kind::Button && c.palette.accent.is_some())) {
            use exact_scene::ColourRole;
            let (face, label) = match c.kind {
                _ if tinted => (Some(ColourRole::AccentColor), ColourRole::AccentColorText),
                Kind::Button => (Some(ColourRole::ButtonFace), ColourRole::ButtonText),
                Kind::Field => (Some(ColourRole::Field), ColourRole::FieldText),
                _ => (None, ColourRole::CanvasText),
            };
            if let Some(fill) = face.and_then(|role| c.palette.role(role)) {
                write!(properties, "background: #{fill:08x};").unwrap();
            }
            if let Some(ink) = c.ink.or_else(|| c.palette.role(label)) {
                write!(properties, "color: #{ink:08x};").unwrap();
            }
        }
        if c.symbol.is_some() {
            let accent = c.palette.accent.filter(|_| look != ButtonLook::Prominent);
            if let Some(ink) = c
                .meta
                .tint
                .map(|pair| c.palette.pick(pair))
                .or(c.ink)
                .or_else(|| accent.map(|pair| c.palette.pick(pair)))
            {
                write!(properties, "color: #{ink:08x};").unwrap();
            }
        }
        if c.menu.as_ref().is_some_and(|m| m.opens()) {
            w.update_property(&[Property::HasPopup(true)]);
            w.update_state(&[State::Expanded(Some(false))]);
        }
        if c.role == Role::Menu {
            properties.push_str(
                "background-color: @theme_bg_color; box-shadow: 0 4px 12px #0003, 0 0 0 1px #0002;",
            );
        }
        if let Some(colour) = c.material {
            properties.push_str(&format!(
                "background: #{colour:08x}; box-shadow: inset 0 0 0 1px #18224020, inset 0 1px #ffffffaa;"
            ));
        }
        let solid = pressable.is_some_and(|button| button.update_face(c));
        if let Some(p) = c.background.filter(|_| !solid) {
            if p.background_light & 255 != 0 {
                push_fill(&mut properties, c.kind, p.background_light);
            }
            if c.material.is_some()
                || p.background_light & 255 != 0
                || p.top + p.right + p.bottom + p.left > 0.
            {
                push_radii(&mut properties, &p);
            }
            push_insets(&mut properties, &p);
        }
        hover::apply(&mut self.background, w, c, properties, tinted);
        w.set_sensitive(c.enabled);
        // A group can have a descendant that restores pointer-events:auto.
        w.set_can_target(c.group || !c.meta.pointer_ignored);
        let class = |name: &str, on| {
            if on {
                w.add_css_class(name)
            } else {
                w.remove_css_class(name)
            }
        };
        class("background", c.sticky.is_some());
        w.set_size_request(c.rect.w, c.rect.h);
        #[cfg(feature = "reader")]
        if let Some(reader) = &mut self.reader {
            reader.present(c.document.as_deref());
        }
        #[cfg(feature = "surfaces")]
        if let Some(view) = w.downcast_ref::<surface::View>() {
            view.apply(c);
        }
        w.set_opacity(hover::widget_opacity(c));
        let use_title = c.name.is_empty() && c.kind != Kind::Field;
        let name = if use_title { &c.title } else { &c.name };
        // A screen reader reads the label of a paragraph, whose own text has its spacers.
        let text = inline::label(w).map(|text| text.upcast_ref::<Widget>());
        let accessible = text.unwrap_or(w).upcast_ref::<gtk4::Accessible>();
        content::set_flags(accessible, c.hidden, c.state & state::BUSY != 0);
        let described = c.meta.described_by.is_some();
        // A text area is an editor in a scroller. A screen reader reads the editor.
        let area = editor(w);
        let field = area.as_ref().map(|field| field.upcast_ref());
        let spoken = field.or(text).unwrap_or(w);
        if std::mem::replace(&mut self.described, described) && !described {
            spoken.reset_property(gtk4::AccessibleProperty::Description);
        }
        // GTK 4.14 collapses several distinct roles in the AT-SPI bridge.
        // Changing a region's name must not replace the editors it contains.
        match c.role {
            Role::Region if name.trim().is_empty() => {
                spoken.reset_property(gtk4::AccessibleProperty::Description)
            }
            Role::Columnheader => spoken.update_property(&[Property::Description("column header")]),
            Role::Contentinfo => spoken.update_property(&[Property::Description("content info")]),
            Role::Main
            | Role::Navigation
            | Role::Banner
            | Role::Complementary
            | Role::Code
            | Role::Region
            | Role::Feed => {
                spoken.update_property(&[Property::Description(c.role.name())]);
            }
            _ => {}
        }
        if described {
            spoken.update_property(&[Property::Description(&c.description)]);
        }
        sets::apply(spoken, &mut self.widget_facts, c.meta.widget.as_deref());
        let selected = c.state & state::SELECTED != 0;
        let checked = c.state & state::CHECKED != 0;
        let pressed = c.state & state::PRESSED != 0;
        let tri = |yes| if yes { Tri::True } else { Tri::False };
        if c.state & (state::EXPANDED | state::COLLAPSED) != 0 {
            if self.expanded_state.replace(true).is_none() && w.is::<Button>() {
                disclosure::press_once(w);
            }
            w.update_state(&[State::Expanded(Some(c.state & state::EXPANDED != 0))]);
        } else if self.expanded_state == Some(true) {
            w.reset_state(gtk4::AccessibleState::Expanded);
            self.expanded_state = Some(false);
        }
        match c.role {
            Role::Tab | Role::Treeitem | Role::Option => {
                w.update_state(&[State::Selected(Some(selected))])
            }
            Role::Row | Role::Gridcell if selected => {
                w.update_state(&[State::Selected(Some(true))])
            }
            Role::Row | Role::Gridcell => w.reset_state(gtk4::AccessibleState::Selected),
            Role::Radio | Role::Menuitemradio | Role::Menuitemcheckbox => {
                w.update_state(&[State::Checked(tri(checked))])
            }
            _ if c.meta.toggle || pressed => {
                self.pressed_state = true;
                w.update_state(&[State::Pressed(tri(pressed))]);
            }
            _ if self.pressed_state => {
                // An unpressed toggle still has a state. An ordinary button has none.
                w.reset_state(gtk4::AccessibleState::Pressed);
                self.pressed_state = false;
            }
            _ => {}
        }
        class(
            "suggested-action",
            selected || checked || pressed || prominent,
        );
        if c.kind == Kind::Button {
            class("flat", look == ButtonLook::Flat);
        }
        class("destructive-action", c.meta.destructive);
        #[cfg(feature = "commands")]
        if let (Some(picker), Some(field)) = (&self.picker, &c.picker) {
            picker.update(c, field);
            return;
        }
        #[cfg(feature = "commands")]
        if let Some(form) = c.form.as_deref() {
            self.applying.set(true);
            forms::apply(w, form, c.rect.w, self.kept.as_ref());
            self.applying.set(false);
        }
        if pressable.is_some_and(|button| button.update_caption(c, sources)) {
            // The button draws this caption itself. It still needs its name below.
        } else if c.kind == Kind::Button
            && !c.title.is_empty()
            && (c.symbol.is_some() || c.graphic.is_some())
        {
            captioned_symbol(w.downcast_ref::<Button>().unwrap(), c);
        } else if let Some(photo) = &c.photo {
            // A button can replace its child. Only a direct drawing area keeps its callback.
            if !w.is::<DrawingArea>() || self.drawing.changed(photo) {
                photo.apply(w, c, sources);
            }
        } else if let Some(graphic) = &c.graphic {
            self.drawing = raster::Drawing::default();
            graphic.apply(w, c.palette.dark);
        } else if let Some(field) = w.downcast_ref::<Entry>() {
            field.set_editable(field_state(field, c));
            field.set_placeholder_text(c.meta.placeholder.as_deref());
            fields::speak_entry(field, c.language);
            field.set_visibility(!c.meta.secure);
            let (purpose, hints) = field_hints(&c.meta);
            field.set_input_purpose(purpose);
            field.set_input_hints(hints);
            let edit = self.edit.as_ref().unwrap();
            edit.limit.set(c.meta.maxlength());
            edit.advance.set(
                c.meta
                    .preferences
                    .as_ref()
                    .and_then(|p| p.enter_key.as_deref())
                    == Some("next"),
            );
            let differs = || field.text().as_str() != c.title;
            if edit.ready(ack, differs) && differs() {
                self.applying.set(true);
                history::invalidate(edit);
                replace_entry(field, &c.title);
                self.applying.set(false);
            }
            if let Some(text) = field
                .first_child()
                .and_then(|w| w.first_child())
                .filter(|w| w.css_name() == "placeholder")
            {
                if let Some(old) = self.tint.take() {
                    text.style_context().remove_provider(&old);
                }
                if let Some(colour) = c
                    .meta
                    .preferences
                    .as_ref()
                    .and_then(|p| p.placeholder_colour)
                    .map(|pair| c.palette.pick(pair))
                {
                    let css = gtk4::CssProvider::new();
                    css.load_from_string(&format!("* {{color: #{colour:08x};}}"));
                    text.style_context()
                        .add_provider(&css, gtk4::STYLE_PROVIDER_PRIORITY_APPLICATION);
                    self.tint = Some(css);
                }
            }
        } else if let Some(field) = &area {
            field.set_editable(field_state(field, c));
            let (purpose, hints) = field_hints(&c.meta);
            field.set_input_purpose(purpose);
            field.set_input_hints(hints);
            field.update_property(&[Property::Label(name), Property::MultiLine(true)]);
            let edit = self.edit.as_ref().unwrap();
            edit.limit.set(c.meta.maxlength());
            #[cfg(feature = "commands")]
            edit.markdown.set(c.meta.markup_markdown);
            hints::apply(field, c, edit);
            let buffer = field.buffer();
            fields::speak_area(field, c.language);
            let differs = || {
                let (a, b) = buffer.bounds();
                buffer.text(&a, &b, true).as_str() != c.title
            };
            #[cfg(feature = "commands")]
            let markdown = c.meta.markup_markdown || self.markdown.is_some();
            #[cfg(not(feature = "commands"))]
            let markdown = false;
            if edit.ready(ack, || markdown || differs()) {
                self.applying.set(true);
                if markdown {
                    #[cfg(feature = "commands")]
                    self.markdown
                        .get_or_insert_with(|| {
                            let tell = c.meta.has_select.then(|| edit.tell_formats());
                            markdown::Editor::new(field, tell)
                        })
                        .show(field, c.meta.markup_markdown, &c.title);
                } else if differs() {
                    replace_text(field, &c.title);
                }
                self.applying.set(false);
            }
        } else if let Some(bar) = w.downcast_ref::<ProgressBar>() {
            bar.set_fraction(f64::from(c.value.min(1_000_000)) / 1_000_000.);
        } else if let Some(button) = w.downcast_ref::<Button>().filter(|_| !c.group) {
            if let Some(icon) = c.symbol {
                button.set_icon_name(icon);
            } else {
                let text = button.child().and_downcast::<Label>().unwrap_or_else(|| {
                    let text = label(gtk4::Align::Center);
                    button.set_child(Some(&text));
                    text
                });
                text.set_text(&c.title);
                text::apply(&text, c);
            }
        } else if c.kind == Kind::Text {
            if let Some(text) = inline::label(w) {
                text::show(text, c);
            }
            if let Some(paragraph) = w.downcast_ref::<inline::Paragraph>() {
                paragraph.update(c);
            }
        }
        // Setting a label's text can replace its accessible name.
        content::set_name(accessible, name);
    }
}
