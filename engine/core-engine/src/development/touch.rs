//! A test's drag, delivered to the elements around its target as a browser does.
use super::*;
use exact_core::scene_delta::ReaderProjection;
use exact_engine_api::{Touch, TouchPhase};

/// A press becomes a drag beyond this distance, in points.
const SLOP: f64 = 4.;

pub(super) fn pointer_kind(phase: TouchPhase) -> EventKind {
    match phase {
        TouchPhase::Down => EventKind::Pointerdown,
        TouchPhase::Move => EventKind::Pointermove,
        TouchPhase::Up => EventKind::Pointerup,
    }
}

#[derive(Clone)]
pub(super) struct Contact {
    start: [f64; 2],
    last: [f64; 2],
    /// The elements that heard the touch and can take the drag, innermost first.
    pressed: Vec<Mount>,
    /// The element that took the drag. The elements around it hear no moves.
    dragged: Option<Mount>,
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// A synthetic touch needs pointer handlers or a complete view fixture.
    pub fn pointer_mount(&self, node: u32) -> Result<Option<u32>, Verdict> {
        let session = self
            .session
            .as_ref()
            .filter(|_| self.authored_test())
            .ok_or(Verdict::AppRefused)?;
        let id = session.reader().resolve(node).ok_or(Verdict::Dropped)?;
        if self.aria_disabled(&session.reader(), id) {
            return Err(Verdict::Dropped);
        }
        let mount = self.focusable_mount(id).ok_or(Verdict::Dropped)?;
        let bound = [TouchPhase::Down, TouchPhase::Move, TouchPhase::Up]
            .into_iter()
            .any(|phase| session.handler(id, pointer_kind(phase)).is_some());
        let mapped = self.view_binding(id, EventKind::Pointerdown).is_some();
        Ok((bound || mapped).then_some(mount))
    }

    /// Whether this element or one around it has `aria-disabled`. A press on a device reaches such
    /// a control, but both test drivers refuse it.
    pub(crate) fn aria_disabled(&self, reader: &ReaderProjection, id: SlotId) -> bool {
        let disabled = |slot| {
            let row = reader.get(slot);
            row.is_some_and(|row| {
                row.properties.flag(PropId::AccessibilityDisabled as u16) == Some(true)
            })
        };
        self.authored_test() && reader.ancestor(id, disabled).is_some()
    }

    pub(crate) fn authored_touch(&mut self, touch: Touch, writes: &mut Vec<Write>) -> Verdict {
        let (local, client) = (touch.offset, touch.client);
        if self.pointer_mount(touch.node) != Ok(Some(touch.mount))
            || !local.iter().chain(&client).all(|x| (*x as f32).is_finite())
        {
            return Verdict::Dropped;
        }
        let reader = self.session.as_ref().unwrap().reader();
        let id = reader.resolve(touch.node).unwrap();
        let kind = pointer_kind(touch.phase);
        if let Some(verdict) = self.deliver_view_message(id, kind, Some(local), writes) {
            return verdict;
        }
        let route = self.touch_route(id, local);
        let dev = self.inspect.dev.as_mut().expect("an authored test");
        let mut contact = match touch.phase {
            TouchPhase::Down => None,
            _ => dev.contact.take(),
        }
        .unwrap_or(Contact {
            start: client,
            last: client,
            pressed: Vec::new(),
            dragged: None,
        });
        let last = std::mem::replace(&mut contact.last, client);
        let moved = [client[0] - last[0], client[1] - last[1]];
        let mut stopped = Vec::new();
        for target in self.touched(&mut contact, &route, touch.phase) {
            // As in a browser, a stopped lift still reaches the elements that heard the touch.
            let pressed = touch.phase == TouchPhase::Up && contact.pressed.contains(&target);
            let Some(place) = route.iter().position(|&(at, _)| at == target) else {
                continue;
            };
            let (inside, offset) = (&route[..place], route[place].1);
            if !pressed && inside.iter().any(|(at, _)| stopped.contains(at)) {
                break;
            }
            // An earlier handler can remove a later one's element.
            if self.touch_mount(target.0) != Some(target) {
                continue;
            }
            let session = self.session.as_ref().unwrap();
            let ends = [EventKind::Pointerup, EventKind::Pointercancel];
            let mut ends = ends.iter();
            let holds = ends.any(|&kind| session.handler(target.0, kind).is_some());
            if touch.phase == TouchPhase::Down && holds {
                contact.pressed.push(target);
            }
            let facts = session.pointer_facts(|| Some(id), moved, offset, 0);
            let button = if touch.phase == TouchPhase::Move {
                -1.
            } else {
                0.
            };
            let buttons = if touch.phase == TouchPhase::Up {
                0.
            } else {
                1.
            };
            let record = crate::input::pointer_record(
                ("touch", 1.),
                offset,
                client,
                button,
                buttons,
                buttons / 2.,
                0,
                facts,
            );
            let verdict = self.deliver_action_args(target.0, kind, &[record], writes);
            if verdict != Verdict::Accepted {
                return verdict;
            }
            if self.session.as_ref().is_some_and(|s| s.stopped_key()) {
                stopped.push(target);
            }
        }
        if touch.phase != TouchPhase::Up {
            self.inspect.dev.as_mut().unwrap().contact = Some(contact);
        }
        Verdict::Accepted
    }

    /// The elements that hear this phase, in order.
    fn touched(
        &self,
        contact: &mut Contact,
        route: &[(Mount, [f64; 2])],
        phase: TouchPhase,
    ) -> Vec<Mount> {
        let session = self.session.as_ref().unwrap();
        let hears = |at: Mount, kind| session.handler(at.0, kind).is_some();
        let listeners = |kind| {
            let route = route.iter().map(|&(at, _)| at);
            route.filter(move |&at| hears(at, kind))
        };
        match phase {
            TouchPhase::Down => listeners(EventKind::Pointerdown).collect(),
            TouchPhase::Move => {
                let [x, y] = contact.start;
                let [to_x, to_y] = contact.last;
                if contact.dragged.is_none() && (to_x - x).hypot(to_y - y) > SLOP {
                    let mut drags = contact.pressed.iter().copied();
                    contact.dragged = drags.find(|&at| hears(at, EventKind::Pointermove));
                }
                let first = || listeners(EventKind::Pointermove).next();
                contact.dragged.or_else(first).into_iter().collect()
            }
            TouchPhase::Up => {
                let pressed = contact.pressed.iter().copied();
                let mut lifted: Vec<_> = pressed
                    .filter(|&at| hears(at, EventKind::Pointerup))
                    .collect();
                if contact.dragged.is_none() {
                    lifted.extend(
                        listeners(EventKind::Pointerup)
                            .filter(|&at| !hears(at, EventKind::Pointerdown)),
                    );
                }
                lifted
            }
        }
    }

    fn touch_mount(&self, id: SlotId) -> Option<Mount> {
        let session = self.session.as_ref()?;
        Some(mount(&session.reader().get(id)?, &session.style_reader()))
    }

    /// The touched element and those around it, each with the finger's place in its box.
    fn touch_route(&self, id: SlotId, local: [f64; 2]) -> Vec<(Mount, [f64; 2])> {
        let session = self.session.as_ref().unwrap();
        let reader = session.reader();
        let [mut x, mut y] = local;
        let mut route = Vec::new();
        reader.ancestor(id, |slot| {
            if slot != id {
                let [left, top] = Self::travel(session, &self.view.numbers, slot);
                (x, y) = (x - left, y - top);
            }
            route.extend(self.touch_mount(slot).map(|at| (at, [x, y])));
            if let Some(layout) = session.core().layout_output(slot) {
                x += f64::from(layout.rect.x) / 64.;
                y += f64::from(layout.rect.y) / 64.;
            }
            false
        });
        route
    }
}
