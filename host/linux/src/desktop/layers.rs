//! GTK projects the worker's menu stack into the window overlay. Native
//! scroll offsets are known only after GTK allocates each anchor.
use super::*;
use exact_core_engine::terminal_menus::Binding;

#[derive(Clone, PartialEq, Eq)]
pub(super) struct Command {
    binding: Binding,
    serial: u64,
}

impl Command {
    pub fn opens(&self) -> bool {
        !self.binding.hide
    }
    pub fn read(surface: &backend::Surface<'_>, node: u32) -> Option<Box<Self>> {
        let scene = surface.view.snapshot;
        let open = surface.view.menus.map_or(&[][..], |m| &m.stack);
        let binding = surface
            .view
            .companion
            .menu_binding(scene, node, open, |n| surface.nav.covered(scene, n))?;
        // An outside click can dismiss one menu and open its sibling.
        // Only an item inside a menu depends on that stack's lifetime.
        let serial = if binding.parent.is_some() {
            surface.view.menus?.serial
        } else {
            0
        };
        // A new caption keeps the button's widget and the presses that are on their way.
        let binding = binding.unnamed();
        Some(Box::new(Self { binding, serial }))
    }
}

#[derive(Default)]
pub(super) struct Stack {
    active: u64,
    serial: u64,
    bindings: Vec<Binding>,
    /// The boxes that the menus of `bindings` name.
    anchors: Vec<Option<Target>>,
    hint: Option<Binding>,
}

impl Stack {
    pub fn menu_open(&self) -> bool {
        !self.bindings.is_empty()
    }

    pub fn hint_open(&self) -> bool {
        self.hint.is_some()
    }

    #[cfg(test)]
    pub fn shown(&self) -> (u64, u64) {
        (self.active, self.serial)
    }

    /// Whether this control is the root of the open hint.
    pub fn is_hint(&self, target: Target) -> bool {
        let root = self.hint.as_ref().map(|h| h.root);
        root.is_some_and(|r| (r.node, r.generation) == (target.node, target.generation))
    }

    pub fn read(surface: &backend::Surface<'_>, active: u64) -> Self {
        let Some(menus) = surface.view.menus else {
            return Self::default();
        };
        let anchor = |b: &Binding| {
            let node = surface.view.companion.anchor(b.root.node)?;
            Some(Target {
                visit: active,
                node,
                generation: surface.view.snapshot.item(node)?.node.generation,
            })
        };
        Self {
            active,
            serial: menus.serial,
            anchors: menus.stack.iter().map(anchor).collect(),
            bindings: menus.stack.clone(),
            hint: menus.hint.as_deref().cloned(),
        }
    }
}

/// Whether an element handles a pointer event.
pub(super) fn hears_pointer(meta: &exact_core_engine::TerminalNodeMeta) -> bool {
    #[cfg(feature = "commands")]
    return meta.pointer.any();
    #[cfg(not(feature = "commands"))]
    {
        let _ = meta;
        false
    }
}

/// Whether an element answers a secondary click.
pub(super) fn asks_context(meta: &exact_core_engine::TerminalNodeMeta) -> bool {
    #[cfg(feature = "context-menus")]
    return meta.has_context || meta.context_popover.is_some();
    #[cfg(not(feature = "context-menus"))]
    {
        let _ = meta;
        false
    }
}

#[cfg(feature = "context-menus")]
const CONTEXT: &str = "context";

/// Ask for the context menu of `widget` on a right click, the Menu key and Shift+F10.
/// It hears them before GTK's labels, which would open a menu of their own.
#[cfg(feature = "context-menus")]
pub(super) fn watch_context(widget: &Widget, target: Target, field: bool, tx: &Sender<Action>) {
    // The closest element that asks answers. A field inside it keeps its edit menu.
    let owns = move |owner: &Widget, from: Option<Widget>| {
        let edits = |w: &Widget| !field && (w.is::<gtk4::Text>() || w.is::<gtk4::TextView>());
        let asks = |w: &Widget| {
            let all = w.observe_controllers();
            let mut all = all.iter::<glib::Object>().flatten();
            all.any(|c| {
                let c = c.downcast_ref::<gtk4::EventController>();
                c.and_then(|c| c.name()).as_deref() == Some(CONTEXT)
            })
        };
        let mut path = std::iter::successors(from, |w| w.parent());
        path.find(|w| w == owner || edits(w) || asks(w)).as_ref() == Some(owner)
    };
    let watch = |controller: &gtk4::EventController| {
        controller.set_name(Some(CONTEXT));
        controller.set_propagation_phase(gtk4::PropagationPhase::Capture);
        widget.add_controller(controller.clone());
    };
    let click = gtk4::GestureClick::new();
    click.set_button(gdk::BUTTON_SECONDARY);
    let send = tx.clone();
    click.connect_pressed(move |click, _, x, y| {
        let widget = click.widget().unwrap();
        let window = widget.root().unwrap();
        let point = graphene::Point::new(x as f32, y as f32);
        let at = widget.compute_point(&window, &point);
        let picked = widget.pick(x, y, gtk4::PickFlags::DEFAULT);
        let label = picked.clone().and_downcast::<Label>();
        let owned = owns(&widget, picked);
        if let Some(p) = at.filter(|_| owned) {
            click.set_state(gtk4::EventSequenceState::Claimed);
            let at = [p.x().round() as i32, p.y().round() as i32, 0, 0];
            let text = label.filter(|l| l.is_selectable()).map(|label| {
                let (answer, free) = futures_channel::oneshot::channel();
                let place = widget.compute_point(&label, &point).unwrap_or(point);
                let label = label.downgrade();
                glib::spawn_future_local(async move {
                    let free = free.await.unwrap_or(false);
                    if let Some(label) = label.upgrade().filter(|l| free && l.is_mapped()) {
                        open_text_menu(&label, place);
                    }
                });
                answer
            });
            let _ = send.send(Action::Context(target, at, text));
        }
    });
    watch(click.upcast_ref());
    let keys = gtk4::EventControllerKey::new();
    let send = tx.clone();
    keys.connect_key_pressed(move |keys, key, _, mods| {
        let held = mods & gtk4::accelerator_get_default_mod_mask();
        let asks = key == gdk::Key::Menu && held.is_empty()
            || key == gdk::Key::F10 && held == gdk::ModifierType::SHIFT_MASK;
        let owner = keys.widget().unwrap();
        let window = owner.root().filter(|_| asks);
        let anchor = window.and_then(|w| {
            let focus = w.focus().filter(|f| owns(&owner, Some(f.clone())))?;
            bounds(&focus, &w)
        });
        let Some(anchor) = anchor else {
            return glib::Propagation::Proceed;
        };
        let _ = send.send(Action::Context(target, anchor, None));
        glib::Propagation::Stop
    });
    watch(keys.upcast_ref());
}

/// Open the menu that GTK gives a selectable label, at a place in the label. GTK's own
/// action opens it where the selection is.
#[cfg(feature = "context-menus")]
fn open_text_menu(label: &Label, place: graphene::Point) {
    let _ = label.activate_action("menu.popup", None);
    let mut parts = std::iter::successors(label.first_child(), |w| w.next_sibling());
    if let Some(menu) = parts.find_map(|w| w.downcast::<gtk4::PopoverMenu>().ok()) {
        let (x, y) = (place.x() as i32, place.y() as i32);
        menu.set_pointing_to(Some(&gdk::Rectangle::new(x, y, 1, 1)));
    }
}

pub(in crate::desktop) fn bounds(widget: &Widget, within: &impl IsA<Widget>) -> Option<[i32; 4]> {
    let b = widget.compute_bounds(within)?;
    Some([b.x(), b.y(), b.width(), b.height()].map(|v| v.round() as i32))
}

/// Where `widget` lies in `root`, while some of it shows in every port around it.
fn showing(widget: &Widget, root: &Widget) -> Option<[i32; 4]> {
    let around = std::iter::successors(widget.parent(), |w| w.parent()).take_while(|w| w != root);
    let ports = around.filter(|w| w.overflow() == gtk4::Overflow::Hidden);
    let mut shown = widget.compute_bounds(root)?;
    for port in ports.chain([root.clone()]) {
        shown = shown.intersection(&port.compute_bounds(root)?)?;
    }
    (widget.is_mapped() && shown.area() > 0.).then(|| bounds(widget, root))?
}

/// Give the focus back, with the caret where it was in a field.
pub(super) fn refocus(widget: &Widget) {
    match widget.downcast_ref::<gtk4::Text>() {
        Some(field) => field.grab_focus_without_selecting(),
        None => widget.grab_focus(),
    };
}

struct Layer {
    root: Widget,
    /// A context menu belongs to a place in the window, not to a button.
    opener: Option<Widget>,
    /// The box that stands in for the opener's place.
    anchor: Option<Widget>,
    items: Vec<(Widget, bool)>,
}

#[derive(Default)]
struct Shown {
    stack: Stack,
    layers: Vec<Layer>,
    outside: bool,
    /// What had the focus before a context menu.
    back: Option<glib::WeakRef<Widget>>,
}

impl Shown {
    fn dismiss(&self, tx: &Sender<Action>, depth: usize) {
        let _ = tx.send(Action::Dismiss(self.stack.active, self.stack.serial, depth));
    }

    fn key(&self, tx: &Sender<Action>, key: gdk::Key) -> bool {
        let Some(top) = self.layers.last() else {
            return false;
        };
        let depth = self.layers.len() - 1;
        let at = top.items.iter().position(|(w, _)| w.has_focus());
        let len = top.items.len();
        use gdk::Key as K;
        match key {
            K::Left | K::Escape => self.dismiss(tx, depth),
            K::Right => {
                if let Some((widget, true)) = at.and_then(|i| top.items.get(i)) {
                    if let Some(button) = widget.downcast_ref::<Button>() {
                        button.emit_clicked();
                    }
                }
            }
            K::Tab | K::ISO_Left_Tab => self.dismiss(tx, 0),
            K::Down | K::Up | K::Home | K::End if len > 0 => {
                let next = match key {
                    K::Down => at.map_or(0, |i| (i + 1) % len),
                    K::Up => (at.unwrap_or(0) + len - 1) % len,
                    K::Home => 0,
                    _ => len - 1,
                };
                top.items[next].0.grab_focus();
            }
            _ => return false,
        }
        true
    }
}

pub(super) struct Display {
    pub root: gtk4::Overlay,
    hints: Rc<std::cell::OnceCell<Rc<hint::Hints>>>,
    hint_delays: [Option<u16>; 2],
    tx: Sender<Action>,
    shown: Rc<RefCell<Shown>>,
}

impl Display {
    pub fn new(
        root: &gtk4::Overlay,
        window: &Window,
        tx: Sender<Action>,
        hint_delays: [Option<u16>; 2],
    ) -> Self {
        let shown = Rc::new(RefCell::new(Shown::default()));
        let state = shown.clone();
        root.connect_get_child_position(move |root, child| {
            let shown = state.borrow();
            let i = shown.layers.iter().position(|layer| &layer.root == child)?;
            let Layer { opener, anchor, .. } = &shown.layers[i];
            let rect = match (opener, shown.stack.bindings[i].anchor) {
                (Some(opener), _) => anchor
                    .as_ref()
                    .and_then(|anchor| showing(anchor, root.upcast_ref()))
                    .or_else(|| bounds(opener, root))?,
                (None, at) => {
                    let ([x, y, w, h], [left, top, ..]) =
                        (at?, bounds(root.upcast_ref(), &root.root()?)?);
                    [x - left, y - top, w, h]
                }
            };
            let w = child.width_request();
            let h = child.height_request();
            let size = (root.width() as u32, root.height() as u32);
            let (x, y) = shown.stack.bindings[i].place(rect, [w, h], size);
            Some(gdk::Rectangle::new(x, y, w, h))
        });
        let state = shown.clone();
        let send = tx.clone();
        let hints = Rc::<std::cell::OnceCell<Rc<hint::Hints>>>::default();
        let front = Rc::downgrade(&hints);
        let keys = gtk4::EventControllerKey::new();
        keys.set_propagation_phase(gtk4::PropagationPhase::Capture);
        keys.connect_key_pressed(move |_, key, _, mods| {
            // A hint lies in front of the menus.
            let hint = front.upgrade().and_then(|h| h.get().cloned());
            if hint.is_some_and(|h| h.key(key))
                || !mods.intersects(gdk::ModifierType::ALT_MASK | gdk::ModifierType::CONTROL_MASK)
                    && state.borrow().key(&send, key)
            {
                glib::Propagation::Stop
            } else {
                glib::Propagation::Proceed
            }
        });
        window.add_controller(keys);
        let state = shown.clone();
        let press = gtk4::GestureClick::new();
        let send = tx.clone();
        press.set_button(0);
        press.set_propagation_phase(gtk4::PropagationPhase::Capture);
        press.connect_pressed(move |click, _, x, y| {
            let mut shown = state.borrow_mut();
            if shown.layers.is_empty() {
                return;
            }
            let hit = click
                .widget()
                .and_then(|w| w.pick(x, y, gtk4::PickFlags::DEFAULT));
            let inside = |w: &Widget| hit.as_ref().is_some_and(|h| h == w || h.is_ancestor(w));
            if !shown
                .layers
                .iter()
                .any(|l| inside(&l.root) || l.opener.as_ref().is_some_and(inside))
            {
                shown.outside = true;
                shown.dismiss(&send, 0);
                let asked = shown.stack.bindings[0].anchor.is_some();
                let back = shown.back.as_ref().filter(|_| asked);
                let back = back.and_then(|w| w.upgrade());
                drop(shown);
                // What the click lands on can then take the focus.
                if let Some(widget) = back {
                    refocus(&widget);
                }
            }
        });
        window.add_controller(press);
        Self {
            root: root.clone(),
            hints,
            hint_delays,
            tx,
            shown,
        }
    }

    /// The first button with a hint sets up what a window needs to show one.
    pub fn watch_hint(&self, button: &Widget, target: Target) {
        self.hints
            .get_or_init(|| hint::Hints::attach(&self.root, self.tx.clone(), self.hint_delays))
            .watch(button, target);
    }

    pub fn mount(&self, stack: &Stack, widget: &Widget, target: Target) {
        match self.hints.get().filter(|_| stack.is_hint(target)) {
            Some(hints) => hints.hold(widget),
            None => self.root.add_overlay(widget),
        }
    }

    pub fn update(&self, stack: Stack, widgets: &HashMap<Target, Native>) -> Option<Widget> {
        if let Some(hints) = self.hints.get() {
            let opener = stack.hint.as_ref().and_then(|hint| {
                let target = Target {
                    visit: stack.active,
                    node: hint.opener.node,
                    generation: hint.opener.generation,
                };
                Some((target, &widgets.get(&target)?.widget))
            });
            hints.present(stack.hint.as_ref(), opener);
        }
        let mut previous = self.shown.borrow_mut();
        if previous.layers.is_empty() && stack.bindings.is_empty() {
            return None;
        }
        let mut layers = Vec::new();
        let lookup = |o: exact_core_engine::terminal_menus::Occurrence| {
            widgets
                .get(&Target {
                    visit: stack.active,
                    node: o.node,
                    generation: o.generation,
                })
                .map(|n| n.widget.clone())
        };
        for (b, anchor) in stack.bindings.iter().zip(&stack.anchors) {
            let opener = lookup(b.opener).filter(|_| b.anchor.is_none());
            let Some(root) = lookup(b.root).filter(|_| opener.is_some() || b.anchor.is_some())
            else {
                *previous = Shown::default();
                return None;
            };
            let mut items = Vec::new();
            // Native button metrics reserve a minimum regardless of label length.
            // Measure unellipsized labels before the engine chooses a side.
            let mut width = root.width_request();
            let mut buttons = Vec::new();
            let mut child = root.first_child();
            while let Some(w) = child {
                child = w.next_sibling();
                let Some(button) = w.downcast_ref::<Button>() else {
                    continue;
                };
                if let Some(label) = button.child().and_downcast::<Label>() {
                    let layout = label.layout().copy();
                    layout.set_width(-1);
                    width = width.max(layout.pixel_size().0 + 24);
                }
                buttons.push(button.clone());
                if w.is_sensitive() {
                    items.push((
                        w.clone(),
                        w.accessible_role() == gtk4::AccessibleRole::MenuItem,
                    ));
                }
            }
            let extra = (width.min(self.root.width()) - root.width_request()).max(0);
            if extra > 0 {
                root.set_width_request(root.width_request() + extra);
                for button in buttons {
                    button.set_width_request(button.width_request() + extra);
                }
            }
            if let Some(opener) = &opener {
                opener.update_state(&[gtk4::accessible::State::Expanded(Some(true))]);
            }
            let anchor = anchor.as_ref().and_then(|t| widgets.get(t));
            layers.push(Layer {
                root,
                opener,
                anchor: anchor.map(|n| n.widget.clone()),
                items,
            });
        }
        if exact_core_engine::terminal_menus::turn(&mut previous.stack.bindings, &stack.bindings) {
            self.root.queue_allocate();
        }
        let back = previous.back.take().or_else(|| {
            let focus = self.root.root()?.focus()?;
            Some(focus.downgrade())
        });
        let old = &previous.stack.bindings;
        let focus = if old == &stack.bindings {
            None
        } else if old.starts_with(&stack.bindings) {
            let trigger = old[stack.bindings.len()].opener;
            let t = Target {
                visit: previous.stack.active,
                node: trigger.node,
                generation: trigger.generation,
            };
            match old[stack.bindings.len()].anchor {
                Some(_) => back.as_ref().and_then(|w| w.upgrade()),
                None => widgets.get(&t).map(|n| n.widget.clone()),
            }
            .filter(|_| !previous.outside)
        } else {
            layers
                .last()
                .and_then(|l| l.items.first())
                .map(|(w, _)| w.clone())
        };
        *previous = Shown {
            back: back.filter(|_| !stack.bindings.is_empty()),
            stack,
            layers,
            outside: false,
        };
        focus
    }
}

#[cfg(all(test, feature = "context-menus"))]
#[path = "layers_tests.rs"]
pub(super) mod tests;
