//! The state that mounted rows, branches and components own, for a projection that walks the view
//! again and has to show the same instances.
use super::*;
use exact_core::keyed::schedule::{Interval, Site};
use exact_core_regions::{key_identity, template};
use exact_plan::NodesId;

/// Follows such a walk by the address that the renderer gives each frame.
pub struct OwnedState<'a> {
    plan: &'a Plan,
    lives: Vec<&'a Instances<Value>>,
    /// The children that hold every region. Addresses begin there.
    span: Interval<NodesId>,
    path: String,
}

/// How often each key has occurred in one list.
#[derive(Default)]
pub struct RowKeys(BTreeMap<String, usize>);

impl<const DATA: bool, const SELECT: u32> Session<DATA, SELECT> {
    /// `None` when the view has no region to own state.
    pub fn owned_state(&self) -> Option<OwnedState<'_>> {
        let state = self.state.as_ref()?;
        state.region.as_ref()?;
        Some(OwnedState {
            plan: &self.plan,
            lives: timers::instance_lives::<SELECT>(state, None),
            span: template::interval(&self.plan)?,
            path: String::new(),
        })
    }
}

impl OwnedState<'_> {
    /// Where the walk stands. Each step begins from such a place.
    pub fn place(&self) -> usize {
        self.path.len()
    }

    /// Step from `place`, whose children are `sites`, to the one at `position`. Outside the
    /// regions the path means nothing, and nothing there owns state.
    pub fn child(
        &mut self,
        place: usize,
        parent: Option<NodesId>,
        sites: impl Iterator<Item = Site>,
        position: usize,
    ) {
        let (mut place, mut position) = (place, position);
        if parent == Some(self.span.parent) {
            let order = |site| match site {
                Site::Branch(id) => self.plan.regions[id as usize].order,
                Site::Use(id) => self.plan.component_uses[id as usize].order,
                Site::Slot(id) => self.plan.component_slots[id as usize].order,
                Site::Node(id) => self.plan.node(NodesId(id)).order,
            };
            let before = sites.take_while(|&site| order(site) < self.span.first);
            position = position.saturating_sub(before.count());
            place = 0;
        }
        self.path.truncate(place);
        self.path.push_str(&format!("/{position}"));
    }

    /// Step into the arm of a branch (`0`), a component use (`u3`) or its children (`s3`).
    pub fn enter(&mut self, key: &str) {
        self.path = template::address(&self.path, key);
    }

    /// Step from the list at `place` into its next row.
    pub fn row(&mut self, place: usize, key: &Value, keys: &mut RowKeys) {
        self.path.truncate(place);
        let identity = key_identity(key).unwrap_or_default();
        let count = keys.0.entry(identity.clone()).or_default();
        let before = core::mem::replace(count, *count + 1);
        match before {
            0 => self.enter(&identity),
            n => self.enter(&format!("d{n}:{identity}")),
        }
    }

    /// What the frame that the walk stands in holds in `slot`. A row that its list has not
    /// mounted holds nothing yet.
    pub fn slot(&self, slot: SlotsId) -> Option<Value> {
        let held = |live: &&Instances<Value>| Some(live.frame_slot(&self.path, slot.0)?.clone());
        self.lives.iter().find_map(held)
    }
}
