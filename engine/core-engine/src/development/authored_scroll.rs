//! The scroll offsets an authored test engine holds in place of a platform. No host
//! presents its scene, so the engine applies `scrollLeft` and `scrollTop` itself and
//! answers how far each scroller's content has travelled.
use super::*;
use exact_core::scene_delta::columns::Value as Column;
use exact_schema::PropId;

/// Each mounted scroller's last `scrollLeft` and `scrollTop` requests, as their bits. A
/// request is kept apart from the offset, so a scroll away from it stays until the
/// request itself changes.
pub(super) type Requests = BTreeMap<exact_core::SlotId, [Option<u64>; 2]>;

/// A reveal that names an action, until the action runs.
pub(super) struct Followed {
    ticket: u32,
    outcome: &'static str,
    /// The scrollers of a smooth reveal, which a later one of its turn can still take over.
    under_way: Vec<SlotId>,
}

/// Take the ticket of the reveal before it, if that names an action.
fn ticket(
    commands: &mut std::iter::Peekable<std::vec::IntoIter<(String, Vec<Value>)>>,
) -> Option<u32> {
    let ticket = reveal_results::ticket;
    let (name, args) = commands.next_if(|(name, args)| ticket(name, args).is_some())?;
    ticket(&name, &args)
}

/// Whether a plan binds an offset or says where a scroll opens. An engine for one that
/// does neither keeps no requests and walks no scrollers.
pub(super) fn bound(plan: &Plan) -> bool {
    plan.bindings.iter().any(|b| {
        b.kind == exact_plan::BindingKind::Prop
            && matches!(
                PropId::from_wire(b.id),
                Some(PropId::ScrollLeft | PropId::ScrollTop | PropId::ScrollStart)
            )
    })
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    pub(super) fn apply_authored_offsets(&mut self) {
        let Some(dev) = self.inspect.dev.as_mut() else {
            return;
        };
        let session = self.session.as_mut().expect("open test");
        let mut moved = false;
        if session.hostless_lists() {
            match session.place_authored_lists() {
                Ok(placed) => moved = placed,
                Err(error) => dev.list_error = Some(format!("list placement failed: {error:?}")),
            }
        }
        if let Some(held) = dev.scroll_requests.take() {
            let (requests, scrolled) = Self::settle_scrollers(held, session, &mut self.view);
            dev.scroll_requests = Some(requests);
            moved |= scrolled;
        }
        moved |= Self::settle_drags(session, &mut self.view);
        if moved {
            self.view.forget_frames();
        }
    }

    /// Place the lists and carry out the keyed reveals of a turn. The outcome of a reveal is read
    /// from its own movement, so they run one at a time in a turn where one names an action.
    pub(super) fn reveal_rows(&mut self, followed: &mut Vec<Followed>) {
        let session = self.session.as_mut().expect("open test");
        let keyed = |name: &str, n| name == "scrollIntoView" && n == 7;
        let named = !followed.is_empty()
            || session.commands().windows(2).any(|pair| {
                keyed(&pair[0].0, pair[0].1.len()) && pair[1].0.starts_with(exact_plan::REVEAL_THEN)
            });
        if named {
            let mut follows = false;
            let commands = session.drain_command_overloads(|name, n| {
                let then = follows && name.starts_with(exact_plan::REVEAL_THEN);
                follows = keyed(name, n);
                follows || then
            });
            let mut commands = commands.into_iter().peekable();
            while let Some((name, args)) = commands.next() {
                let [list, key, _, _, behavior, outer, offset] = args.as_slice() else {
                    continue;
                };
                let outer = (!matches!(outer, Value::Option(None))).then_some(outer);
                let smooth =
                    behavior.as_str() == Some("smooth") && matches!(offset, Value::Option(None));
                // A host has nowhere to go for an offset that is not finite.
                if matches!(offset, Value::Number(n) if !(*n as f32).is_finite()) {
                    Self::follow(followed, None, smooth, ticket(&mut commands));
                    continue;
                }
                let session = self.session.as_mut().expect("open test");
                let from = list
                    .as_str()
                    .and_then(|list| session.window_row(list, key, outer))
                    .map(|(list, ..)| (list, Self::travel(session, &self.view.numbers, list)));
                session.restore_commands(vec![(name, args)]);
                self.apply_authored_offsets();
                let session = self.session.as_ref().expect("open test");
                let moved = from.map(|(list, from)| {
                    let to = Self::travel(session, &self.view.numbers, list);
                    Vec::from_iter((to != from).then_some(list))
                });
                Self::follow(followed, moved, smooth, ticket(&mut commands));
            }
        }
        self.apply_authored_offsets();
    }

    /// Carry out the element reveals of a turn in order, then answer every reveal of the turn that
    /// names an action.
    pub(super) fn reveal_elements(
        &mut self,
        commands: Vec<(String, Vec<Value>)>,
        followed: &mut Vec<Followed>,
        writes: &mut Vec<Write>,
    ) -> Result<(), Verdict> {
        let mut commands = commands.into_iter().peekable();
        while let Some((_, args)) = commands.next() {
            let moved = self.reveal_element(&args, writes)?;
            let smooth = args.last().and_then(Value::as_str) == Some("smooth");
            Self::follow(followed, moved, smooth, ticket(&mut commands));
        }
        for reveal in followed.drain(..) {
            let ticket = reveal.ticket.into();
            match self.finish_reveal(ticket, reveal.outcome, writes) {
                Verdict::Accepted | Verdict::Dropped => {}
                refused => return Err(refused),
            }
        }
        Ok(())
    }

    /// Note the scrollers that a reveal moved, or `None` if its target is not shown. A move takes
    /// no time here, but a smooth one is still under way when the next reveal of its turn starts.
    fn follow(
        followed: &mut Vec<Followed>,
        moved: Option<Vec<SlotId>>,
        smooth: bool,
        ticket: Option<u32>,
    ) {
        for id in moved.iter().flatten() {
            for earlier in followed.iter_mut().filter(|f| f.under_way.contains(id)) {
                earlier.outcome = "superseded";
            }
        }
        let Some(ticket) = ticket else {
            return;
        };
        let outcome = match &moved {
            None => "removed",
            Some(moved) if moved.is_empty() => "unchanged",
            Some(_) => "arrived",
        };
        followed.push(Followed {
            ticket,
            outcome,
            under_way: moved.filter(|_| smooth).unwrap_or_default(),
        });
    }

    /// Move each scroller to a `scrollLeft` or `scrollTop` request that is new since it
    /// was last applied, and keep every offset inside its scroller's settled range, as a
    /// platform does when content shrinks. A scroller has one scrolling axis here, and
    /// only that axis's request moves it. A request that keeps its value moves nothing,
    /// no move reports a `scroll`, and a request is forgotten with its scroller.
    ///
    /// A scroller with no settled scroll bounds, such as one that is not displayed, keeps
    /// its offset and the request last applied to it, so its request is applied once it
    /// is laid out. A windowed list keeps the offset its window was measured at.
    fn settle_scrollers(
        held: Requests,
        session: &Session<DATA, SELECT>,
        view: &mut PublicationState<SELECT>,
    ) -> (Requests, bool) {
        let (core, reader) = (session.core(), session.reader());
        let (mut requests, mut moved) = (Requests::new(), false);
        for (row, _) in reader.preorder(&view.sites.roots).flatten() {
            let id = row.id;
            if !matches!(view.sites.site(core, id), Some((Kind::Scroll, _))) {
                continue;
            }
            let applied = held.get(&id).copied();
            let bounds = core
                .layout_extended(id)
                .and_then(|extended| extended.scroll());
            let Some(bounds) = bounds.filter(|_| session.observed_window_position(id).is_none())
            else {
                requests.extend(applied.map(|applied| (id, applied)));
                continue;
            };
            let carried = row.properties.carried();
            let request = |prop: PropId| match carried.as_ref()?.get(prop as u16)? {
                Column::Float(bits) => Some(*bits),
                _ => None,
            };
            let [horizontal, left] = core.computed_style(id).map_or([false; 2], |style| {
                [style.horizontal_scroll(), style.scrolls_left()]
            });
            let mut asked = [request(PropId::ScrollLeft), request(PropId::ScrollTop)];
            if bounds.travel().0 > 0.
                && exact_core_plan::lists::scroll_opens_at_end(&row.properties)
            {
                asked[0] = Some(if left { f64::MIN } else { f64::MAX }.to_bits());
            }
            if asked != [None; 2] {
                requests.insert(id, asked);
            }
            let (axis, maximum) = match (horizontal, bounds.travel()) {
                (true, (across, _)) => (0, across),
                (false, (_, down)) => (1, down),
            };
            let offset = view.numbers.scroll_offset(id);
            let requested = asked[axis]
                .filter(|bits| applied.is_none_or(|applied| applied[axis] != Some(*bits)))
                .map(f64::from_bits)
                .filter(|request| request.is_finite())
                // An offset is a distance from the start, and `scrollLeft` counts down to the left.
                .map(|request| {
                    if horizontal && left {
                        -request
                    } else {
                        request
                    }
                });
            let next = requested.unwrap_or(offset).clamp(0., maximum);
            if next != offset {
                view.numbers.remember_offset(id, next);
                moved = true;
            }
        }
        (requests, moved)
    }

    /// Keep each offset that a drag left inside its range on its own axis, as a platform does
    /// when content shrinks. A scroller that is not laid out keeps its offsets.
    fn settle_drags(session: &Session<DATA, SELECT>, view: &mut PublicationState<SELECT>) -> bool {
        let core = session.core();
        let mut moved = false;
        for id in view.numbers.scrolled() {
            let bounds = core.layout_extended(id).and_then(|e| e.scroll());
            let laid = bounds.is_some() || !core.is_scroller(id);
            let Some(style) = core.computed_style(id).filter(|_| laid) else {
                continue;
            };
            if session.observed_window_position(id).is_some() {
                continue;
            }
            let (x, y) = bounds.map_or((0., 0.), |bounds| bounds.travel());
            let (along, across) = if style.horizontal_scroll() {
                (x, y)
            } else {
                (y, x)
            };
            if view.numbers.scroll_offset(id) > along {
                view.numbers.remember_offset(id, along);
                moved = true;
            }
            if view.numbers.crossed(id) > across {
                view.numbers.cross(id, across);
                moved = true;
            }
        }
        moved
    }

    /// How far each scrolled container's content has travelled across and down, by host
    /// node. An action's geometry read moves its frames by the same offsets
    /// (`sync_geometry_frames`).
    pub fn scroll_offsets(&self) -> Vec<(u32, [f64; 2])> {
        let Some(session) = self.session.as_ref() else {
            return Vec::new();
        };
        let reader = session.reader();
        let numbers = &self.view.numbers;
        let lists = self.scrollable().into_iter();
        let lists = lists.filter_map(|node| Some((node, numbers.resolve(&reader, node)?)));
        // A drag also scrolls a box by its `overflow`.
        let boxes = numbers.scrolled().into_iter();
        let boxes = boxes.filter(|&id| !session.core().is_scroller(id));
        let boxes = boxes.filter_map(|id| Some((reader.number(id)?, id)));
        lists
            .chain(boxes)
            .map(|(node, id)| (node, Self::travel(session, numbers, id)))
            .filter(|(_, travelled)| *travelled != [0.; 2])
            .collect()
    }
}

#[cfg(test)]
#[path = "authored_scroll_tests.rs"]
mod tests;
