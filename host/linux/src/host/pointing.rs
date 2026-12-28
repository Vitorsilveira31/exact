//! A mouse over a window: scroll bars, hover, the cursor and sideways travel (LLP 1271.005).
use super::*;
use crate::bars::{bars, Axis};
use crate::snap::stops;

/// One notch of a wheel, which a snapping scroller takes as one step.
const NOTCH: f32 = 48.;

#[derive(Default)]
pub(super) struct Pointing {
    at: Option<(f32, f32)>,
    /// The bar held, and where in its thumb.
    grip: Option<(u32, Axis, f32)>,
    /// Hovered nodes, outermost first.
    over: Vec<u32>,
    /// Travel that has not yet reached a notch, for a snapping scroller.
    turned: Option<(u32, Axis, f32)>,
}

/// What the pointer shows over the presented frame.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(u8)]
pub enum Cursor {
    #[default]
    Arrow,
    Link,
    Text,
}

impl<C: Calls, H: Http, const D: bool, const E: bool, const R: bool, const S: u32>
    Host<C, H, D, E, R, S>
{
    /// The pointer moved, with or without a button held.
    pub fn pointer_move(&mut self, x: f32, y: f32) -> Result<(), String> {
        self.pointing.at = Some((x, y));
        #[cfg(feature = "slider")]
        if self.slider_position().is_some() {
            self.drag_slider(x);
            return Ok(());
        }
        if let Some((node, axis, grip)) = self.pointing.grip {
            self.drag_bar(node, axis, (x, y), grip);
            return self.settle();
        }
        self.settle_hover()
    }

    /// The pointer left the window.
    pub fn pointer_exit(&mut self) -> Result<(), String> {
        self.pointing.at = None;
        self.settle_hover()
    }

    /// Report the nodes that the pointer entered and left. Call this after a new
    /// frame too, because content can move under a still pointer.
    pub fn settle_hover(&mut self) -> Result<(), String> {
        let over = match (self.pointing.at, self.presented()) {
            (Some((x, y)), Some(frame)) => {
                let (x, y) = (x.floor() as i32, y.floor() as i32);
                let hits = frame.hovers.iter().filter(|c| c.covers(x, y));
                let mut over: Vec<u32> = hits.map(|c| c.node).collect();
                // Only the topmost of the nodes and its ancestors are hovered.
                if let Some(&top) = over.last() {
                    over.retain(|&n| n == top || self.inside(top, n));
                }
                over
            }
            _ => Vec::new(),
        };
        if over == self.pointing.over {
            return Ok(());
        }
        let before = std::mem::replace(&mut self.pointing.over, over.clone());
        for &node in before.iter().rev().filter(|n| !over.contains(n)) {
            self.hover(node, None)?;
        }
        for &node in over.iter().filter(|n| !before.contains(n)) {
            if let Some(control) = self
                .presented()
                .and_then(|f| f.hovers.iter().find(|c| c.node == node))
            {
                let r = control.rect;
                self.hover(node, Some([r.x, r.y, r.w, r.h].map(|n| n as f32)))?;
            }
        }
        Ok(())
    }

    pub fn cursor(&self) -> Cursor {
        let Some((x, y)) = self.pointing.at.filter(|_| self.pointing.grip.is_none()) else {
            return Cursor::Arrow;
        };
        if self.bar_at(x, y).is_some() {
            return Cursor::Arrow;
        }
        match self.hit(x, y).filter(|&n| self.enabled(n)) {
            Some(n) if self.editable(n) => Cursor::Text,
            Some(n)
                if self.text_action(n)
                    && self.kind(n) == Some(Kind::Text)
                    && self.snapshot.parent(n).and_then(|p| self.kind(p)) == Some(Kind::Text) =>
            {
                Cursor::Link
            }
            Some(n)
                if self
                    .companion
                    .nodes
                    .get(&n)
                    .is_some_and(|m| m.href.is_some()) =>
            {
                Cursor::Link
            }
            _ => Cursor::Arrow,
        }
    }

    /// The button or link under the pointer.
    #[cfg(feature = "hints")]
    pub fn pointed(&self) -> Option<u32> {
        let (x, y) = self.pointing.at.filter(|_| self.pointing.grip.is_none())?;
        let free = self.bar_at(x, y).is_none();
        self.hit(x, y).filter(|_| free)
    }

    pub(super) fn bar_at(&self, x: f32, y: f32) -> Option<(u32, Axis, crate::bars::Bar)> {
        let (px, py) = (x.floor() as i32, y.floor() as i32);
        let under = self.ports_at(px, py);
        let top = under.clone().next_back()?.node;
        // A scroller's bar is painted over the scrollers inside it.
        let around = under.filter(|s| s.node == top || self.inside(top, s.node));
        let held = around.flat_map(|port| {
            let shown = bars(&self.snapshot, port).into_iter().flatten();
            let held = shown.filter(|(_, bar)| bar.track.contains(px, py));
            held.map(|(axis, bar)| (port.node, axis, bar))
        });
        // Only the ink of a thumb is drawn, so it goes before the space around it and the tracks.
        held.min_by_key(|(_, _, bar)| {
            let [ink, thumb] = [bar.ink(), bar.thumb].map(|part| part.contains(px, py));
            (!ink, !thumb)
        })
    }

    /// Take a press on a scroll bar before the content under it.
    pub(super) fn grip_bar(&mut self, x: f32, y: f32) -> bool {
        self.pointing.at = Some((x, y));
        let Some((node, axis, bar)) = self.bar_at(x, y) else {
            return false;
        };
        let (at, start, length) = match axis {
            Axis::Down => (y, bar.thumb.y as f32, bar.thumb.h as f32),
            Axis::Across => (x, bar.thumb.x as f32, bar.thumb.w as f32),
        };
        let inside = (start..start + length).contains(&at);
        if inside {
            self.pointing.grip = Some((node, axis, at - start));
        } else {
            // A press beside the thumb moves one page toward the pointer.
            let page = match axis {
                Axis::Down => bar.track.h as f32,
                Axis::Across => bar.track.w as f32,
            };
            let by = if at < start { -page } else { page } * 0.9;
            self.travel(node, axis, by);
        }
        true
    }

    /// Whether the pointer holds a scroll bar.
    #[cfg(feature = "pointer-events")]
    pub(super) fn gripping(&self) -> bool {
        self.pointing.grip.is_some()
    }

    /// A released bar rests on a snap position, when its scroller has some.
    pub(super) fn release_bar(&mut self) -> bool {
        let held = self.pointing.grip.take();
        held.map(|(node, axis, _)| self.rest(node, axis)).is_some()
    }

    /// Move a pane to a place, and rest on the nearest snap position as a released bar does.
    pub fn seek(&mut self, node: u32, axis: Axis, wanted: f32) {
        self.place(node, axis, wanted);
        // A list mounts the rows around another place later, and their stops with them.
        if !self.engine.holds_window(node) {
            self.rest(node, axis);
        }
    }

    fn rest(&mut self, node: u32, axis: Axis) {
        let stops = &stops(&self.snapshot, &self.companion, node)[axis as usize];
        if let Some((from, most, page)) = self.extent(node, axis).filter(|_| !stops.is_empty()) {
            let rest = stops.destination(from.into(), page.into(), (most + page).into());
            self.place(node, axis, rest as f32);
        }
    }

    fn drag_bar(&mut self, node: u32, axis: Axis, (x, y): (f32, f32), grip: f32) {
        let ports = self.presented().map(|p| &p.scrollers);
        let Some(port) = ports.and_then(|all| all.iter().find(|s| s.node == node).copied()) else {
            self.pointing.grip = None;
            return;
        };
        let shown = bars(&self.snapshot, &port).into_iter().flatten();
        let Some((_, bar)) = shown.into_iter().find(|(a, _)| *a == axis) else {
            return;
        };
        let wanted = match axis {
            Axis::Down => bar.offset(y - grip - bar.track.y as f32, bar.track.h, bar.thumb.h),
            Axis::Across => bar.offset(x - grip - bar.track.x as f32, bar.track.w, bar.thumb.w),
        };
        self.place(node, axis, wanted);
    }

    pub(super) fn place(&mut self, node: u32, axis: Axis, wanted: f32) {
        match axis {
            Axis::Down => {
                if let Some((_, most)) = self.port(node) {
                    self.user_scroll(node, wanted.clamp(0., most), most);
                }
            }
            Axis::Across => {
                self.pan_to(node, wanted);
            }
        }
    }

    /// The displayed offset, maximum offset and length of the port on one axis.
    pub fn extent(&self, node: u32, axis: Axis) -> Option<(f32, f32, f32)> {
        let (clip, most) = self.port(node)?;
        Some(match axis {
            Axis::Down => (self.offset(node).min(most), most, clip.height),
            Axis::Across => {
                let item = self.snapshot.item(node)?;
                let most = crate::paint::scroll_width(&self.snapshot, &item.node);
                (self.offset_across(node).min(most), most, clip.width)
            }
        })
    }

    /// Where `by` takes a scroller on one axis, if it moves that way.
    pub(super) fn destination(&self, node: u32, axis: Axis, by: f32) -> Option<f32> {
        let (from, most, page) = self.extent(node, axis)?;
        let wanted = (from + by).clamp(0., most);
        if wanted == from {
            return None;
        }
        let stops = &stops(&self.snapshot, &self.companion, node)[axis as usize];
        if stops.is_empty() {
            return Some(wanted);
        }
        let next = stops.step(from, wanted, page.into(), (most + page).into());
        // A list that holds only the rows near its port may not know the next stop.
        next.or_else(|| self.engine.holds_window(node).then_some(wanted))
    }

    /// Move one pane by a distance, respecting its snap positions.
    pub fn travel(&mut self, node: u32, axis: Axis, by: f32) {
        if let Some(wanted) = self.destination(node, axis, by) {
            self.place(node, axis, wanted);
        }
    }

    pub(super) fn snaps(&self, node: u32, axis: Axis) -> bool {
        let snap = self.companion.nodes.get(&node).and_then(|m| m.snap);
        snap.is_some_and(|s| match axis {
            Axis::Across => s.axes.0,
            Axis::Down => s.axes.1,
        })
    }

    /// Bubble a sideways key from the focus toward the page. Without focus, use
    /// the first visible port.
    pub(super) fn pan_by(&mut self, by: f32) {
        let focus = self.live_focus();
        let mut ports = self.presented.iter().flat_map(|p| &p.scrollers);
        let moves = |port: &crate::paint::Scroller| {
            let n = port.node;
            let owns = focus.is_none_or(|f| f == n || self.inside(f, n));
            let live = owns && !port.port.is_empty() && !self.inert(n);
            let wanted = live.then(|| self.destination(n, Axis::Across, by))?;
            Some((n, wanted?))
        };
        let moved = match focus {
            Some(_) => ports.rev().find_map(moves),
            None => ports.find_map(moves),
        };
        if let Some((node, wanted)) = moved {
            self.place(node, Axis::Across, wanted);
        }
    }

    /// Turn the wheel over a point, or swipe a touchpad, in either axis.
    pub fn wheel_turn(&mut self, x: f32, y: f32, axis: Axis, by: f32) -> Result<(), String> {
        let (px, py) = (x.floor() as i32, y.floor() as i32);
        let mut hits = self.ports_at(px, py).rev().map(|s| s.node);
        let Some(top) = hits.next() else {
            return Ok(());
        };
        let room = |n: u32| {
            let around = n == top || self.inside(top, n);
            Some((n, around.then(|| self.destination(n, axis, by))??))
        };
        let Some((node, wanted)) = std::iter::once(top).chain(hits).find_map(room) else {
            return Ok(());
        };
        if self.snaps(node, axis) {
            let before = self.pointing.turned.take();
            let kept = before.filter(|t| (t.0, t.1) == (node, axis) && t.2 * by > 0.);
            let sum = by + kept.map_or(0., |t| t.2);
            if sum.abs() < NOTCH {
                self.pointing.turned = Some((node, axis, sum));
                return Ok(());
            }
            if kept.is_some() {
                self.travel(node, axis, sum);
                return self.settle();
            }
        }
        self.place(node, axis, wanted);
        self.settle()
    }
}
