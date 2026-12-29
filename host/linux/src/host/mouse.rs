//! `pointerdown`, `pointermove`, `pointerup` and `pointercancel` from a mouse
//! (LLP 1271.005 D12).
use super::*;
use crate::keys::Held;
use crate::paint::{Corner, Target};
use exact_core_engine::{PointerHandlers, PointerSample};
use exact_plan::EventKind;

/// How far the pointer moves before a press becomes a drag, in layout pixels.
pub const DRAG: f32 = 4.;

/// The primary button while the pointer moves.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Button {
    Up,
    Down,
    /// Down, and the pointer has been more than [`DRAG`] away from the press.
    Dragged,
}

#[derive(Default)]
pub(super) struct Mouse {
    held: Option<Hold>,
    /// Where the last move was. Windows repeats a move when a window under the pointer changes.
    last: Option<(f32, f32)>,
}

/// A press of the primary button on an element that handles pointer events.
#[derive(Clone, Copy)]
struct Hold {
    node: u32,
    generation: u32,
    /// The corner painted last. An element can leave the frame during a drag.
    corner: Corner,
    at: (f32, f32),
    keys: Held,
    dragged: bool,
}

impl<C: Calls, H: Http, const D: bool, const E: bool, const R: bool, const S: u32>
    Host<C, H, D, E, R, S>
{
    /// The primary button went down with these keys held.
    pub fn pointer_down_with(&mut self, x: f32, y: f32, keys: Held) -> Result<(), String> {
        self.end_hold(None)?;
        let bar = self.bar_at(x, y).is_some();
        self.pointer_down(x, y)?;
        // Windows gives the mouse to the field that has the focus, and this press moves it there.
        let field = self.pressed.is_some_and(|node| self.editable(node));
        if bar || field {
            return Ok(());
        }
        // A press on a slider is the slider's alone.
        let slider = self.slider_position().map(|(node, _)| node);
        if let Some((node, corner)) = self
            .pointer_target(x, y, |_| true)
            .filter(|(node, _)| slider.is_none_or(|s| s == *node))
        {
            self.hold(node, corner, (x, y), keys)?;
        }
        self.offer_slider()?;
        self.end_lost()
    }

    fn hold(
        &mut self,
        node: u32,
        corner: Corner,
        at: (f32, f32),
        keys: Held,
    ) -> Result<(), String> {
        let Some(generation) = self.snapshot.item(node).map(|n| n.node.generation) else {
            return Ok(());
        };
        self.mouse.last = Some(at);
        self.mouse.held = Some(Hold {
            node,
            generation,
            corner,
            at,
            keys,
            dragged: false,
        });
        self.point_at(node, corner, EventKind::Pointerdown, at, keys, true)
    }

    /// The pointer moved. The window follows `button`, because it sees every move.
    pub fn pointer_move_with(
        &mut self,
        x: f32,
        y: f32,
        keys: Held,
        button: Button,
    ) -> Result<(), String> {
        self.end_lost()?;
        self.pointer_move(x, y)?;
        self.tell_move((x, y), keys, button)?;
        self.offer_slider()?;
        self.end_lost()
    }

    /// End the press on a slider that the page disabled, hid or covered with a dialog.
    fn end_lost(&mut self) -> Result<(), String> {
        if self.slider.is_some() && self.slider_position().is_none() {
            self.pointer_cancel()?;
        }
        Ok(())
    }

    fn tell_move(&mut self, at: (f32, f32), keys: Held, button: Button) -> Result<(), String> {
        if let Some(hold) = &mut self.mouse.held {
            hold.dragged |= button == Button::Dragged;
        }
        if self.mouse.last.replace(at) == Some(at) || self.gripping() {
            return Ok(());
        }
        if self.mouse.held.is_some() {
            return match self.follow_hold(at, keys) {
                Some(c) => self.point_at(c.node, c.corner, EventKind::Pointermove, at, keys, true),
                None => Ok(()),
            };
        }
        // A press that began elsewhere keeps its moves from the elements it crosses.
        if button != Button::Up {
            return Ok(());
        }
        match self.pointer_target(at.0, at.1, |p| p.moves) {
            Some((node, corner)) => {
                self.point_at(node, corner, EventKind::Pointermove, at, keys, false)
            }
            None => Ok(()),
        }
    }

    /// The primary button came up. The element hears it before its `press`, and a drag has none.
    pub(super) fn release_hold(&mut self, x: f32, y: f32, keys: Held) -> Result<(), String> {
        let dragged = self.end_hold(Some(((x, y), keys)))?;
        if dragged {
            self.pointer_leave();
        }
        Ok(())
    }

    /// The primary button came up over a page that moved since the press, or from a slider.
    /// Neither presses anything.
    pub fn pointer_lift(&mut self, x: f32, y: f32, keys: Held) -> Result<(), String> {
        self.drag_slider(x);
        self.offer_slider()?;
        self.end_lost()?;
        self.end_hold(Some(((x, y), keys)))?;
        self.end_slider()
    }

    /// The window lost the pointer. The element hears the end of its press at the last place.
    pub fn pointer_cancel(&mut self) -> Result<(), String> {
        self.pointer_leave();
        self.end_hold(None).map(|_| ())
    }

    /// End the press once, by a release or, without `end`, by an interruption. Say whether it
    /// was a drag.
    fn end_hold(&mut self, end: Option<((f32, f32), Held)>) -> Result<bool, String> {
        if let Some((at, keys)) = end {
            self.follow_hold(at, keys);
        }
        let Some(c) = self.mouse.held.take() else {
            return Ok(false);
        };
        let hears = self.handlers(c.node);
        let drags = hears.moves && c.dragged;
        let event = match end {
            None if hears.cancel => EventKind::Pointercancel,
            _ => EventKind::Pointerup,
        };
        if self.lives(&c) {
            self.point_at(c.node, c.corner, event, c.at, c.keys, false)?;
        }
        Ok(drags)
    }

    /// Take the pointer's new place, and give the press if its element is still on the page.
    fn follow_hold(&mut self, at: (f32, f32), keys: Held) -> Option<Hold> {
        let mut c = self.mouse.held?;
        let live = self.lives(&c);
        let painted = self.presented().and_then(|f| {
            let mut shown = f.pointers.iter().enumerate();
            let (at, (target, _)) = shown.find(|(_, (p, _))| p.node == c.node)?;
            Some(f.corner(Target::Pointer(at), target.rect))
        });
        c.corner = painted.unwrap_or(c.corner);
        (c.at, c.keys) = (at, keys);
        self.mouse.held = Some(c);
        live.then_some(c)
    }

    fn lives(&self, c: &Hold) -> bool {
        let item = self.snapshot.item(c.node);
        item.is_some_and(|n| n.node.generation == c.generation)
    }

    fn handlers(&self, node: u32) -> PointerHandlers {
        let meta = self.companion.nodes.get(&node);
        meta.map(|m| m.pointer).unwrap_or_default()
    }

    /// The innermost element under a point whose handlers pass `hears`, unless a control
    /// outside it covers the point.
    fn pointer_target(
        &self,
        x: f32,
        y: f32,
        hears: impl Fn(PointerHandlers) -> bool,
    ) -> Option<(u32, Corner)> {
        let (px, py) = (x.floor() as i32, y.floor() as i32);
        let frame = self.presented()?;
        let mut pointers = frame.pointers.iter().enumerate();
        let (at, (target, before)) = pointers.rfind(|(_, (p, _))| {
            p.covers(px, py)
                && self.enabled(p.node)
                && !self.inert(p.node)
                && hears(self.handlers(p.node))
        })?;
        let over = frame.controls.iter().skip(*before);
        let covered = over
            .filter(|c| c.covers(px, py))
            .any(|c| c.node != target.node && !self.inside(c.node, target.node));
        (!covered).then(|| {
            let corner = frame.corner(Target::Pointer(at), target.rect);
            (target.node, corner)
        })
    }

    fn point_at(
        &mut self,
        node: u32,
        corner: Corner,
        event: EventKind,
        (x, y): (f32, f32),
        keys: Held,
        pressed: bool,
    ) -> Result<(), String> {
        let hears = self.handlers(node);
        let heard = match event {
            EventKind::Pointerdown => hears.down,
            EventKind::Pointermove => hears.moves,
            EventKind::Pointercancel => hears.cancel,
            _ => hears.up,
        };
        if !heard {
            return Ok(());
        }
        let sample = PointerSample {
            border: corner.offset(x, y),
            client: [x, y],
            pressed,
            modifiers: keys.bits(),
        };
        self.engine.terminal_pointer(node, event, sample)?;
        self.settle()
    }
}
