//! The ways to deliver one input and show the frame that it makes.
use super::*;
use display::{frame::Grid, paint::Native};

/// The painter of a window without DirectWrite.
struct Bitmap(Grid);

impl Native for Bitmap {
    fn grid(&self) -> Grid {
        self.0
    }

    #[cfg(feature = "scales")]
    fn set_grid(&mut self, grid: Grid) {
        self.0 = grid;
    }
}

impl<C: Sources> Display<C> {
    pub fn dispatch(
        &mut self,
        input: Input,
        mut show: impl FnMut(Frame, (u32, u32)) -> Result<Frame, String>,
    ) -> Result<bool, String> {
        dispatch_frame::<false, false, _>(
            &mut self.host,
            input,
            &mut self.spare,
            None,
            None,
            Some(&mut self.view),
            |frame, batch, pixels, _| show(frame, pixels).map(|frame| (frame, batch)),
        )
    }

    #[cfg(windows)]
    pub fn composed_text(
        &mut self,
        message: Message,
        animation: Option<(&mut Animation<C>, Duration)>,
        show: impl FnMut(Frame, Vec<Quad>, (u32, u32), TextLayer) -> Result<(Frame, Vec<Quad>), String>,
    ) -> Result<bool, String> {
        let Some(input) = self.receive(message)? else {
            return Ok(true);
        };
        dispatch_frame::<true, true, _>(
            &mut self.host,
            input,
            &mut self.spare,
            Some(&mut self.batch),
            animation,
            Some(&mut self.view),
            show,
        )
    }

    /// Retain the hardware commands and the hit map for the same displayed frame.
    pub fn composed(
        &mut self,
        message: Message,
        animation: Option<(&mut Animation<C>, Duration)>,
        mut show: impl FnMut(Frame, Vec<Quad>, (u32, u32)) -> Result<(Frame, Vec<Quad>), String>,
    ) -> Result<bool, String> {
        let Some(input) = self.receive(message)? else {
            return Ok(true);
        };
        dispatch_frame::<true, false, _>(
            &mut self.host,
            input,
            &mut self.spare,
            Some(&mut self.batch),
            animation,
            Some(&mut self.view),
            |frame, batch, pixels, _| show(frame, batch, pixels),
        )
    }
}

pub fn dispatch(
    host: &mut Host,
    input: Input,
    show: impl FnMut(Frame) -> Result<Frame, String>,
) -> Result<bool, String> {
    dispatch_reusing(host, input, &mut Vec::new(), show)
}

/// Reuse at most one retired allocation per engine, up to eight MiB.
pub fn dispatch_reusing(
    host: &mut Host,
    input: Input,
    spare: &mut Vec<u32>,
    mut show: impl FnMut(Frame) -> Result<Frame, String>,
) -> Result<bool, String> {
    dispatch_layers(host, input, spare, None, |frame, quads| {
        show(frame).map(|frame| (frame, quads))
    })
}

/// Retain the commands belonging to the displayed frame across expose events.
pub fn dispatch_layers(
    host: &mut Host,
    input: Input,
    spare: &mut Vec<u32>,
    batch: Option<&mut Vec<Quad>>,
    mut show: impl FnMut(Frame, Vec<Quad>) -> Result<(Frame, Vec<Quad>), String>,
) -> Result<bool, String> {
    dispatch_frame::<false, false, _>(host, input, spare, batch, None, None, |frame, q, _, _| {
        show(frame, q)
    })
}

/// A hardware presenter clears its target before drawing a nonempty batch.
/// Only frames with no commands carry a pixel buffer.
pub fn dispatch_composed(
    host: &mut Host,
    input: Input,
    spare: &mut Vec<u32>,
    batch: &mut Vec<Quad>,
    animation: Option<(&mut Animation, Duration)>,
    mut show: impl FnMut(Frame, Vec<Quad>) -> Result<(Frame, Vec<Quad>), String>,
) -> Result<bool, String> {
    dispatch_frame::<true, false, _>(
        host,
        input,
        spare,
        Some(batch),
        animation,
        None,
        |frame, q, _, _| show(frame, q),
    )
}

pub(super) fn position<C: Sources>(
    host: &Host<C>,
    view: Option<&Viewport>,
    x: i32,
    y: i32,
) -> (f32, f32) {
    let Some(view) = view else {
        return (x as f32, y as f32);
    };
    #[cfg(all(windows, feature = "directwrite"))]
    if let Some(labels) = &view.labels {
        return labels.shown.logical(x, y);
    }
    // Invert the displayed stretch, including rounding at fractional DPI.
    let (width, height) = host
        .presented()
        .map_or(host.size(), |p| (p.frame.width, p.frame.height));
    (
        x as f32 * width as f32 / view.shown.0 as f32,
        y as f32 * height as f32 / view.shown.1 as f32,
    )
}

pub(super) fn dispatch_frame<const HARDWARE: bool, const COLLECT: bool, C: Sources>(
    host: &mut Host<C>,
    input: Input,
    spare: &mut Vec<u32>,
    mut batch: Option<&mut Vec<Quad>>,
    mut animation: Option<(&mut Animation<C>, Duration)>,
    mut view: Option<&mut Viewport>,
    mut show: impl FnMut(Frame, Vec<Quad>, (u32, u32), TextLayer) -> Result<(Frame, Vec<Quad>), String>,
) -> Result<bool, String> {
    if (C::DATA || !C::NAMES.is_empty() || cfg!(any(feature = "loopback", feature = "reads")))
        && !matches!(input, Input::Close)
    {
        host.settle()?;
    }
    let revision = animation
        .as_ref()
        .and_then(|(a, _)| a.projected)
        .and_then(|_| host.presentation_offsets().map(|p| p.0));
    if let Some((a, _)) = animation.as_mut() {
        if a.projected != revision {
            a.next = Some(Duration::ZERO);
        }
    }
    #[cfg(feature = "surfaces")]
    let input = if let Some(v) = view.as_deref_mut() {
        v.surfaces.drain(host, std::io::stderr())?;
        let grid = display::frame::Grid::new(host.size(), v.shown);
        let consumed = v.surfaces.input(host, input, |x, y| grid.logical(x, y));
        if consumed {
            Input::Tick
        } else {
            input
        }
    } else {
        input
    };
    let expose = matches!(input, Input::Expose);
    // A slider that reports each value can resize a window that fits its content.
    #[cfg(feature = "slider")]
    if matches!(input, Input::Size(..) | Input::Resize(..))
        && !(cfg!(feature = "pointers") && host.view().slider.is_some())
    {
        host.pointer_leave();
    }
    match input {
        Input::Size(w, h) | Input::Resize((w, h), _) if w == 0 || h == 0 => (),
        Input::Size(w, h) | Input::Resize((w, h), _) => {
            let pixels = (w, h);
            let size = if let Input::Resize(_, dpi) = input {
                layout(pixels, dpi)?
            } else {
                pixels
            };
            if view.is_none() && size != pixels {
                return Err("scaled input needs a window viewport".into());
            }
            #[cfg(feature = "follow-end")]
            host.scroll_scale(pixels.1 as f32 / size.1 as f32);
            if size != host.size() {
                host.resize(size)?;
            }
            if let Some(v) = view.as_mut() {
                v.pixels = pixels;
            }
        }
        Input::Down(px, py) => {
            let (x, y) = position(host, view.as_deref(), px, py);
            host.pointer_down(x, y)?;
        }
        #[cfg(feature = "slider")]
        Input::Drag(px) => host.drag_slider(position(host, view.as_deref(), px, 0).0),
        #[cfg(feature = "shell")]
        Input::Move(px, py) => {
            let (x, y) = position(host, view.as_deref(), px, py);
            host.pointer_move(x, y)?;
        }
        #[cfg(feature = "shell")]
        Input::Leave => host.pointer_exit()?,
        #[cfg(feature = "shell")]
        Input::Pan(px, py, dx) => {
            let (x, y) = position(host, view.as_deref(), px, py);
            host.wheel_turn(x, y, display::bars::Axis::Across, dx)?;
        }
        Input::Up(px, py) | Input::MouseUp(px, py, _) => {
            let hit = position(host, view.as_deref(), px, py);
            let at = hit;
            #[cfg(all(windows, feature = "directwrite"))]
            let at = view
                .as_ref()
                .and_then(|v| v.labels.as_ref())
                .map_or(at, |labels| {
                    let (sx, sy) = labels.shown.scale();
                    (px as f32 / sx, py as f32 / sy)
                });
            let held = match input {
                Input::MouseUp(_, _, keys) => Some(keys),
                _ => None,
            };
            host.pointer_release(hit, at, held)?;
        }
        Input::Context(at) => {
            let at = at.map(|(x, y)| position(host, view.as_deref(), x, y));
            host.context_menu(at)?;
        }
        #[cfg(feature = "pointers")]
        Input::MouseDown(px, py, held) => {
            let (x, y) = position(host, view.as_deref(), px, py);
            host.pointer_down_with(x, y, held)?;
        }
        #[cfg(feature = "pointers")]
        Input::MouseMove(px, py, held, button) => {
            let (x, y) = position(host, view.as_deref(), px, py);
            host.pointer_move_with(x, y, held, button)?;
        }
        #[cfg(feature = "pointers")]
        Input::Lift(px, py, held) => {
            let (x, y) = position(host, view.as_deref(), px, py);
            host.pointer_lift(x, y, held)?;
        }
        #[cfg(feature = "pointers")]
        Input::Cancel => host.pointer_cancel()?,
        #[cfg(not(feature = "pointers"))]
        Input::Cancel => host.pointer_leave(),
        Input::Wheel(px, py, dy) => {
            let (x, y) = position(host, view.as_deref(), px, py);
            host.wheel(x, y, dy)?;
        }
        #[cfg(feature = "fields")]
        input @ (Input::FieldFocus(_) | Input::FieldTab(_)) => {
            if let Some(field) = view
                .as_ref()
                .and_then(|v| v.entries.iter().flatten().next())
            {
                field.route(host, input)?;
            }
        }
        // A focused field receives text from its native store, including
        // space and backspace. Let Tab move through the shared focus order.
        #[cfg(feature = "fields")]
        Input::Stroke(key, _, _)
            if key != "Tab"
                && C::INPUTS != 0
                && view.as_ref().is_some_and(|v| {
                    v.entries.iter().flatten().any(|entry| entry.focused(host))
                }) => {}
        Input::Stroke(key, held, repeat) => {
            if host.stroke(key, held, repeat)? != display::After::Stay {
                return Ok(false);
            }
            #[cfg(feature = "surfaces")]
            if let ("Tab", Some(v)) = (key, view.as_deref()) {
                v.surfaces.skip_ended(host, held.shift);
            }
        }
        #[cfg(feature = "tray")]
        Input::Typed(key, held, repeat) => {
            let after = host.stroke(key.encode_utf8(&mut [0; 4]), held, repeat)?;
            if after != display::After::Stay {
                return Ok(false);
            }
        }
        #[cfg(feature = "before-unload")]
        Input::Close if !host.request_close()? => (),
        Input::Close => return Ok(false),
        #[cfg(feature = "surfaces")]
        Input::Physical(..) | Input::BlurCanvas => (),
        Input::Expose | Input::Tick => (),
    }
    #[cfg(any(feature = "before-unload", feature = "resident"))]
    if host.take_close() {
        return Ok(false);
    }
    let mut due = animation
        .as_ref()
        .is_some_and(|(a, now)| a.next.is_some_and(|t| t <= *now));
    #[cfg(feature = "semantics")]
    if let Some(v) = &view {
        v.follow_readers(host);
    }
    let dest = view.as_ref().map_or(host.size(), |v| v.pixels);
    let resized = view.as_ref().is_some_and(|v| v.shown != dest);
    #[cfg(all(windows, feature = "directwrite"))]
    let native = view.as_ref().is_some_and(|v| v.labels.is_some());
    #[cfg(not(all(windows, feature = "directwrite")))]
    let native = false;
    due |= native && resized;
    due |= !COLLECT && view.as_ref().is_some_and(|v| !v.text.is_empty());
    if (expose || resized) && !host.stale() && !due {
        if let Some(previous) = host.presented() {
            show(
                previous.frame.clone(),
                batch.as_deref().cloned().unwrap_or_default(),
                dest,
                view.as_ref().map(|v| v.text.clone()).unwrap_or_default(),
            )?;
            if let Some(v) = view.as_mut() {
                v.publish(false, false, false);
                #[cfg(feature = "button-access")]
                v.publish_buttons(host, &previous.controls);
                #[cfg(feature = "semantics")]
                v.publish_tree(host, &previous.places);
            }
        }
    }
    // Acknowledging a frame can release a queued revision. Show that one
    // before sleeping for the next input, too.
    #[cfg(feature = "shell")]
    let mut still = false;
    #[cfg(not(feature = "shell"))]
    let still = true;
    loop {
        host.leave_closed();
        #[cfg(feature = "forms")]
        if C::FORMS {
            if let Some(v) = view.as_deref_mut() {
                v.forms.follow(host)?;
            }
        }
        #[cfg(feature = "shell")]
        if !host.stale() && !due && !still {
            // Content can move under a pointer that does not. Look once for
            // each input, so a hover that moves it away cannot repeat.
            still = true;
            host.settle_hover()?;
            continue;
        }
        if !host.stale() && !due {
            debug_assert!(still);
            break;
        }
        due = false;
        // The most pixels to keep for the next frame, enough for a window of 5120 by 2880.
        const LIMIT: usize = 16 * 1024 * 1024;
        let (width, height) = if native { dest } else { host.size() };
        let count = width as usize * height as usize;
        let limit = LIMIT.min(count.saturating_mul(2));
        let mut pixels = std::mem::take(spare);
        if pixels.capacity() > limit {
            pixels = Vec::new();
        } else if pixels.capacity() != 0 && pixels.capacity() < count && count <= LIMIT {
            pixels = Vec::with_capacity(count.next_power_of_two());
        }
        // Keep the displayed commands available until the presenter accepts
        // their replacement, even when a resize switches to a CPU upload.
        let mut commands = if let Some((a, _)) = animation.as_mut() {
            std::mem::take(&mut a.pending)
        } else if let Some(v) = view.as_mut() {
            std::mem::take(&mut v.pending)
        } else {
            Vec::new()
        };
        let mut next = None;
        let effects = if let Some((a, now)) = animation.as_mut() {
            a.effects.clear();
            let effects = if let Some(sample) = &mut a.sample {
                next = sample(host, *now, &mut a.effects)?;
                if next.is_some_and(|t| t <= *now) {
                    return Err("request an animation deadline after the sample time".into());
                }
                Effects::Indexed(&a.effects)
            } else {
                let (_, rows) = host.presentation_offsets().unwrap_or_default();
                Effects::rows(rows, &mut a.effects)
            };
            Some(effects)
        } else {
            None
        };
        #[cfg(feature = "scales")]
        let scales = view.as_ref().is_some_and(|v| v.scales);
        let effect = |id| {
            #[allow(unused_mut)]
            let mut effect = effects.as_ref().map_or_else(Effect::default, |e| e.get(id));
            #[cfg(feature = "scales")]
            if scales {
                effect.pose = host.pose(id);
            }
            effect
        };
        let plain = effects.is_none();
        #[cfg(feature = "scales")]
        let plain = plain && !scales;
        let (mut painted, text) = match view.as_deref_mut() {
            #[cfg(all(windows, feature = "directwrite"))]
            Some(Viewport {
                labels: Some(labels),
                #[cfg(feature = "forms")]
                forms,
                ..
            }) => {
                commands.clear();
                labels.begin(Grid::new(host.size(), dest));
                labels.records = !COLLECT;
                let restores = !COLLECT && count >= crate::labels::ground::LEAST;
                let spare = restores.then(|| std::mem::take(&mut pixels));
                labels.ground.begin(spare);
                #[cfg(feature = "forms")]
                forms.tops(&mut labels.tops);
                let mut painted = host.stage_native_layers::<HARDWARE>(
                    pixels,
                    labels,
                    Some(&mut commands),
                    effect,
                );
                labels.ground.end(&mut painted.frame);
                let pending = std::mem::take(&mut labels.pending);
                labels.check()?;
                (
                    painted,
                    TextLayer {
                        labels: (!pending.is_empty()).then(|| pending.into()),
                    },
                )
            }
            _ if !plain => (
                host.stage_native_layers::<HARDWARE>(
                    pixels,
                    &mut Bitmap(Grid::ONE),
                    batch.is_some().then_some(&mut commands),
                    effect,
                ),
                TextLayer::default(),
            ),
            _ => (
                host.stage_static_layers::<HARDWARE>(
                    pixels,
                    batch.is_some().then_some(&mut commands),
                ),
                TextLayer::default(),
            ),
        };
        #[cfg(feature = "fields")]
        if let Some(v) = view.as_deref_mut() {
            field::follow(v, host, &painted.controls)?;
        }
        #[cfg(feature = "fields")]
        let mounted = |node| {
            view.as_ref().is_some_and(|v| {
                v.entries
                    .iter()
                    .flatten()
                    .any(|entry| entry.matches(host, node))
            })
        };
        #[cfg(feature = "paired-fields")]
        if C::INPUTS == 2 {
            let mut areas = painted
                .controls
                .iter()
                .filter(|control| mounted(control.node))
                .map(|control| control.rect.intersect(control.clip));
            if let (Some(first), Some(second)) = (areas.next(), areas.next()) {
                if !first.intersect(second).is_empty() {
                    return Err("place native inputs in separate rectangles".into());
                }
            }
        }
        if !painted.has_only_readonly_rows()
            && painted.controls.iter().any(|control| {
                #[cfg(feature = "fields")]
                if mounted(control.node) || field::hidden(host.snapshot(), control.node) {
                    return false;
                }
                #[cfg(feature = "forms")]
                if C::FORMS {
                    return false;
                }
                host.snapshot()
                    .item(control.node)
                    .is_some_and(|item| item.node.flags & exact_scene::flag::EDITABLE != 0)
            })
        {
            return Err(
                "this Windows trial has no text services yet; use a page without fields".into(),
            );
        }
        let (frame, quads) = show(painted.frame, commands, dest, text.clone())?;
        if let Some(v) = view.as_mut() {
            let revision = host.snapshot().header.revision;
            // Focus ink alone must not cancel a button-up already in the queue.
            let moved = host.presented().is_none_or(|old| {
                old.controls != painted.controls || old.scrollers != painted.scrollers
            });
            #[cfg(feature = "pointers")]
            let moved = moved
                || host
                    .presented()
                    .is_some_and(|old| old.pointers != painted.pointers);
            let changed = moved || v.revision != revision;
            #[cfg(feature = "shell")]
            let moved = {
                // Another element can take a node's number and its place.
                let scene = host.snapshot();
                let live = painted.controls.iter();
                #[cfg(feature = "pointers")]
                let live = live.chain(painted.pointers.iter().map(|(p, _)| p));
                let live = live
                    .map(|c| scene.item(c.node).map_or(0, |i| i.node.generation))
                    .collect();
                std::mem::replace(&mut v.generations, live) != v.generations || moved
            };
            // Rows can move under the cursor while the list itself stays put.
            let same_port = std::mem::take(&mut v.sampled)
                && host.presented().is_some_and(|old| {
                    let ([a], [b]) = (&old.scrollers[..], &painted.scrollers[..]) else {
                        return false;
                    };
                    a.node == b.node
                        && a.port == b.port
                        && a.content == b.content
                        && a.offset != b.offset
                });
            #[cfg(all(windows, feature = "directwrite"))]
            if let Some(labels) = &mut v.labels {
                labels.shown = labels.grid;
            }
            v.text = text;
            v.publish(changed, moved, same_port);
            #[cfg(feature = "button-access")]
            v.publish_buttons(host, &painted.controls);
            v.revision = revision;
            #[cfg(feature = "semantics")]
            v.publish_tree(host, &painted.places);
        }
        if let Some(current) = batch.as_deref_mut() {
            let previous = std::mem::replace(current, quads);
            if let Some((a, _)) = animation.as_mut() {
                a.pending = previous;
                a.next = next;
            } else if let Some(v) = view.as_mut() {
                v.pending = previous;
            }
        }
        painted.frame = frame;
        let retired = host.present_recycling(painted)?;
        #[cfg(all(windows, feature = "directwrite"))]
        if let Some(labels) = view.as_mut().and_then(|v| v.labels.as_mut()) {
            labels.ground.presented();
        }
        if retired.capacity() <= limit {
            *spare = retired;
        }
    }
    #[cfg(feature = "surfaces")]
    if let Some(v) = view.as_deref_mut() {
        // An action can change just a canvas argument, without making a new frame.
        let pixels = if native { dest } else { host.size() };
        v.surfaces.sync(host, pixels)?;
        v.surfaces.post(host);
    }
    if let Some((a, _)) = animation {
        a.projected = revision;
    }
    Ok(true)
}
