//! A frame can inspect the engine. Only its backend can drive a turn.
use super::*;
use crate::{host::WindowFacts, navigation::Navigation, paint::View, Host, Key, Painted};
use exact_core_engine::CoreEngine;
use exact_image_api::ImageSize;

pub(super) struct Surface<'a> {
    pub view: View<'a>,
    pub sampling: crate::frame::Sampling,
    pub media: Option<&'a crate::host::Media>,
    #[cfg(all(feature = "commands", feature = "origin"))]
    pub collection_modal: Option<u64>,
    pub nav: &'a Navigation,
    // A local host can refill a window and dispatch its press in one turn.
    pub joins_press: bool,
    pub engine: &'a CoreEngine,
    pub presented: Option<&'a Painted>,
}

impl Surface<'_> {
    pub fn ground(&self, palette: crate::paint::Palette) -> crate::Frame {
        crate::Frame {
            width: self.view.size.0,
            height: self.view.size.1,
            pixels: vec![crate::frame::opaque(palette.canvas())],
        }
    }

    pub fn inert(&self, node: u32) -> bool {
        let scene = self.view.snapshot;
        self.nav.covered(scene, node)
            || self.nav.inert(scene, self.view.companion, node)
            || self
                .view
                .menus
                .is_some_and(|m| m.hidden(scene, self.view.companion, node))
    }

    pub fn title(&self) -> Option<String> {
        self.view
            .companion
            .nodes
            .values()
            .find_map(|m| m.head_title.clone())
    }
}

pub(super) trait Backend {
    #[cfg(all(feature = "canvas-trial", exact_canvas_draw))]
    fn take_reload(&mut self) -> bool {
        false
    }
    #[cfg(feature = "commands")]
    fn report(&mut self, _: &mut windows::Port) {}
    #[cfg(feature = "tray")]
    fn statuses(&self) -> &[crate::host::status::Status] {
        &[]
    }
    #[cfg(feature = "tray")]
    fn take_ask(&mut self) -> Option<tray::Ask> {
        None
    }
    /// Whether an action called `close()`. A game and a drawing admit no such action.
    fn take_close(&mut self) -> bool {
        false
    }
    /// Whether an action called `removeAllRanges()` since the last frame.
    #[cfg(feature = "commands")]
    fn take_unselect(&mut self) -> bool {
        false
    }
    /// Whether the app asked for the full screen or for its window back. A game and a drawing
    /// admit neither command.
    fn take_screen(&mut self) -> Option<bool> {
        None
    }
    /// The ticket and the element of each motion whose end an action awaits. A drawing admits no
    /// such action.
    fn take_motions(&mut self) -> Vec<(u32, u32)> {
        Vec::new()
    }
    /// Tell the app what its window reports. A game and a drawing cannot read it.
    fn follow_window(&mut self, _facts: WindowFacts) -> Result<(), String> {
        Ok(())
    }
    /// What actions asked of the page in an `iframe`, by its node.
    #[cfg(feature = "reader")]
    fn take_asks(&mut self) -> Vec<(u32, crate::host::asks::Ask)> {
        Vec::new()
    }
    /// The texts of `postMessage`, oldest first.
    #[cfg(feature = "surfaces")]
    fn take_surface_messages(&mut self) -> Vec<exact_core_engine::SurfaceMessage> {
        Vec::new()
    }
    #[cfg(feature = "commands")]
    fn revoke(&mut self) -> Result<(), String> {
        Err("Guarded windows require a desktop session".into())
    }
    #[cfg(feature = "account")]
    fn recovery(&mut self) -> Option<origin::startup::Prompt> {
        None
    }
    #[cfg(feature = "account")]
    fn screen(&self) -> account::Screen {
        account::Screen::Fixed
    }

    fn appearance(&mut self, _dark: bool, _accent: Option<u32>) -> Result<(), String> {
        Ok(())
    }
    fn advance_height(&mut self, _ms: f64) -> Result<(), String> {
        Ok(())
    }
    fn picture(&mut self, _now: f64) -> Result<Option<crate::Frame>, String> {
        Ok(None)
    }
    #[cfg(feature = "canvas-trial")]
    fn canvases(&self, _: &mut HashMap<u32, raster::Photo>) {}
    #[cfg(all(feature = "canvas-trial", exact_canvas_draw))]
    fn projections(&self, _: &[Control]) -> Result<Vec<canvas::Layer>, String> {
        Ok(Vec::new())
    }
    fn surface(&self) -> Surface<'_>;
    fn provider(&self) -> &impl Http;
    fn stale(&self) -> bool;
    fn deliveries(&self) -> u64 {
        0
    }
    fn hold(&mut self);
    fn present(&mut self, painted: Painted, sizes: &[ImageSize]) -> Result<(), String>;
    fn image_results(&mut self, _: Vec<raster::Outcome>) -> Result<(), String> {
        Err("Collection plans cannot declare image handlers".into())
    }
    fn settle(&mut self) -> Result<(), String>;
    #[cfg(feature = "commands")]
    fn pick_files(&mut self, target: Target, wire: Option<&str>) -> Result<bool, String>;
    #[cfg(feature = "commands")]
    fn revoke_files(&self) {}
    #[cfg(feature = "script-http")]
    fn picked(&self, _: &str, _: &std::sync::Arc<std::fs::File>, _: std::ops::Range<u64>) {}
    #[cfg(feature = "origin")]
    fn take_change(&mut self, _: Target, _: u64) -> Option<String> {
        None
    }
    fn input(&mut self, action: Action) -> Result<(), String>;
    #[cfg(feature = "transfers")]
    fn transfer(&mut self, _: &mut drag::Session, _: drag::Event) -> Result<(), String> {
        Ok(())
    }
    fn blur(&mut self) -> Option<crate::host::Editor> {
        None
    }
    #[cfg(feature = "providers")]
    fn view_commands(&mut self) -> Vec<crate::providers::ViewCommand> {
        Vec::new()
    }
    fn aim(&mut self) -> Vec<(u32, crate::host::Aimed)> {
        Vec::new()
    }
    fn deadline(&mut self) -> Option<f64> {
        None
    }
    fn wake(&mut self, _now: f64) -> Result<(), String> {
        Ok(())
    }
    fn close(&mut self) -> Result<(), String> {
        Ok(())
    }
    fn finish(
        self,
        _events: &std::sync::mpsc::Receiver<Action>,
        #[cfg(feature = "commands")] _: &windows::Ticket,
    ) -> Result<(), String>
    where
        Self: Sized,
    {
        Ok(())
    }
}

impl<C: crate::Calls, H: Http> Backend for Host<C, H> {
    fn finish(
        mut self,
        events: &std::sync::mpsc::Receiver<Action>,
        #[cfg(feature = "commands")] ticket: &windows::Ticket,
    ) -> Result<(), String> {
        // Deliver outstanding saves and any checkpoints their replies release.
        while C::durable() && self.unanswered() != 0 {
            {
                #[cfg(feature = "commands")]
                let Some(_turn) = ticket.enter()?
                else {
                    break;
                };
                self.settle()?;
            }
            if self.unanswered() != 0 {
                events
                    .recv()
                    .map_err(|_| "Document worker disconnected during close")?;
            }
        }
        Ok(())
    }

    #[cfg(feature = "tray")]
    fn statuses(&self) -> &[crate::host::status::Status] {
        self.statuses()
    }
    #[cfg(feature = "tray")]
    fn take_ask(&mut self) -> Option<tray::Ask> {
        let shows = self.take_window()?;
        Some(if shows {
            tray::Ask::Show
        } else {
            tray::Ask::Hide
        })
    }
    fn take_close(&mut self) -> bool {
        self.take_close()
    }
    #[cfg(feature = "commands")]
    fn take_unselect(&mut self) -> bool {
        self.take_unselect()
    }
    fn take_screen(&mut self) -> Option<bool> {
        self.take_screen()
    }
    fn take_motions(&mut self) -> Vec<(u32, u32)> {
        self.engine.take_awaited_motions()
    }
    fn follow_window(&mut self, facts: WindowFacts) -> Result<(), String> {
        self.follow_window(facts)
    }
    #[cfg(feature = "reader")]
    fn take_asks(&mut self) -> Vec<(u32, crate::host::asks::Ask)> {
        self.take_asks()
    }
    #[cfg(feature = "surfaces")]
    fn take_surface_messages(&mut self) -> Vec<exact_core_engine::SurfaceMessage> {
        self.engine.take_surface_messages()
    }
    #[cfg(feature = "commands")]
    fn revoke(&mut self) -> Result<(), String> {
        self.revoke_presentation()
    }
    #[cfg(feature = "commands")]
    fn report(&mut self, port: &mut windows::Port) {
        port.report(self.url(), self.engine.take_window_intents());
    }
    fn surface(&self) -> Surface<'_> {
        Surface {
            view: self.view(),
            sampling: self.sampling,
            #[cfg(all(feature = "commands", feature = "origin"))]
            collection_modal: None,
            media: self.media.as_deref(),
            nav: &self.navigation,
            engine: self.engine(),
            joins_press: true,
            presented: self.presented(),
        }
    }
    fn provider(&self) -> &impl Http {
        self.provider()
    }
    fn deliveries(&self) -> u64 {
        self.deliveries
    }
    fn stale(&self) -> bool {
        self.stale()
    }
    fn hold(&mut self) {
        self.hold_presentation()
    }
    fn present(&mut self, painted: Painted, sizes: &[ImageSize]) -> Result<(), String> {
        self.present(painted)?;
        self.size_images(sizes)
    }
    fn image_results(&mut self, results: Vec<raster::Outcome>) -> Result<(), String> {
        raster::deliver(&mut self.engine, results)?;
        self.settle()
    }
    fn settle(&mut self) -> Result<(), String> {
        self.settle()
    }
    #[cfg(feature = "transfers")]
    fn transfer(&mut self, session: &mut drag::Session, event: drag::Event) -> Result<(), String> {
        if let Some(link) = session.apply(&mut self.engine, event)? {
            self.finish_link(link.path().split_once('#').map(|(_, part)| part.to_owned()))
        } else {
            self.settle()
        }
    }
    fn advance_height(&mut self, ms: f64) -> Result<(), String> {
        self.advance_height(ms)
    }
    #[cfg(feature = "commands")]
    fn pick_files(&mut self, target: Target, wire: Option<&str>) -> Result<bool, String> {
        let delivered = self.engine.pick_files(target.node, wire)?;
        if delivered {
            self.settle()?;
        }
        Ok(delivered)
    }
    #[cfg(feature = "script-http")]
    fn picked(
        &self,
        name: &str,
        copy: &std::sync::Arc<std::fs::File>,
        bytes: std::ops::Range<u64>,
    ) {
        self.calls.picked(name, copy, bytes);
    }
    #[cfg(feature = "script-http")]
    fn revoke_files(&self) {
        self.calls.revoke_files();
    }
    fn input(&mut self, action: Action) -> Result<(), String> {
        match action {
            Action::RequestClose => self.request_desktop_close(),
            Action::Key(_, focus, key, answer) => {
                let node = focus.map(|(node, _)| node);
                let secure = node
                    .and_then(|id| self.companion().node(id))
                    .is_some_and(|m| m.secure);
                let prevented = !secure
                    && self.dispatch_key(node, &key.name, key.held, key.repeat, key.locks)?;
                let _ = answer.send(prevented);
                Ok(())
            }
            #[cfg(feature = "activities")]
            Action::Activity(event) => {
                if let Some(service) = self.activities.as_mut() {
                    service.event(event, &mut self.engine)?;
                }
                self.settle()
            }
            #[cfg(feature = "reader")]
            Action::Measured(value) => self.size_document(*value),
            #[cfg(feature = "reader")]
            Action::Message(value) => {
                value.apply(&mut self.engine)?;
                self.settle()
            }
            #[cfg(feature = "surfaces")]
            Action::Drawn(event) => {
                event.apply(&mut self.engine)?;
                self.settle()
            }
            #[cfg(feature = "commands")]
            Action::Active(focused) => {
                if self.engine.set_window_focus(focused) != exact_engine_api::Verdict::Accepted {
                    return Err("Unable to update the window focus".into());
                }
                self.settle()
            }
            #[cfg(feature = "tray")]
            Action::Status(_, node, generation) => self.press_placed(node, generation),
            #[cfg(feature = "tray")]
            Action::Kept(kept, restores) => self.follow_kept(!kept, kept, restores),
            #[cfg(feature = "notifications")]
            Action::Reminder(url) => {
                reminders::open(&mut self.engine, &url);
                self.finish_link(url.split_once('#').map(|(_, part)| part.to_owned()))
            }
            #[cfg(feature = "commands")]
            Action::Open(_, url) => {
                use exact_engine_api::Engine;
                self.engine.open(&url).map_err(|e| format!("{e:?}"))?;
                self.settle()
            }
            #[cfg(all(feature = "providers", exact_native))]
            Action::Child(t, mut message) => {
                use exact_engine_api::{Engine, Event};
                let target =
                    exact_scene::Target::new(self.snapshot().header.revision, t.node, t.generation);
                self.engine.post(Event::Native {
                    target,
                    kind: exact_scene::NativeEvent::Message,
                    request: 0,
                    value: std::mem::take(&mut message.value),
                });
                self.settle()
            }
            Action::Size(w, h) => self.resize(worker::dimensions(w, h)?),
            Action::Scroll(t, position) => self.report_scroll(t.node, position),
            Action::Hint(opener) => {
                self.show_hint(opener.map(|t| t.node));
                Ok(())
            }
            Action::Jump(j) => {
                let Some(key) = j.key else { return Ok(()) };
                let target = self.press_after_scroll(
                    j.owner.node,
                    j.owner.generation,
                    j.positions,
                    j.index,
                    &key,
                )?;
                let _ = j.completion.set(target.map(|(node, generation)| Target {
                    visit: j.owner.visit,
                    node,
                    generation,
                }));
                Ok(())
            }
            Action::Height(_, e) => {
                let input = if e.deliveries == self.deliveries {
                    e.input
                } else {
                    crate::host::height::Input::Cancel
                };
                self.height_input(&e.binding, e.sequence, input)
            }
            Action::Gesture(t, _, kind) => self.gesture(t.node, t.generation, kind),
            Action::Hover(t, entered) => self.hover(t.node, entered),
            Action::Intersect(t, seen) => {
                (self.engine).terminal_intersect(t.node, seen.inside, seen.ratio)?;
                self.settle()
            }
            Action::Moved(ended) => {
                use exact_engine_api::Engine;
                self.engine.post(ended.event());
                self.settle()
            }
            Action::Resize(t) => {
                self.engine.terminal_resize(t.node)?;
                self.settle()
            }
            Action::Back(_) => self.key(Key::Back).map(|_| ()),
            Action::Dismiss(_, _, depth) => {
                self.dismiss_menu(depth);
                Ok(())
            }
            #[cfg(feature = "context-menus")]
            Action::Context(t, anchor, text) => {
                let free = self.ask_context(t.node, anchor)?;
                if let Some(text) = text {
                    let _ = text.send(free);
                }
                Ok(())
            }
            Action::Click(t, release) | Action::Menu(t, _, Some(release)) => {
                self.press_with(t.node, release.press(t.node))
            }
            Action::Press(t) | Action::Menu(t, _, None) => self.press(t.node),
            #[cfg(feature = "commands")]
            Action::Check(t, release) => {
                // Settle once so the display never sees the edit without its press.
                self.engine
                    .edit_control(t.node, exact_core_engine::forms::ControlEdit::Toggle)?;
                if self.live_generation(t.node) != Some(t.generation) {
                    return self.settle();
                }
                match release {
                    Some(r) => self.press_with(t.node, r.press(t.node)),
                    None => self.press(t.node),
                }
            }
            #[cfg(feature = "commands")]
            Action::Control(t, edit) => {
                self.engine.edit_control(t.node, edit)?;
                self.settle()
            }
            #[cfg(feature = "commands")]
            Action::Contact(t, contact) => {
                self.engine.contact(t.node, &contact)?;
                self.settle()
            }
            #[cfg(feature = "commands")]
            Action::Select(t, selection) => {
                self.engine.select_text(t.node, &selection)?;
                self.settle()
            }
            #[cfg(feature = "commands")]
            Action::Pick(t, _, text) => {
                use exact_engine_api::Engine;
                self.engine
                    .post(exact_engine_api::Event::Text { node: t.node, text });
                self.settle()
            }
            #[cfg(feature = "commands")]
            Action::Choose(t, _, choice) => {
                self.engine.choose(t.node, &choice)?;
                self.settle()
            }
            #[cfg(feature = "commands")]
            Action::Selected(ticket, outcome) => {
                self.engine.terminal_selected(ticket, &outcome);
                self.settle()
            }
            #[cfg(feature = "commands")]
            Action::Formats(t, selection) => {
                self.engine.terminal_select(t.node, &selection)?;
                self.settle()
            }
            Action::Submit(t, _) => self.submit(t.node),
            Action::Editor(t, serial, entered, other) => self.editor_focus(
                crate::host::Editor {
                    node: t.node,
                    generation: t.generation,
                    serial,
                },
                entered,
                other,
            ),
            Action::Edit(t, _, text) => self.enter(t.node, text),
            _ => unreachable!(),
        }
    }
    fn blur(&mut self) -> Option<crate::host::Editor> {
        self.take_native_blur()
    }
    #[cfg(feature = "providers")]
    fn view_commands(&mut self) -> Vec<crate::providers::ViewCommand> {
        std::mem::take(&mut self.view_commands)
    }
    fn aim(&mut self) -> Vec<(u32, crate::host::Aimed)> {
        self.take_native_aim()
    }
    fn deadline(&mut self) -> Option<f64> {
        let due = self.deadline();
        #[cfg(feature = "activities")]
        let due = activity::next_deadline(self.activities.as_deref_mut(), due);
        #[cfg(feature = "wall-clock")]
        if let Some(clock) = &self.wall {
            return clock.poll.deadline(due);
        }
        due
    }
    fn wake(&mut self, now: f64) -> Result<(), String> {
        #[cfg(feature = "wall-clock")]
        if let Some(clock) = &mut self.wall {
            if clock.refresh(now, &mut self.engine)? {
                self.settle()?;
            }
        }
        #[cfg(feature = "activities")]
        if let Some(service) = self.activities.as_mut() {
            service.advance(now)?;
            self.settle()?;
        }
        self.wake(now)
    }
}
