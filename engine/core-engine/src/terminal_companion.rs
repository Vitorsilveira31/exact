//! Revision-stamped companion metadata for `host/terminal` (LLP 1211 D3).
//!
//! Captured atomically alongside `take_revision()` and linked only when a host calls
//! [`CoreEngine::take_revision_with_terminal`], leaving `scene/tables/scene.json`
//! untouched and costing zero bytes in mobile and web builds (P9, P12).

use super::*;
use alloc::borrow::Cow;
use alloc::sync::Arc;
use exact_core::scene_delta::columns::Value as Column;
pub use exact_core_plan::terminal_surface::Sample as TerminalSurfaceSample;
use exact_core_plan::BindingKey;
use exact_engine_api::FieldAction;
use exact_schema::{AxisOffer, OverflowWrap, TextMeasureRequest, WhiteSpace};

mod details;
mod facts;
pub use facts::*;

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    pub fn bubbles_presses(&self) -> bool {
        self.admitted.links().windows_events()
    }

    /// Construct a `CoreEngine` configured for a terminal plan using
    /// `exact_core_link::terminal()` (`StyleColumn::Terminal` + cell-quantized layout).
    pub fn open_terminal(
        plan: Plan,
        id: u64,
        platform: Box<dyn exact_scene::text::StyledPlatform>,
        viewport: Viewport,
        links: Links,
    ) -> Result<Self, String> {
        Self::product(
            plan,
            id,
            HostInputs {
                viewport,
                platform,
                column: exact_core_plan::StyleColumn::Terminal,
            },
            links,
        )
    }

    /// Bind a fixed population to the numbers issued to its mounted slots.
    pub fn project_positions(&mut self) -> Option<()> {
        self.session
            .as_mut()?
            .project_positions(|slot| self.view.numbers.held(slot))
    }

    pub fn presentation_offsets(&self) -> Option<(u64, &[(u32, i16, i16)])> {
        self.session.as_ref()?.presentation_offsets()
    }

    /// Dialog IDs currently opened via `showModal(...)`.
    pub fn open_modals(&self) -> Vec<String> {
        self.session
            .as_ref()
            .and_then(|s| s.open_modals())
            .map(<[String]>::to_vec)
            .unwrap_or_default()
    }

    /// Update the synchronous `exactSurface("terminal")` resource sample without triggering
    /// a layout resize (LLP 1211 D6).
    pub fn update_terminal_surface(
        &mut self,
        sample: TerminalSurfaceSample,
    ) -> Result<bool, String> {
        let Some(session) = self.session.as_mut() else {
            return Ok(false);
        };
        let changed = session
            .update_terminal_surface(sample)
            .map_err(|e| format!("terminal surface update failed: {e:?}"))?;
        if changed {
            self.publish_turn(false);
        }
        Ok(changed)
    }

    /// Take the next pending scene revision paired atomically with its revision-stamped
    /// [`TerminalCompanion`] metadata (LLP 1211 D3).
    pub fn take_revision_with_terminal(
        &mut self,
        previous: Option<&TerminalCompanion>,
    ) -> Result<Option<(Revision, TerminalCompanion)>, String> {
        self.take_companion::<false>(previous)
    }

    /// The direct mount takes these roots alongside a display revision.
    #[cfg(any(
        target_os = "linux",
        target_os = "windows",
        all(target_os = "macos", not(exact_host_appkit))
    ))]
    pub fn inactive_panes(&self) -> Option<impl Iterator<Item = u32> + '_> {
        (ROUTES && !self.plan.route_splits.is_empty()).then(|| {
            let panes = self.session.iter().flat_map(Session::inactive_panes);
            panes.filter_map(|id| self.view.numbers.held(id))
        })
    }

    /// The pixel painter reads plain, passive boxes directly from the scene.
    /// Their missing companion entry means opaque, with no extra properties.
    pub fn take_revision_with_display(
        &mut self,
        previous: Option<&TerminalCompanion>,
    ) -> Result<Option<(Revision, TerminalCompanion)>, String> {
        self.take_companion::<true>(previous)
    }

    fn take_companion<const SPARSE: bool>(
        &mut self,
        previous: Option<&TerminalCompanion>,
    ) -> Result<Option<(Revision, TerminalCompanion)>, String> {
        // The first publication selects the presenter for this scene. Both
        // companion hosts resolve menu targets and track open modals themselves.
        #[cfg(exact_native)]
        if self.view.last.is_none() {
            self.view.sites.dialogs = false;
        }
        let mut walked = false;
        let rev = match self.take_revision_observing_edits(|_| walked = true)? {
            Some(rev) => rev,
            None if walked
                && previous.is_some_and(|p| self.has_terminal_metadata_change::<SPARSE>(p)) =>
            {
                self.metadata_revision()?
            }
            None => return Ok(None),
        };
        let companion = self.extract_terminal_companion::<SPARSE>(rev.header.revision);
        Ok(Some((rev, companion)))
    }

    #[cfg(feature = "desktop-audio")]
    fn track(&self, node: u32, row: &TextNode) -> Option<AudioTrack> {
        let props = row.properties.carried()?;
        Some(AudioTrack {
            node,
            generation: self.slot_generation(row.id)?,
            source: carried_str(row, PropId::Src).unwrap_or_default(),
            paused: !matches!(props.get(PropId::Paused as u16), Some(Column::Bool(false))),
        })
    }

    /// What the plan says of a dialog, or of a part of one: its `closedby` rule
    /// and which part of an alert it is.
    #[cfg(feature = "dialog-facts")]
    pub fn dialog_facts(&self, node: u32, generation: u32) -> [Option<String>; 2] {
        let row = self.shown_row(node, generation);
        [PropId::Closedby, PropId::AlertPart].map(|id| carried_str(row.as_ref()?, id))
    }

    /// The marks that a grouped list puts on a row and on its title, zero for another node.
    #[cfg(feature = "row-lines")]
    pub fn grouped_edges(&self, node: u32) -> u32 {
        let edges = || {
            let (session, slot) = self.mounted_node(node)?;
            let (_, site) = self.view.sites.site(session.core(), slot)?;
            if site.declaration == exact_core_plan::lists::VIEW {
                return None;
            }
            let declaration = self.plan.node(exact_plan::NodesId(site.declaration));
            let edges = exact_core_plan::presentation::row_edges(&self.plan, &declaration)?;
            let style = session.core().computed_style(slot);
            Some(crate::publication::helpers::grouped_edges(
                edges,
                style.as_deref(),
            ))
        };
        edges().unwrap_or(0)
    }

    pub(super) fn shown_row(&self, node: u32, generation: u32) -> Option<TextNode> {
        let (session, slot) = self.shown_node(node, generation)?;
        session.reader().get(slot)
    }

    /// The presenter must also reject callbacks from a superseded load of the same source.
    #[cfg(feature = "desktop-audio")]
    pub fn audio_event(&mut self, track: &AudioTrack, event: AudioEvent) -> Result<(), String> {
        let Some(row) = self.shown_row(track.node, track.generation) else {
            return Ok(());
        };
        let media = self
            .session
            .as_ref()
            .and_then(|session| self.view.sites.site(session.core(), row.id));
        if !matches!(media, Some((exact_scene::Kind::Video, _)))
            || carried_str(&row, PropId::Src).as_deref().unwrap_or("") != track.source
        {
            return Ok(());
        }
        match event {
            AudioEvent::RateChanged(rate) => {
                self.companion_event(track.node, EventKind::Ratechange, Some(Value::Number(rate)))
            }
            AudioEvent::RateRefused => self.companion_event(
                track.node,
                EventKind::Error,
                Some(Value::str("playbackRate")),
            ),
            AudioEvent::Ended => self.companion_event(track.node, EventKind::Ended, None),
            AudioEvent::Error => {
                self.companion_event(track.node, EventKind::Error, Some(Value::str("error")))
            }
            AudioEvent::TimeUpdate(s) | AudioEvent::DurationChange(s) => {
                let kind = match event {
                    AudioEvent::TimeUpdate(_) if s >= 0.0 => EventKind::Timeupdate,
                    AudioEvent::DurationChange(_) if s > 0.0 => EventKind::Durationchange,
                    _ => return Ok(()),
                };
                if !s.is_finite() {
                    return Ok(());
                }
                self.companion_event(track.node, kind, Some(Value::Number(s)))
            }
        }
    }

    #[cfg(any(windows, test))]
    fn caption_facts(
        &self,
        core: &exact_core::CoreSession,
        row: &TextNode,
        kind: exact_scene::Kind,
        style: &exact_core::style_ir::ComputedStyle,
    ) -> CaptionFacts {
        use exact_scene::Kind;
        let facts = CaptionFacts::read(kind, style);
        if kind == Kind::Text && facts != CaptionFacts::default() {
            let parent = row.layout.and_then(|l| l.parent);
            let mut ancestors =
                core::iter::successors(parent, |&id| core.layout_output(id)?.parent);
            if !ancestors.any(|id| {
                self.view
                    .sites
                    .site(core, id)
                    .is_some_and(|(k, _)| k == Kind::Button)
            }) {
                return CaptionFacts::default();
            }
        }
        facts
    }

    fn has_terminal_metadata_change<const SPARSE: bool>(
        &self,
        previous: &TerminalCompanion,
    ) -> bool {
        let Some(session) = self.session.as_ref() else {
            return false;
        };
        let reader = session.style_reader();
        let Some(updates) = reader
            .pending_updates()
            .or_else(|| reader.pending_change().map(|c| c.updated))
        else {
            return false;
        };
        let plain = TerminalNodeMeta::plain();
        for row in &updates {
            let Some(node_num) = self.view.numbers.held(row.id) else {
                continue;
            };
            let prev = match previous.node(node_num) {
                Some(meta) => meta,
                None if SPARSE => &plain,
                None => continue,
            };
            #[cfg(feature = "desktop-audio")]
            if let Some(old) = previous.audio.get(&node_num) {
                if self.track(node_num, row).as_ref() != Some(old)
                    || audio_volume(row) != previous.audio_volume.get(&node_num).copied()
                    || audio_rate(row) != previous.audio_rate.get(&node_num).copied()
                {
                    return true;
                }
            }
            if carried_int(row, PropId::TabIndex) != prev.tab_index
                || carried_bool(row, PropId::RetainFocus) != prev.retain_focus
                || carried_str(row, PropId::Dataset) != prev.dataset
                || menu_action(row).as_ref().map(|(t, h)| (t, *h))
                    != prev.popover.as_deref().map(|p| (&p.target, p.hide))
                || string(row, StringProperty::Id) != prev.id
            {
                return true;
            }
            let Some((kind, site)) = self.view.sites.site(session.core(), row.id) else {
                continue;
            };
            let frame = reader.host_frame(row);
            let paint = reader.paint(site.declaration, row, [frame[2], frame[3]]);
            let declaration = (&*self.plan, site.declaration);
            if self.view.moves
                && (crate::terminal_motion::own_ink(session, row.id, declaration) != prev.own_ink
                    || crate::terminal_motion::read(session, row.id, declaration, paint.as_ref())
                        != prev.motion)
            {
                return true;
            }
            let control = self.view.sites.control(site);
            let colour = paint.as_ref().and_then(|p| p.placeholder);
            if preferences(row, control, colour) != prev.preferences
                || carried::markdown_in(row.properties.carried().as_deref()) != prev.markup_markdown
                || navigation(row) != prev.navigation
                || widget(row) != prev.widget
                || carried_str(row, PropId::HeadTitle) != prev.head_title
                || carried_str(row, PropId::AccessibilityKeyShortcuts) != prev.aria_keyshortcuts
                // Advisory titles are read on demand by command presenters.
                || carried_str(row, PropId::Title).is_some()
                || carried_str(row, PropId::AccessibilityLive) != prev.live
                || carried_str(row, PropId::AccessibilityControls) != prev.controls
                || href(row) != prev.href
                || string(row, StringProperty::ImageSource)
                    != prev.image_source
                || paint.as_ref().map_or(0, |p| p.object_fit) != prev.object_fit
                || carried_str(row, PropId::BackgroundMaterial) != prev.background_material
                || paint.as_ref().and_then(|p| p.glass_tint) != prev.glass_tint
                || tint(row, paint.as_ref(), prev.image_source.as_deref())
                    != (prev.tint, prev.tint_role)
                || paint.as_ref().and_then(|p| p.colour_scope()) != previous.colour_scope(node_num)
                || reader.reader_extended(row.id).and_then(|e| e.content_insets()) != previous.insets.get(&node_num).copied()
                || carried_bool(row, PropId::Destructive) != prev.destructive
                || button_style(row) != prev.button_style
            {
                return true;
            }
            let mut opacity = 1.0;
            if let Some(style) = reader.computed_style(row.id) {
                #[cfg(any(windows, test))]
                if self.caption_facts(session.core(), row, kind, &style)
                    != previous.caption(node_num)
                {
                    return true;
                }
                opacity = style.opacity();
                let mut next = TerminalNodeMeta::default();
                let typed = kind == exact_scene::Kind::Field || prev.paragraph.is_some();
                presentation::<SPARSE>(session.core(), row, &style, typed, &mut next);
                // Other emphasis or another address can leave the words as they are.
                #[cfg(feature = "markdown-pieces")]
                if (previous.markdown.get(&node_num))
                    .is_some_and(|shown| *shown != MarkdownText::new(row, &style))
                {
                    return true;
                }
                if next.paragraph != prev.paragraph
                    || next.snap != prev.snap
                    || next.sticky != prev.sticky
                    || next.pointer_ignored != prev.pointer_ignored
                    || next.font_slant != prev.font_slant
                    || next.text_decoration_line != prev.text_decoration_line
                    || next.white_space != prev.white_space
                    || next.text_overflow != prev.text_overflow
                {
                    return true;
                }
            }
            let next = paint.as_ref().and_then(|p| p.opacity).unwrap_or(opacity);
            if next.to_bits() != prev.opacity.to_bits() {
                return true;
            }
            #[cfg(not(any(target_os = "ios", target_os = "android", exact_no_scene_colours)))]
            {
                let (sites, core) = (&self.view.sites, session.core());
                let held = sites.held_looks(core, row, site, paint.as_ref(), next);
                if held.as_ref() != prev.held.as_deref() {
                    return true;
                }
            }
        }
        false
    }

    /// Drain host commands emitted by committed actions (`close`, `openURL`,
    /// `scrollIntoView`, `scrollBy`, `focus`, `blur`, `setScheme`, `showModal`).
    pub fn drain_terminal_commands(&mut self) -> Vec<(String, Vec<Value>)> {
        let mut out = Vec::new();
        if const { SELECT & exact_core_plan::HOST_COMMANDS != 0 } {
            use crate::HostCommand::*;

            // A timer or an answer leaves its commands in the session. One can use the last press.
            #[cfg(exact_show_picker)]
            if self.window.picker.is_some() {
                self.collect_host_commands(None);
            }
            let text = |s: &str| alloc::vec![Value::str(s)];
            for cmd in core::mem::take(&mut self.window.pending_host_commands) {
                let (name, args) = match cmd {
                    #[cfg(exact_mac_text_export)]
                    TextExport(..) => continue,
                    // It resolves against the next scene, for `take_host_commands`.
                    #[cfg(exact_show_picker)]
                    ShowPicker { .. } => {
                        self.window.pending_host_commands.push(cmd);
                        continue;
                    }
                    #[cfg(not(any(exact_show_picker, exact_core_product)))]
                    ShowPicker { .. } => continue,
                    #[cfg(all(exact_native, any(exact_android_frames, exact_document_commands)))]
                    Frame(..) => continue,
                    #[cfg(any(not(exact_core_product), exact_audio_reports, exact_media_seek))]
                    SeekMedia(..) => continue,
                    #[cfg(exact_canvas_capture)]
                    CaptureCanvas(..) => continue,
                    #[cfg(exact_show_file)]
                    ShowFile(_) => continue,
                    #[cfg(exact_motion_transaction)]
                    StillTransitions => continue,
                    // It resolves against the revision that starts the motion.
                    #[cfg(exact_motion_results)]
                    AwaitMotion(..) => {
                        self.window.pending_host_commands.push(cmd);
                        continue;
                    }
                    #[cfg(any(not(exact_core_product), exact_video_picture))]
                    FloatVideo(_) => continue,
                    #[cfg(any(not(exact_core_product), exact_reveal_results))]
                    RevealTicket(..) => continue,
                    #[cfg(any(not(exact_core_product), exact_text_ranges))]
                    CommitRange(_) => continue,
                    #[cfg(any(not(exact_core_product), exact_share_results))]
                    ShareTicket(_) => continue,
                    // The terminal collects its own scroll commands.
                    Share(_)
                    | SetPageZoom(_)
                    | RevealInsets(..)
                    | TextRange(..)
                    | RemoveAllRanges
                    | FlashScrollIndicators(_)
                    | ScrollBy(..)
                    | Reveal(..) => continue,
                    FocusWindow => ("focus", Vec::new()),
                    HideWindow => ("hideWindow", Vec::new()),
                    CloseWindow => ("close", Vec::new()),
                    Fullscreen(true) => ("requestFullscreen", Vec::new()),
                    Fullscreen(false) => ("exitFullscreen", Vec::new()),
                    SetWindowOpacity(bits) => {
                        let value = Value::Number(f32::from_bits(bits).into());
                        ("setWindowOpacity", alloc::vec![value])
                    }
                    Focus(field) => ("focus", text(&field.id)),
                    ReplaceText(..) | Format(..) => {
                        unreachable!("text edits are only drained on Apple hosts")
                    }
                    SelectText(id) => ("selectText", text(&id)),
                    Blur => ("blur", Vec::new()),
                    #[cfg(any(exact_modal_blur, not(exact_core_product)))]
                    BlurBeforeModal(_) => ("blur", Vec::new()),
                    #[cfg(exact_field_commands)]
                    BlurField(id) => ("blur", text(&id)),
                    #[cfg(any(not(exact_core_product), exact_url_results))]
                    UrlResult { .. } => continue,
                    #[cfg(any(not(exact_core_product), exact_restart_session))]
                    RestartSession(_) => unreachable!("only a standalone Apple window restarts"),
                    OpenUrl(url) => ("openURL", text(&url)),
                    SetScheme(scheme) => {
                        let name = match scheme {
                            1 => "light",
                            2 => "dark",
                            _ => "system",
                        };
                        ("setScheme", text(name))
                    }
                };
                out.push((name.into(), args));
            }
        }
        if let Some(s) = self.session.as_mut() {
            #[cfg(exact_motion_results)]
            for (_, args) in s.drain_matching_commands(|c| c.starts_with(exact_plan::MOTION_THEN)) {
                let pending = &mut self.window.pending_host_commands;
                pending.extend(crate::HostCommand::await_motion(&args));
            }
            out.extend(s.drain_commands());
        }
        out
    }

    /// Dispatch a keyboard chord to `node` (bubbling through ancestors up to `modal_node`
    /// when a modal dialog is active). Returns `Ok(true)` only when a bound `key` handler
    /// actually mutated state, enqueued a host command, or changed open modals — so an
    /// unhandled chord falls through cleanly to host `Ctrl-C`, `Tab`, and `Escape`.
    pub fn dispatch_terminal_key(
        &mut self,
        node: Option<u32>,
        modal_node: Option<u32>,
        chord: &str,
    ) -> Result<bool, String> {
        self.dispatch_display_key(node, modal_node, chord, None, 0)
    }

    /// Desktop input has a key name, separate Shift, Control, Alt and Meta
    /// states, and a repeat flag. A terminal supplies one encoded chord. `locks` has the bits
    /// `CAPS_LOCK` and `NUM_LOCK`.
    ///
    /// The key goes from the focused element out, as on macOS (`dispatch_routed_key`).
    pub fn dispatch_display_key(
        &mut self,
        node: Option<u32>,
        modal_node: Option<u32>,
        key: &str,
        stroke: Option<([bool; 4], bool)>,
        locks: u8,
    ) -> Result<bool, String> {
        let Some(session) = self.session.as_ref() else {
            return Ok(false);
        };
        let reader = session.reader();
        let resolve = |n| self.view.numbers.resolve(&reader, n);
        let modal = modal_node.and_then(resolve);
        let handler = |slot| Some((slot, session.handler(slot, EventKind::Key)?));
        let target = node.and_then(resolve);
        let mut route = Vec::new();
        if let Some(id) = target {
            let dialog = reader.ancestor(id, |slot| {
                route.extend(handler(slot).filter(|_| !self.view.slot_disabled(&reader, slot)));
                Some(slot) == modal
            });
            // The focus can still be in the page when a dialog opens over it.
            if modal.is_some() && dialog.is_none() {
                route.clear();
            }
        }
        // A modal bounds the search and takes keys when it has no focused child.
        if route.is_empty() {
            let mut roots = self.view.sites.roots.iter().copied();
            let outermost = match modal {
                Some(id) => handler(id),
                None => roots.find_map(handler),
            };
            route.extend(outermost.filter(|&(slot, _)| self.takes_event(&reader, slot)));
        }
        if route.is_empty() {
            return Ok(false);
        }
        if route.len() > 1 {
            #[cfg(any(not(exact_core_product), exact_host_appkit, exact_key_routes))]
            let passes = exact_core_plan::bubbling_keys(&self.plan);
            #[cfg(not(any(not(exact_core_product), exact_host_appkit, exact_key_routes)))]
            let passes = alloc::collections::BTreeSet::<exact_plan::ActionsId>::new();
            let last = route
                .iter()
                .position(|(_, action)| !passes.contains(action));
            route.truncate(last.map_or(route.len(), |at| at + 1));
        }
        // The answer to an earlier key says nothing about this one.
        let session = self.session.as_mut().expect("a session delivers the key");
        session.drain_named_commands("preventDefault");
        let cmds_before = session.commands().len();
        let font_before = session.root_font_preference();
        let modals_before = session.open_modals().map(<[String]>::to_vec);
        let work_before = session.queued_terminal_work_count();
        let mut changed = Vec::new();
        for (at, (slot, _)) in route.into_iter().enumerate() {
            if at > 0 && !self.event_goes_on(target, slot, modals_before.as_deref()) {
                break;
            }
            let session = self.session.as_mut().expect("a session delivers the key");
            let facts = session.key_facts(target, locks);
            let turn = session
                .dispatch_terminal_key(slot, key, || {
                    let record = match stroke {
                        Some((held, repeat)) => {
                            crate::carried::keyboard_record(key, held, ("", repeat, false))
                        }
                        None => crate::carried::keyboard_event(key, None).1,
                    };
                    exact_core_plan::with_facts(record, facts)
                })
                .map_err(|e| format!("key dispatch failed: {e:?}"))?;
            changed.extend(turn);
        }
        let session = self.session.as_ref().expect("a session delivered the key");
        let acted = !changed.is_empty()
            || session.root_font_preference() != font_before
            || session.commands().len() > cmds_before
            || session.open_modals().map(<[String]>::to_vec) != modals_before
            || session.queued_terminal_work_count() > work_before;
        if acted {
            self.after_companion_event(&changed);
        }
        Ok(acted)
    }

    /// Whether an event reaches `next` after an action heard it. An action that calls
    /// `stopPropagation()`, opens or closes a dialog, or removes the target ends it.
    pub(super) fn event_goes_on(
        &self,
        target: Option<SlotId>,
        next: SlotId,
        modals: Option<&[String]>,
    ) -> bool {
        let Some(session) = self.session.as_ref() else {
            return false;
        };
        #[cfg(any(not(exact_core_product), exact_host_appkit, exact_key_routes))]
        if session.stopped_key() {
            return false;
        }
        let reader = session.reader();
        let takes = |id| reader.get(id).is_some() && self.takes_event(&reader, id);
        session.open_modals() == modals && takes(next) && target.is_none_or(takes)
    }

    pub(super) fn takes_event(
        &self,
        reader: &exact_core::scene_delta::ReaderProjection,
        id: SlotId,
    ) -> bool {
        !self.view.slot_disabled(reader, id) && !self.slot_inert(reader, id)
    }

    /// Programmatically close an open modal `id` without firing `EventKind::Cancel`.
    pub fn close_terminal_modal_silently(&mut self, modal_id: &str) -> bool {
        let session = self.session.as_mut();
        let closed = session.is_some_and(|s| s.close_modal(modal_id));
        if closed {
            self.view.status.changed(false);
        }
        closed
    }

    /// The Linux host sends Cancel before dismissing and Close only after a transition.
    pub fn terminal_dialog_event(&mut self, node: u32, cancel: bool) -> Result<(), String> {
        use EventKind::{Cancel, Close};
        self.companion_event(node, if cancel { Cancel } else { Close }, None)
    }

    pub fn terminal_handles_field(&self, node: u32, action: &FieldAction) -> bool {
        use EventKind::{Blur, Focus};
        let Some((session, id)) = self.mounted_node(node) else {
            return false;
        };
        let kind = crate::input::field_kind(action);
        let direct = session.handler(id, kind).is_some();
        if direct || !self.view.sites.focus_bubbles || !matches!(kind, Focus | Blur) {
            return direct;
        }
        let (_, bubble) = submit::focus_events(kind == Focus);
        let listens = |slot| session.handler(slot, bubble).is_some();
        session.reader().ancestor(id, listens).is_some()
    }

    /// Report the formats at the selection of a Markdown field.
    #[cfg(feature = "contact-input")]
    pub fn terminal_select(
        &mut self,
        node: u32,
        selection: &exact_engine_api::MarkdownSelection,
    ) -> Result<(), String> {
        if (self.mounted_node(node)).is_some_and(|(_, id)| self.locked_field(id)) {
            return Ok(());
        }
        let record = crate::input::markdown_selection(selection);
        self.companion_dispatch(node, EventKind::Select, None, &[record])
    }

    pub fn terminal_submit(&mut self, node: u32) -> Result<(), String> {
        self.companion_event(node, EventKind::Submit, None)
    }

    /// Read command properties on demand for presenters without native side
    /// tables. Resolve aliases before choosing the first enabled owner.
    pub fn desktop_commands<K: Clone + Ord>(
        &self,
        scene: &exact_scene::Snapshot,
        eligible: impl Fn(u32) -> bool,
        normalize: impl Fn(&str) -> Option<K>,
    ) -> Vec<DesktopCommand<K>> {
        use exact_scene::{flag, state, Authored};
        let Some(session) = self.session.as_ref() else {
            return Vec::new();
        };
        let reader = session.reader();
        let mut claimed = alloc::collections::BTreeSet::new();
        // `eligible` judges inertness, because only the host's companion knows the open dialogs.
        scene
            .all_reading_order()
            .into_iter()
            .filter_map(|node| {
                let slot = self.view.numbers.resolve(&reader, node)?;
                let row = reader.get(slot)?;
                let placement = carried_str(&row, PropId::MenuPlacement);
                let shortcuts = carried_str(&row, PropId::AccessibilityKeyShortcuts);
                let help = carried_str(&row, PropId::Title);
                let command = placement.is_some() || shortcuts.is_some() || help.is_some();
                if !command || scene.navigation_covered(node) || !eligible(node) {
                    return None;
                }
                let item = scene.item(node)?.node;
                let flags = scene.row::<Authored>(node).map_or(0, |(a, _)| a.state);
                let enabled = item.flags & flag::DISABLED == 0;
                let keys = shortcuts
                    .as_deref()
                    .filter(|_| enabled)
                    .unwrap_or_default()
                    .split_ascii_whitespace()
                    .filter_map(&normalize)
                    .filter(|key| claimed.insert(key.clone()))
                    .collect();
                Some(DesktopCommand {
                    node,
                    generation: item.generation,
                    placement: placement.unwrap_or_default(),
                    help: help.unwrap_or_default(),
                    title: scene.name(node).unwrap_or_default(),
                    enabled,
                    checked: flags & (state::CHECKED | state::PRESSED | state::SELECTED) != 0,
                    keys,
                })
            })
            .collect()
    }

    /// The authored padding of a mounted node, from its top edge clockwise.
    /// Percentages count as none.
    pub fn terminal_padding(&self, node: u32) -> Option<[f32; 4]> {
        let (session, slot) = self.mounted_node(node)?;
        let reader = session.style_reader();
        let style = reader.computed_style(slot)?;
        let layout = session.core().layout_driver();
        Some(crate::carried::padding(&style, layout, slot).map(Option::unwrap_or_default))
    }

    /// Resolve one current scene node through its compiled declaration.
    pub fn terminal_region(
        &self,
        node: u32,
        sites: &[exact_core_plan::remote::Site],
    ) -> Option<(usize, exact_core_plan::remote::Content<'_>)> {
        let (session, slot) = self.mounted_node(node)?;
        exact_core_plan::remote::mounted(session, slot, sites)
    }

    pub fn terminal_reorders(&self) -> Vec<ReorderPart> {
        let Some(session) = self.session.as_ref() else {
            return Vec::new();
        };
        let mut out = Vec::new();
        reorder::collect_reorder(
            &session.style_reader(),
            &session.reader(),
            &self.view.numbers,
            |slot| {
                self.view
                    .sites
                    .site(session.core(), slot)
                    .map(|(_, site)| site)
            },
            |part, _| out.push(part),
        );
        out
    }

    pub fn terminal_reorder(
        &mut self,
        node: u32,
        generation: u32,
        payload: &str,
    ) -> Result<(), String> {
        let Some((target, args)) = exact_scene::parse_reorder_drop_payload(payload)
            .and_then(|p| self.prepare_drop(node, generation, p))
        else {
            return Ok(());
        };
        self.companion_dispatch_at(target, EventKind::Reorderdrop, None, &args)
    }

    pub fn terminal_gesture(
        &mut self,
        node: u32,
        event: EventKind,
        args: &[Value],
    ) -> Result<(), String> {
        use EventKind::*;
        match (event, args) {
            (Swipeleft | Swiperight | Longpress, [])
            | (Dblclick, [Value::Record(_)])
            | (Transformrelease, [_, _, _, _, _, _])
            | (Panrelease, [_, _, Value::Record(_)])
            | (Detentrelease | Heightrelease, [_, _]) => {
                self.companion_dispatch(node, event, None, args)
            }
            _ => Err("invalid companion gesture".into()),
        }
    }

    // Text delivery already falls back to change when there is no input
    // handler. Only a field with both handlers needs a separate commit.
    pub fn terminal_needs_commit(&self, node: u32) -> bool {
        self.mounted_node(node).is_some_and(|(session, slot)| {
            session.handler(slot, EventKind::Input).is_some()
                && session.handler(slot, EventKind::Change).is_some()
        })
    }

    pub fn terminal_composition_start(&mut self, node: u32, text: &str) -> Result<(), String> {
        let Some((session, slot)) = self.mounted_node(node) else {
            return Ok(());
        };
        let kind = EventKind::Compositionstart;
        if session.handler(slot, kind).is_none() || self.locked_field(slot) {
            return Ok(());
        }
        self.companion_dispatch_at(
            slot,
            kind,
            None,
            &[Value::str(text), Value::record(vec![Value::str("")])],
        )
    }

    pub fn terminal_marked(&mut self, node: u32, text: &str) -> Result<(), String> {
        let Some((_, slot)) = self.mounted_node(node) else {
            return Ok(());
        };
        if self.edit_kind(slot) != Some(EventKind::Input) {
            return self.terminal_change(node, text);
        }
        if self.locked_field(slot) {
            return Ok(());
        }
        self.sync_geometry_frames();
        let session = self.session.as_mut().expect("mounted field");
        let changed = session
            .dispatch_marked(slot, Value::str(text), None)
            .map_err(|e| format!("marked input failed: {e:?}"))?;
        self.after_companion_event(&changed);
        Ok(())
    }

    pub fn terminal_change(&mut self, node: u32, text: &str) -> Result<(), String> {
        if (self.mounted_node(node)).is_some_and(|(_, id)| self.locked_field(id)) {
            return Ok(());
        }
        self.companion_event(node, EventKind::Change, Some(Value::str(text)))
    }

    /// `other` is the node and generation of the other element of the move.
    pub fn terminal_focus(
        &mut self,
        node: u32,
        entered: bool,
        other: Option<(u32, u32)>,
    ) -> Result<(), String> {
        let Some((_, id)) = self.mounted_node(node) else {
            return Ok(());
        };
        let route = self
            .focus_route(id, entered, self.focus_other(other, entered))
            .map_err(|e| format!("invalid focus target: {e:?}"))?;
        for (slot, event, payload) in route {
            if self.focus_listener_live(slot) {
                self.companion_dispatch_at(slot, event, payload, &[])?;
            }
        }
        Ok(())
    }

    /// For displays that admit one permanent root listener.
    pub fn dispatch_before_unload(&mut self) -> Result<bool, String> {
        let event = exact_plan::EventKind::Beforeunload;
        let Some(slot) = self.view.sites.roots.iter().copied().find(|&root| {
            self.session
                .as_ref()
                .is_some_and(|s| s.handler(root, event).is_some())
        }) else {
            return Ok(false);
        };
        self.companion_dispatch_at(slot, event, None, &[])?;
        Ok(true)
    }

    pub fn terminal_context_menu(&mut self, node: u32) -> Result<(), String> {
        self.companion_event(node, EventKind::Contextmenu, None)
    }

    pub fn terminal_hover(&mut self, node: u32, bounds: Option<[f32; 4]>) -> Result<(), String> {
        self.companion_dispatch(
            node,
            EventKind::Hover,
            None,
            &crate::input::mouse_hover(bounds),
        )
    }

    /// Report that an element entered or left its viewport.
    #[cfg(feature = "intersections")]
    pub fn terminal_intersect(
        &mut self,
        node: u32,
        inside: bool,
        ratio: f64,
    ) -> Result<(), String> {
        let entry = crate::intersections::entry(inside, ratio);
        self.companion_dispatch(node, EventKind::Intersect, None, &[entry])
    }

    /// Report the current size of an element to its `resize` action.
    #[cfg(feature = "intersections")]
    pub fn terminal_resize(&mut self, node: u32) -> Result<(), String> {
        let Some(content) = self.content_box(node) else {
            return Ok(());
        };
        let args = crate::content_box::arguments(content);
        self.companion_dispatch(node, EventKind::Resize, None, &args)
    }

    /// Send a mouse event to the element that the host chose.
    #[cfg(feature = "pointer-events")]
    pub fn terminal_pointer(
        &mut self,
        node: u32,
        event: EventKind,
        sample: PointerSample,
    ) -> Result<(), String> {
        let button = match event {
            EventKind::Pointerdown | EventKind::Pointerup | EventKind::Pointercancel => 0.,
            EventKind::Pointermove => -1.,
            _ => return Err("invalid companion pointer event".into()),
        };
        // A mouse without a pressure sensor reports 0.5 while a button is down.
        let (buttons, pressure) = if sample.pressed { (1., 0.5) } else { (0., 0.) };
        let session = self.session.as_ref().ok_or("no session")?;
        let id = self.view.numbers.resolve(&session.reader(), node);
        let facts = id.map_or_else(Vec::new, |id| {
            session.pointer_facts(|| Some(id), [0.; 2], sample.border.map(f64::from), 0)
        });
        let record = super::input::pointer_record(
            ("mouse", 1.),
            sample.border.map(f64::from),
            sample.client.map(f64::from),
            button,
            buttons,
            pressure,
            sample.modifiers,
            facts,
        );
        self.companion_dispatch(node, event, None, &[record])
    }

    /// Runs the action of a canvas for a text that its surface sent, or for why it ended.
    pub fn surface_event(
        &mut self,
        node: u32,
        generation: u32,
        ended: bool,
        text: &str,
    ) -> Result<(), String> {
        if self.surface_name(node, generation).is_none() {
            return Ok(());
        }
        let event = if ended {
            EventKind::Error
        } else {
            EventKind::Message
        };
        self.companion_event(node, event, Some(Value::str(text)))
    }

    pub(super) fn companion_event(
        &mut self,
        node: u32,
        event: EventKind,
        payload: Option<Value>,
    ) -> Result<(), String> {
        self.companion_dispatch(node, event, payload, &[])
    }

    fn companion_dispatch(
        &mut self,
        node: u32,
        event: EventKind,
        payload: Option<Value>,
        args: &[Value],
    ) -> Result<(), String> {
        let Some((session, slot)) = self.mounted_node(node) else {
            return Ok(());
        };
        if session.handler(slot, event).is_none() {
            return Ok(());
        }
        self.companion_dispatch_at(slot, event, payload, args)
    }

    fn companion_dispatch_at(
        &mut self,
        slot: exact_core::SlotId,
        event: EventKind,
        payload: Option<Value>,
        args: &[Value],
    ) -> Result<(), String> {
        self.sync_geometry_frames();
        let session = self.session.as_mut().expect("mounted target");
        let changed = if args.is_empty() {
            session.dispatch_at(slot, event, payload, None)
        } else {
            session.dispatch_at_args(slot, event, args, None)
        }
        .map_err(|e| format!("companion dispatch failed: {e:?}"))?;
        self.after_companion_event(&changed);
        Ok(())
    }

    pub(super) fn after_companion_event(&mut self, changed: &[exact_plan::SlotsId]) {
        if self.session.is_none() {
            return;
        }
        self.publish_turn(self.router_changed(changed));
        #[cfg(exact_dynamic_host)]
        self.settle_closed_dialogs(&mut Vec::new());
    }

    /// Run the `close` action of each dialog that an action closed with `close(id)`, on a
    /// host that takes no dialog commands: no platform reports the close there.
    #[cfg(exact_dynamic_host)]
    pub(super) fn settle_closed_dialogs(&mut self, writes: &mut Vec<Write>) {
        // A `close` action can open and close dialogs too. An endless chain goes on in the
        // next turn, so that the host can still draw.
        for _ in 0..64 {
            if !self.run_close_actions(writes) {
                break;
            }
        }
    }

    /// Returns whether an action had closed a dialog.
    #[cfg(exact_dynamic_host)]
    pub(super) fn run_close_actions(&mut self, writes: &mut Vec<Write>) -> bool {
        let session = self.session.as_mut();
        let closed = session.map_or_else(Vec::new, |s| s.take_closed_dialogs());
        for dialog in &closed {
            let Some(slot) = self.named_dialog(&dialog.id) else {
                continue;
            };
            let session = self.session.as_ref().expect("committed session");
            let Some(close) = session.handler_row(slot, EventKind::Close) else {
                continue;
            };
            // With `bind`, the state already holds the item of the new opening (LLP 1259.003).
            if dialog.reopened && exact_core_plan::closes_bound_dialog(&self.plan, &close) {
                continue;
            }
            let refused = self.log.refused.len();
            let verdict = self.deliver_action(slot, EventKind::Close, None, writes);
            if verdict != Verdict::Accepted {
                // As when a person closes it, the turn keeps what it wrote before.
                self.log.refused.truncate(refused);
            }
        }
        !closed.is_empty()
    }

    /// The dialog with this id, though another element can have the id too. Of several dialogs,
    /// one that nothing covers comes first.
    #[cfg(exact_dynamic_host)]
    pub(super) fn named_dialog(&self, id: &str) -> Option<exact_core::SlotId> {
        let reader = self.session.as_ref()?.reader();
        let named = |slot: &exact_core::SlotId| {
            reader.get(*slot).is_some_and(|row| {
                let name = row.properties.string(StringProperty::Id);
                name.is_some_and(|name| name == id)
                    && crate::input::controls::is_dialog(&row.properties)
            })
        };
        let covered = |slot: &exact_core::SlotId| {
            let held = self.view.numbers.held(*slot);
            let node = held.or_else(|| reader.number(*slot));
            node.is_some_and(|node| self.view.scene.snapshot().inert(node))
        };
        let dialogs = self.mounted_slots(&reader).filter(named);
        dialogs.min_by_key(covered)
    }

    /// Drain only editor requests. Dialog effects still belong to the modal presenter.
    pub fn take_editor_commands(&mut self) -> Vec<(String, crate::EditorCommand)> {
        let Some(session) = self.session.as_mut() else {
            return Vec::new();
        };
        session
            .drain_matching_commands(|name| exact_core_plan::text_method(name).is_some())
            .into_iter()
            .filter_map(|(name, args)| crate::EditorCommand::read(&name, &args))
            .collect()
    }

    /// Run the action that a `setSelectionRange` names with `then=`, once.
    #[cfg(any(not(exact_core_product), exact_reveal_results))]
    pub fn terminal_selected(&mut self, ticket: u32, outcome: &str) -> exact_engine_api::Verdict {
        self.finish_reveal(ticket.into(), outcome, &mut Vec::new())
    }

    /// Whether an action called `close()` since this was last asked.
    pub fn take_window_close(&mut self) -> bool {
        let session = self.session.as_mut();
        session.is_some_and(|s| {
            let closes = s.drain_command_overloads(|name, n| name == "close" && n == 0);
            !closes.is_empty()
        })
    }

    /// Whether an action called `removeAllRanges()` since this was last asked.
    pub fn take_selection_clear(&mut self) -> bool {
        let session = self.session.as_mut();
        session.is_some_and(|s| {
            let clears = s.drain_matching_commands(|name| name == "removeAllRanges");
            !clears.is_empty()
        })
    }

    /// Consume desktop modal effects after the presentation catches up.
    /// A close and reopen can leave the stack and scene looking unchanged.
    pub fn take_terminal_dialog_change(&mut self) -> bool {
        self.session.as_mut().is_some_and(|s| {
            !s.drain_matching_commands(|name| matches!(name, "showModal" | "close"))
                .is_empty()
        })
    }

    pub fn show_terminal_modal(&mut self, id: &str) {
        if let Some(session) = self.session.as_mut() {
            session.open_modal(id);
            self.view.status.changed(false);
        }
    }

    /// Whether `node` is mounted and not disabled after the turns that have run.
    pub fn terminal_enabled(&self, node: u32) -> bool {
        self.mounted_node(node)
            .is_some_and(|(session, slot)| !self.view.slot_disabled(&session.reader(), slot))
    }

    /// The node of the dialog with this id after the turns that have run, and whether the
    /// dialog itself is inert.
    pub fn terminal_dialog(&self, id: &str) -> Option<(u32, bool)> {
        let reader = self.session.as_ref()?.reader();
        let slot = self.mounted_slots(&reader).find(|slot| {
            reader.get(*slot).is_some_and(|row| {
                let is =
                    |name, value: &str| row.properties.string(name).is_some_and(|v| v == value);
                is(StringProperty::Id, id) && is(StringProperty::SemanticTag, "dialog")
            })
        })?;
        let node = (self.view.numbers.held(slot)).or_else(|| reader.number(slot))?;
        let inert = reader.get(slot)?.properties.flag(PropId::Inert as u16);
        Some((node, inert == Some(true)))
    }

    /// Close the open dialog `modal_id` for a person and send Close. With `cancelable`, send
    /// Cancel first, and stop if its action calls `preventDefault()`, or closes the dialog or
    /// opens it again.
    pub fn dismiss_terminal_modal(
        &mut self,
        modal_id: &str,
        dialog_node: Option<u32>,
        cancelable: bool,
    ) -> Result<bool, String> {
        if !self.open_modals().iter().any(|open| open == modal_id) {
            return Ok(false);
        }
        if let Some(node) = dialog_node.filter(|_| cancelable) {
            let prevents = |engine: &mut Self| {
                let session = engine.session.as_mut();
                session.is_some_and(|s| !s.drain_named_commands("preventDefault").is_empty())
            };
            // The answer to an earlier event says nothing about this one.
            prevents(self);
            let moves = |engine: &Self| {
                let commands = engine.session.as_ref().map_or(&[][..], |s| s.commands());
                let moves = commands.iter().filter(|(name, args)| {
                    matches!(name.as_str(), "close" | "showModal")
                        && args.first().and_then(Value::as_str) == Some(modal_id)
                });
                moves.count()
            };
            let before = moves(self);
            self.terminal_dialog_event(node, true)?;
            if prevents(self) || moves(self) != before {
                return Ok(false);
            }
        }
        let closed = self.close_terminal_modal_silently(modal_id);
        if let (true, Some(node)) = (closed, dialog_node) {
            self.terminal_dialog_event(node, false)?;
        }
        Ok(closed)
    }

    pub(super) fn extract_terminal_companion<const SPARSE: bool>(
        &self,
        revision: u64,
    ) -> TerminalCompanion {
        let mut companion = TerminalCompanion {
            revision,
            open_modals: self.open_modals(),
            ..Default::default()
        };
        let Some(session) = self.session.as_ref() else {
            return companion;
        };
        let reader = session.style_reader();
        let raw_reader = session.reader();
        let mut sheets = Vec::new();
        let mut named = Vec::new();
        let mut last = BTreeMap::<u32, Arc<TerminalNodeMeta>>::new();
        let plain = TerminalNodeMeta::plain();
        use exact_scene::Kind;
        // Items come in preorder, so a paragraph names its runs before they are read.
        let mut runs = BTreeSet::<u32>::new();
        let mut append = |item: &exact_scene::Item, row: &TextNode| {
            let node_num = item.node.node;
            let box_size = [item.node.width, item.node.height];
            let slot_id = row.id;
            let mut meta = TerminalNodeMeta::plain();
            meta.id = string(row, StringProperty::Id);
            meta.test_id = string(row, StringProperty::TestId);
            let sites = &self.view.sites;
            let mut site_info = sites.authored(slot_id);
            let repeated = site_info.is_none();
            if repeated {
                let (decl, name) = session.display_site(slot_id);
                site_info = decl.and_then(|d| sites.repeated_site(d));
                meta.test_id = meta.test_id.or_else(|| name.map(str::to_owned));
            } else if meta.test_id.is_none() {
                meta.test_id = session.role(slot_id).and_then(|r| r.1).map(str::to_owned);
            }
            meta.href = href(row);
            let carried = carried_metadata(row, &mut meta);
            if carried {
                let columns = row.properties.carried();
                let names = columns.and_then(|c| crate::anchors::names(c.as_ref()));
                meta.anchor_name = names.as_ref().is_some_and(|[name, _]| name.is_some());
                named.extend(names.map(|names| (node_num, slot_id, names)));
            }
            meta.placeholder = string(row, StringProperty::Placeholder);
            meta.value = string(row, StringProperty::Value);
            meta.image_source = string(row, StringProperty::ImageSource);
            meta.semantic_tag = string(row, StringProperty::SemanticTag);
            #[cfg(feature = "desktop-audio")]
            if matches!(site_info, Some((exact_scene::Kind::Video, _))) {
                if let Some(track) = self.track(node_num, row) {
                    if meta.semantic_tag.as_deref() != Some("audio") {
                        meta.image_source = Some(track.source.clone());
                    }
                    companion.audio.insert(node_num, track);
                    if let Some(rate) = audio_rate(row) {
                        companion.audio_rate.insert(node_num, rate);
                    }
                    if let Some(level) = audio_volume(row) {
                        companion.audio_volume.insert(node_num, level);
                    }
                }
            }
            meta.role_log = row.properties.role() == Some(exact_scene::Role::Log as u32)
                || row.properties.has_role_token("log");
            if let Some((_, site)) = site_info {
                let ctrl = self.view.sites.control(site);
                meta.secure = ctrl.is_some_and(|t| t.eq_ignore_ascii_case("password"));
                if site.declaration != exact_core_plan::lists::VIEW {
                    let declaration = self.plan.node(exact_plan::NodesId(site.declaration));
                    if carried {
                        if let Some((target, hide)) = menu_action(row) {
                            meta.popover = Some(Box::new(terminal_menus::Popover {
                                site: site.declaration,
                                target,
                                hide,
                                anchor: None,
                                area: declaration
                                    .bindings
                                    .iter()
                                    .find_map(|id| {
                                        let b = self.plan.binding(id);
                                        if !b.is_style(exact_schema::StyleId::PositionArea) {
                                            return None;
                                        }
                                        exact_schema::PositionArea::from_name(
                                            b.direct_text(&self.plan)?.trim(),
                                        )
                                    })
                                    .unwrap_or_default(),
                            }));
                        }
                        meta.has_gesture = meta.dataset.is_some()
                            && exact_core_plan::presentation::has_gesture(&self.plan, &declaration);
                    }
                    for h in declaration.handlers.iter() {
                        match self.plan.handler(h).event {
                            EventKind::Press => {
                                meta.has_press = true;
                                meta.mouse_press |= self.plan.takes_record(
                                    std::iter::once(self.plan.handler(h)),
                                    0,
                                    |_| true,
                                );
                            }
                            EventKind::Hover => meta.has_hover = true,
                            #[cfg(feature = "pointer-events")]
                            EventKind::Pointerdown => meta.pointer.down = true,
                            #[cfg(feature = "pointer-events")]
                            EventKind::Pointermove => meta.pointer.moves = true,
                            #[cfg(feature = "pointer-events")]
                            EventKind::Pointerup => meta.pointer.up = true,
                            #[cfg(feature = "pointer-events")]
                            EventKind::Pointercancel => meta.pointer.cancel = true,
                            #[cfg(feature = "contact-input")]
                            EventKind::Selectionchange => meta.hears_selection = true,
                            #[cfg(feature = "shortcut-menu")]
                            EventKind::Contextmenu => meta.has_context = true,
                            EventKind::Key => meta.has_key = true,
                            EventKind::Submit => meta.has_submit = true,
                            #[cfg(feature = "contact-input")]
                            EventKind::Select => meta.has_select = true,
                            _ => {}
                        }
                    }
                    #[cfg(feature = "pointer-events")]
                    if meta.pointer.any() {
                        meta.pointer.keeps_touch = declaration.bindings.iter().any(|id| {
                            let b = self.plan.binding(id);
                            b.is_style(exact_schema::StyleId::TouchAction)
                                && b.direct_text(&self.plan) == Some("none")
                        });
                    }
                }
            }
            if let Some(style) = reader.computed_style(slot_id) {
                #[cfg(any(windows, test))]
                if let Some(kind) = Kind::of(item.node.kind) {
                    let caption = self.caption_facts(session.core(), row, kind, &style);
                    if caption != CaptionFacts::default() {
                        companion
                            .captions
                            .get_or_insert_with(Default::default)
                            .insert(node_num, caption);
                    }
                }
                meta.border_style = style.border_style;
                meta.opacity = style.opacity();
                let run = Kind::of(item.node.kind) == Some(Kind::Text)
                    && (runs.remove(&node_num) || !item.children.is_empty());
                if run {
                    runs.extend(&item.children);
                }
                let typed = run || item.node.kind == Kind::Field as u32;
                presentation::<SPARSE>(session.core(), row, &style, typed, &mut meta);
                #[cfg(feature = "markdown-pieces")]
                if meta.markup_markdown && item.node.kind == Kind::Text as u32 {
                    let text = MarkdownText::new(row, &style);
                    companion.markdown.insert(node_num, text);
                }
            }
            let paint =
                site_info.and_then(|(_, site)| reader.paint(site.declaration, row, box_size));
            if let Some(scope) = paint.as_ref().and_then(|p| p.colour_scope()) {
                companion
                    .scopes
                    .get_or_insert_with(Default::default)
                    .insert(node_num, scope);
            }
            meta.navigation = navigation(row);
            if meta.has_gesture {
                meta.scale = paint.as_ref().and_then(|p| p.scale).map(|[x, _]| x);
                let pixel_translation = paint.as_ref().is_none_or(|p| {
                    p.translate_percent.unwrap_or_default() == [0., 0.]
                        && p.translate_z.unwrap_or_default() == 0.
                });
                if pixel_translation {
                    meta.translation =
                        Some(paint.as_ref().and_then(|p| p.translate).unwrap_or_default());
                }
            }
            let moves = site_info.filter(|_| self.view.moves);
            meta.motion = moves.and_then(|(_, site)| {
                let declaration = (&*self.plan, site.declaration);
                crate::terminal_motion::read(session, slot_id, declaration, paint.as_ref())
            });
            meta.own_ink = moves.is_some_and(|(_, site)| {
                let declaration = (&*self.plan, site.declaration);
                crate::terminal_motion::own_ink(session, slot_id, declaration)
            });
            meta.object_fit = paint.as_ref().map_or(0, |p| p.object_fit);
            meta.glass_tint = paint.as_ref().and_then(|p| p.glass_tint);
            (meta.tint, meta.tint_role) = tint(row, paint.as_ref(), meta.image_source.as_deref());
            let colour = paint.as_ref().and_then(|p| p.placeholder);
            if carried || colour.is_some() {
                let control = site_info.and_then(|(_, site)| self.view.sites.control(site));
                meta.preferences = preferences(row, control, colour);
            }
            if let Some(opacity) = paint.as_ref().and_then(|p| p.opacity) {
                meta.opacity = opacity;
            }
            #[cfg(not(any(target_os = "ios", target_os = "android", exact_no_scene_colours)))]
            {
                let (core, paint) = (session.core(), paint.as_ref());
                let looks = |(_, site)| sites.held_looks(core, row, site, paint, meta.opacity);
                meta.held = site_info.and_then(looks).map(Box::new);
            }
            let holds = self.view.fades && (self.view.moves || !item.children.is_empty());
            meta.opacity_varies = site_info.filter(|_| holds).is_some_and(|(_, site)| {
                crate::terminal_motion::opacity_varies(&self.plan, site.declaration)
            });
            if let Some(ext) = reader.reader_extended(slot_id) {
                if let Some(scroll) = ext.scroll() {
                    meta.content_bottom = Some(scroll.overflow_bottom as f32 / 64.0);
                } else if let Some(edges) = ext.content_insets() {
                    companion.insets.insert(node_num, edges);
                }
            }
            use exact_scene::flag;
            let active = flag::EDITABLE | flag::FOCUSABLE | flag::PRESSABLE | flag::SCROLLS;
            if SPARSE
                && Kind::of(item.node.kind) == Some(Kind::Box)
                && item.node.flags & active == 0
                && meta == plain
            {
                return None;
            }
            let handle = meta.height_drag.then_some(slot_id);
            // The declaration only selects a candidate. Per-row data and
            // inherited style must agree before the two nodes can share it.
            let shared = if let Some((_, site)) = site_info.filter(|_| repeated) {
                match last.get(&site.declaration) {
                    Some(previous) if **previous == meta => previous.clone(),
                    _ => {
                        let value = Arc::new(meta);
                        last.insert(site.declaration, value.clone());
                        value
                    }
                }
            } else {
                Arc::new(meta)
            };
            companion.nodes.insert(node_num, shared);
            handle
        };
        for item in self.view.last.iter().flat_map(|p| p.tables.items.iter()) {
            // Finding a height owner opens its own reader after the row borrow ends.
            if let Some(owner) = raw_reader
                .with_resolved(item.node.node, |row| append(item, row))
                .flatten()
                .and_then(|slot| session.height_owner(slot))
                .and_then(|s| self.view.numbers.held(s))
            {
                sheets.push(owner);
            }
        }
        let named = named.iter().map(|(node, slot, names)| {
            let around = exact_core_plan::native_tables::invocation_scope(session.core(), *slot);
            (*node, names, around)
        });
        let parent = |&node: &u32| {
            let slot = raw_reader.with_resolved(node, |row| row.layout?.parent)??;
            self.view.numbers.held(slot)
        };
        let above = |node| {
            core::iter::successors(parent(&node), parent).find(|n| {
                let tag = |m: &Arc<TerminalNodeMeta>| m.semantic_tag.as_deref() == Some("dialog");
                companion.menu_root(*n) || companion.nodes.get(n).is_some_and(tag)
            })
        };
        for (popover, anchor) in crate::anchors::resolve(&named.collect::<Vec<_>>(), above) {
            if let Some(meta) = companion.nodes.get_mut(&popover) {
                let popover = Arc::make_mut(meta).popover.as_mut();
                popover.into_iter().for_each(|p| p.anchor = Some(anchor));
            }
        }
        for owner in sheets {
            if let Some(meta) = companion.nodes.get_mut(&owner) {
                Arc::make_mut(meta).height_owner = true;
            }
        }
        companion
    }
}

#[cfg(test)]
#[path = "terminal_companion_tests.rs"]
mod tests;
