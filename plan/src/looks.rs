//! What a row of `looks` says beside its paint (LLP 1121 D8).
use crate::{ArmsId, LooksRow, NodesId, Plan, MAX_SITE_DEPTH};
use alloc::{collections::BTreeMap, vec::Vec};

impl LooksRow {
    /// The state that it holds in: 1 `:hover`, 2 `:focus-visible`, 3 `:active`.
    pub fn held(&self) -> u8 {
        self.state & 3
    }

    /// How many elements above `node` the one in that state is; 0 for `node` itself.
    pub fn up(&self) -> u8 {
        self.state >> 2
    }

    /// `:has(:active)` follows descendant controls. A positive distance instead names
    /// the ancestor whose press this node shows. The node's own press uses its paint.
    pub fn follows_controls(&self) -> bool {
        self.state == 3
    }

    pub(crate) fn has_state(&self) -> bool {
        self.held() != 0
    }
}

type Place = (Option<NodesId>, Option<ArmsId>);

impl Plan {
    /// For each look, the element whose state shows it: its node, or the one that names the node
    /// as a child. `None` where the look counts past the elements that are there, which no plan of
    /// the compiler does and decoding does not refuse.
    pub fn look_owners(&self) -> Vec<Option<NodesId>> {
        self.looks.iter().map(self.look_owner()).collect()
    }

    /// The same for one look at a time.
    pub fn look_owner(&self) -> impl Fn(&LooksRow) -> Option<NodesId> + '_ {
        let uses = self.component_use_frames.iter().filter_map(|frame| {
            let site = self.component_use(frame.use_id);
            Some((frame.slot_arm?.0, (site.parent, site.arm)))
        });
        let uses: BTreeMap<u32, Place> = uses.collect();
        move |look| (0..look.up()).try_fold(look.node, |id, _| self.node_above(id, &uses))
    }

    /// The nearest node that is written around `id`: through the arms of regions, and from what
    /// fills a component's slot to where the component is used.
    fn node_above(&self, id: NodesId, uses: &BTreeMap<u32, Place>) -> Option<NodesId> {
        let node = self.node(id);
        let (mut parent, mut arm) = (node.parent, node.arm);
        for _ in 0..=MAX_SITE_DEPTH {
            let (None, Some(id)) = (parent, arm) else {
                return parent;
            };
            let region = self.region(self.arm(id).region);
            (parent, arm) = match uses.get(&id.0) {
                Some(site) => *site,
                None => (region.parent, region.arm),
            };
        }
        None
    }
}
