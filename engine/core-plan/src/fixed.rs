//! Which plans place a `position="fixed"` box, and which hosts draw it.
use crate::{node_bindings, uses_fixed, Links, Mounts};
use exact_plan::{NodesRow, Plan};

impl Links {
    /// Whether layout looks for the boxes that contain fixed ones, also where a browser
    /// draws them.
    pub(crate) fn measures_fixed(self, p: &Plan) -> bool {
        (self.native.is_some_and(|t| t.style_snapshot) || self.admission_host().pins_fixed())
            && uses_fixed(p)
    }

    /// Whether the host draws the fixed boxes of `p` itself, or a test without a host places them.
    pub fn draws_fixed(self, p: &Plan) -> bool {
        let authored = self.columns.is_some_and(crate::ColumnLink::authored);
        (self.admission_host().pins_fixed() || authored) && uses_fixed(p)
    }
}

/// A virtualized list moves its rows with a window, so nothing in a row can stay in place.
pub(crate) fn in_window(p: &Plan) -> bool {
    let mut index = Default::default();
    let mounts = Mounts::new(p, &mut index);
    let fixed = |n: &NodesRow| node_bindings(p, n).any(|b| crate::fixed_position(p, &b));
    p.nodes.iter().filter(fixed).any(|n| {
        let above = mounts.ancestors(&n);
        above.into_iter().any(|id| crate::lists::enabled(p, id))
    })
}
