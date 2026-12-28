//! `toggle` of a row's swipe actions (LLP 1263.004 D14).
use super::*;
use exact_core_plan::OpenSwipe;
use exact_plan::{EventKind::Toggle, Value};

fn states(open: bool) -> Value {
    let states = if open {
        ["closed", "open"]
    } else {
        ["open", "closed"]
    };
    Value::record(states.map(Value::str).into())
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// Tell a swipe row that came to rest at `offset` whether its actions opened or closed.
    pub(super) fn swipe_rested(
        &mut self,
        node: u32,
        generation: u32,
        offset: f64,
        hostless: bool,
        writes: &mut Vec<Write>,
    ) -> Verdict {
        let Some(session) = self.session.as_ref() else {
            return Verdict::Ended;
        };
        let row = self.rested_target(node, generation, hostless);
        let Some(row) = row.filter(|&row| session.handler(row, Toggle).is_some()) else {
            return Verdict::Accepted;
        };
        let Some([low, high]) = self.closed_offsets(row) else {
            return Verdict::Accepted;
        };
        let open = offset <= low - 1. || offset >= high + 1.;
        self.set_swipe_open(row, generation, open, writes)
    }

    pub(super) fn set_swipe_open(
        &mut self,
        row: SlotId,
        generation: u32,
        open: bool,
        writes: &mut Vec<Write>,
    ) -> Verdict {
        let Some(session) = self.session.as_ref() else {
            return Verdict::Ended;
        };
        let held = |s: &OpenSwipe| s.row == row && s.generation == generation;
        if open == session.open_swipes().iter().any(held) {
            return Verdict::Accepted;
        }
        // The action can take the row away, so its closing call is read first.
        let closed = session.hold(row, Toggle, states(false)).filter(|_| open);
        let verdict = self.deliver_action(row, Toggle, Some(states(open)), writes);
        // After a refusal the row's next rest at this end tries again.
        let session = self
            .session
            .as_mut()
            .filter(|_| verdict == Verdict::Accepted);
        if let Some(swipes) = session.and_then(Session::open_swipes_mut) {
            swipes.retain(|s| !held(s));
            swipes.extend(closed.map(|closed| OpenSwipe {
                row,
                generation,
                closed,
            }));
        }
        verdict
    }

    /// The range of offsets at which the row shows its content and none of its actions. A drag
    /// back ends at the content. A row without leading actions starts before any inset.
    /// Offsets count from the left edge, and a right-to-left row starts at its right end.
    fn closed_offsets(&self, row: SlotId) -> Option<[f64; 2]> {
        let session = self.session.as_ref()?;
        let core = session.core();
        let site = session.node_site(row)?;
        let before = exact_core_plan::swipes::swipe_content(&self.plan, site)?;
        // An authored test publishes no scene, so read the box that layout settled.
        let content = session.reader().child_order(row).get(before as u32)?;
        let rect = core.layout_output(content)?.rect;
        let (mut content, mut start) = (f64::from(rect.x) / 64., 0.);
        if core.computed_style(row)?.scrolls_left() {
            let port = core.scroll_port(row)?;
            content += f64::from(rect.width) / 64. - f64::from(port.width);
            start = port.horizontal_maximum;
        }
        if before != 0 {
            start = content;
        }
        Some([start.min(content), start.max(content)])
    }

    /// Say that the actions closed for each open row that this turn took away.
    pub(super) fn close_gone_swipes(
        &mut self,
        mut verdict: Verdict,
        writes: &mut Vec<Write>,
    ) -> Verdict {
        while verdict == Verdict::Accepted {
            let gone = |s: &OpenSwipe| self.slot_generation(s.row) != Some(s.generation);
            let open = self.session.as_ref().map_or(&[][..], Session::open_swipes);
            let Some(at) = open.iter().position(gone) else {
                break;
            };
            let swipes = self.session.as_mut().and_then(Session::open_swipes_mut);
            let swipe = swipes.expect("the open swipe's state").swap_remove(at);
            let now = self.prepare_input(Some(swipe.row));
            let session = self.session.as_mut().expect("committed session");
            let (action, result) = session.run_held(swipe.closed, now);
            verdict = self.finish_input(swipe.row, Toggle, Some(action), result, writes);
        }
        verdict
    }
}
