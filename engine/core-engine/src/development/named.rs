//! Accessible names and the actions offered under them, in development sessions.
use super::{CoreEngine, EventKind, PropId, SlotId, StringProperty};
use exact_core::scene_delta::columns::Value;
use exact_core_plan::{native_tables::invocation_scope, swipes};
use exact_scene::{state, Authored};

/// The press of a button that assistive technology offers on another element (LLP 1114.008).
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ElementAction {
    pub name: String,
    pub button: u32,
    /// A screen reader does not offer the action while its button is disabled.
    pub disabled: bool,
}

fn hidden(scene: &exact_scene::Snapshot, node: u32) -> bool {
    std::iter::successors(Some(node), |&n| scene.parent(n))
        .filter_map(|n| scene.row::<Authored>(n))
        .any(|(role, _)| role.state & state::HIDDEN != 0)
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// Leave a hidden node out of the accessible names, and keep the visible ones inside it.
    pub(super) fn hide_names(
        &self,
        session: &super::Session<DATA, SELECT>,
        tables: &mut exact_scene::Tables,
    ) {
        let reader = session.reader();
        let mut unseen = Vec::<(u32, bool, bool)>::new();
        // A child follows its parent, so each node is settled after all of its children.
        for item in tables.items.iter().rev() {
            let node = item.node.node;
            let hidden = reader
                .resolve(node)
                .is_some_and(|id| self.unseen(&reader, id));
            let shows = !hidden
                || item.children.iter().any(|child| {
                    unseen
                        .binary_search_by_key(child, |row| row.0)
                        .is_ok_and(|at| unseen[at].2)
                });
            let at = unseen.partition_point(|row| row.0 < node);
            unseen.insert(at, (node, hidden, shows));
        }
        for (node, hidden, shows) in unseen {
            if shows {
                if hidden {
                    // Its own words are hidden. A visible node inside it still gives a name.
                    tables.sides.labels.remove(&node.into());
                    tables.sides.texts.remove(&node.into());
                }
                continue;
            }
            let row = tables.sides.roles.entry(node.into()).or_insert_with(|| {
                let row = Authored {
                    node,
                    ..Authored::default()
                };
                (row, String::new())
            });
            row.0.state |= state::HIDDEN;
        }
    }

    /// The slot of a node that assistive technology can reach now.
    fn spoken(&self, scene: &exact_scene::Snapshot, node: u32) -> Option<SlotId> {
        if hidden(scene, node) || self.scene_inert(scene, node) {
            return None;
        }
        let session = self.session.as_ref()?;
        let reader = session.reader();
        let shown = crate::wake::Shown::new(session.open_modals().unwrap_or(&[]));
        let id = reader.resolve(node)?;
        self.shown_mount(&reader, &shown, id).map(|_| id)
    }

    fn spoken_name(&self, scene: &exact_scene::Snapshot, node: u32) -> Option<String> {
        let id = self.spoken(scene, node)?;
        self.view_name(id, scene, node).or_else(|| {
            scene.role(node).filter(|role| role.control())?;
            scene.name(node)
        })
    }

    /// Read the scene's name even when a control is disabled or has no press action.
    pub fn control_name(&self, node: u32) -> Result<Option<String>, String> {
        let (_, scene) = self.read_scene()?;
        Ok(self.spoken_name(&scene, node))
    }

    /// The actions that assistive technology offers on an element, in the order it reads them:
    /// the buttons of `aria-actions`, then those of the swipe row around the element.
    pub fn element_actions(&self, node: u32) -> Result<Vec<ElementAction>, String> {
        let (session, scene) = self.read_scene()?;
        let Some(owner) = self.spoken(&scene, node) else {
            return Err("no screen reader reaches the element now".into());
        };
        let reader = session.reader();
        let mut buttons = self.named_buttons(owner);
        for button in self.swipe_buttons(&scene, node) {
            if !buttons.contains(&button) {
                buttons.push(button);
            }
        }
        let action = |button| {
            Some(ElementAction {
                name: self.spoken_name(&scene, button)?,
                button,
                disabled: self.view.slot_disabled(&reader, reader.resolve(button)?),
            })
        };
        Ok(buttons.into_iter().filter_map(action).collect())
    }

    /// The mounted buttons that `aria-actions` names, as the native scene's `AccessActions` row has them.
    fn named_buttons(&self, owner: SlotId) -> Vec<u32> {
        let session = self.session.as_ref().expect("open session");
        let reader = session.reader();
        let columns = reader.get(owner).map(|row| row.properties);
        let columns = columns.as_ref().and_then(|props| props.carried());
        let Some(Value::Str(ids)) = columns
            .as_ref()
            .and_then(|set| set.get(PropId::AccessibilityActions as u16))
        else {
            return Vec::new();
        };
        let row = invocation_scope(session.core(), owner);
        let named = |id: &str| {
            // Another row of a list can have a button with this id.
            let own = (0..reader.len())
                .filter_map(|i| reader.node_at(i))
                .filter(|at| {
                    (at.properties.string(StringProperty::Id)).is_some_and(|name| name == id)
                })
                .map(|at| (invocation_scope(session.core(), at.id), at.number))
                .filter(|(scope, _)| row.starts_with(scope));
            own.max_by_key(|(scope, _)| scope.len())
                .map(|(_, node)| node)
        };
        ids.with_str(|ids| ids.split_ascii_whitespace().filter_map(named).collect())
    }

    /// The buttons that the nearest swipe row offers on the elements of its content (LLP 1263.004).
    fn swipe_buttons(&self, scene: &exact_scene::Snapshot, node: u32) -> Vec<u32> {
        let session = self.session.as_ref().expect("open session");
        let reader = session.reader();
        let mut child = node;
        while let Some(parent) = scene.parent(child) {
            let site = reader
                .resolve(parent)
                .and_then(|id| self.view.sites.site(session.core(), id))
                .map(|(_, site)| site.declaration)
                .filter(|&site| site != exact_core_plan::lists::VIEW);
            let content = site.and_then(|site| {
                let id = exact_plan::NodesId(site);
                swipes::offers_buttons(&self.plan, id)
                    .then(|| swipes::swipe_content(&self.plan, id))?
            });
            if let Some(at) = content {
                let children = scene.item(parent).map_or(&[][..], |item| &item.children);
                if children.get(at) != Some(&child) {
                    return Vec::new();
                }
                // The outermost button of each edge comes first.
                let trailing = children[at + 1..].iter().rev();
                return children[..at].iter().chain(trailing).copied().collect();
            }
            child = parent;
        }
        Vec::new()
    }

    /// The controls with this accessible name that a person could press now, in reading
    /// order. A press comes from the scene, an explicit handler or a view fixture.
    /// The control is displayed on a visible route,
    /// as a wake holder must be, on the surface the open dialog and the menus leave, and
    /// outside what `inert` or a cover keeps from input. A disabled control is among them:
    /// the press on one is the engine's to refuse.
    pub fn named_controls(&self, name: &str) -> Result<Vec<u32>, String> {
        let (session, scene) = self.read_scene()?;
        let reader = session.reader();
        let shown = crate::wake::Shown::new(session.open_modals().unwrap_or(&[]));
        let order = scene.all_reading_order().into_iter();
        let named = order.filter_map(|node| {
            if name.is_empty() || self.scene_inert(&scene, node) {
                return None;
            }
            let id = reader.resolve(node)?;
            let label = self
                .view_name(id, &scene, node)
                .or_else(|| scene.name(node))?;
            if label != name || hidden(&scene, node) {
                return None;
            }
            let flags = scene.item(node)?.node.flags;
            let pressable = flags & exact_scene::flag::PRESSABLE != 0
                || session.handler(id, EventKind::Press).is_some()
                || self.view_binding(id, EventKind::Press).is_some();
            let shows = || self.shown_mount(&reader, &shown, id).is_some();
            (pressable && shows() && !self.beyond_inner_list(id)).then_some(node)
        });
        Ok(named.collect())
    }
}
