//! Visible commands for a window's assistive technology client.
use super::*;
use display::{frame::Grid, paint::Control, Rect};
use exact_scene::{flag, state, Authored, Role};
use std::sync::{Mutex, Weak};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Id {
    session: u64,
    pub(super) node: u32,
    pub(super) generation: u32,
    pub(super) appeared: u64,
}

#[derive(Debug, PartialEq)]
pub struct Button {
    pub id: Id,
    pub name: String,
    /// Space-separated shortcuts from the presented button's aria-keyshortcuts.
    pub shortcuts: String,
    pub bounds: Rect,
    pub enabled: bool,
    pub focused: bool,
}

#[derive(Default)]
struct Shown {
    version: u64,
    focus: Option<u32>,
    #[cfg(windows)]
    window: usize,
    buttons: Arc<[Button]>,
}

#[derive(Clone, Default)]
pub(super) struct Slot(Arc<std::sync::OnceLock<Mutex<Weak<Mutex<Shown>>>>>);

#[derive(Clone)]
pub struct Watch {
    targets: Targets,
    shown: Arc<Mutex<Shown>>,
}

impl Targets {
    /// Request the commands at the next presentation. Send Expose for an idle window.
    pub fn watch_buttons(&self) -> Watch {
        let mut slot = self.buttons.0.get_or_init(Default::default).lock().unwrap();
        let shown = slot.upgrade().unwrap_or_default();
        *slot = Arc::downgrade(&shown);
        Watch {
            targets: self.clone(),
            shown,
        }
    }
}

impl Watch {
    #[cfg(windows)]
    pub(super) fn notify(&self, window: usize) {
        self.shown.lock().unwrap().window = window;
    }

    pub fn current(&self) -> Arc<[Button]> {
        self.shown.lock().unwrap().buttons.clone()
    }

    pub fn invoke(&self, id: Id) -> Option<Message> {
        self.request(id, false)
    }

    pub fn focus(&self, id: Id) -> Option<Message> {
        self.request(id, true)
    }

    fn request(&self, id: Id, focus: bool) -> Option<Message> {
        let shown = self.shown.lock().unwrap();
        let mut message = self.targets.capture(Input::Tick);
        if message.version != shown.version
            || !shown.buttons.iter().any(|b| b.id == id && b.enabled)
        {
            return None;
        }
        message.button = Some(Request { id, focus });
        Some(message)
    }
}

pub(super) struct Request {
    id: Id,
    pub(super) focus: bool,
}

impl Request {
    pub(super) fn deliver<C: Sources>(self, host: &mut Host<C>) -> Result<(), String> {
        let node = self.id.node;
        if !host.stale()
            && host.snapshot().header.session == self.id.session
            && host.live_generation(node) == Some(self.id.generation)
        {
            if self.focus {
                host.set_focus(Some(node));
            } else {
                host.press(node)?;
            }
        }
        Ok(())
    }
}

fn eligible<C: Sources>(scene: &exact_scene::Snapshot, node: u32) -> bool {
    let mut at = Some(node);
    while let Some(id) = at {
        if scene
            .row::<Authored>(id)
            .is_some_and(|(r, _)| r.state & state::HIDDEN != 0)
            || scene
                .item(id)
                .is_none_or(|row| !C::SCROLL_BUTTONS && row.node.flags & flag::SCROLLS != 0)
        {
            return false;
        }
        at = scene.parent(id);
    }
    true
}

impl Viewport {
    pub(super) fn publish_buttons<C: Sources>(&self, host: &Host<C>, controls: &[Control]) {
        if !C::COMMAND_BUTTONS || self.shown.0 == 0 || self.shown.1 == 0 {
            return;
        }
        #[cfg(feature = "fields")]
        if C::INPUTS > 1 {
            return;
        }
        let Some(slot) = self
            .targets
            .buttons
            .0
            .get()
            .and_then(|slot| slot.lock().unwrap().upgrade())
        else {
            return;
        };
        let version = self.targets.version.load(Ordering::Acquire);
        let shown = slot.lock().unwrap();
        if shown.version == version && shown.focus == host.focus() {
            return;
        }
        let previous = shown.buttons.clone();
        drop(shown);
        let scene = host.snapshot();
        let grid = Grid::new(host.size(), self.shown);
        let mounted: HashMap<_, _> = previous.iter().map(|b| (b.id.node, b.id)).collect();
        let buttons: Arc<[Button]> = controls
            .iter()
            .filter_map(|control| {
                let node = control.node;
                let bounds = grid.rect(control.rect.intersect(control.clip));
                if bounds.is_empty() || scene.role(node) != Some(Role::Button) {
                    return None;
                }
                let meta = host.companion().nodes.get(&node)?;
                if !meta.has_press || !eligible::<C>(scene, node) {
                    return None;
                }
                let item = scene.item(node)?.node;
                let session = scene.header.session;
                let generation = item.generation;
                let id = mounted
                    .get(&node)
                    .copied()
                    .filter(|b| b.session == session && b.generation == generation)
                    .unwrap_or(Id {
                        session,
                        node,
                        generation,
                        appeared: version,
                    });
                let name = scene.name(node).filter(|name| !name.is_empty())?;
                Some(Button {
                    id,
                    name,
                    shortcuts: meta.aria_keyshortcuts.clone().unwrap_or_default(),
                    bounds,
                    enabled: item.flags & flag::DISABLED == 0,
                    focused: host.focus() == Some(node),
                })
            })
            .collect();
        let mut shown = slot.lock().unwrap();
        shown.version = version;
        shown.focus = host.focus();
        if shown.buttons != buttons {
            shown.buttons = buttons;
            #[cfg(windows)]
            if shown.window != 0 {
                let window = shown.window;
                drop(shown);
                win32::access::changed(window);
            }
        }
    }
}
