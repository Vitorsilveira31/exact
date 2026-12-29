//! The worker is the sole owner of the app. An input names the visit the user saw.
use super::*;
use crate::{paint, Host, Rect};
use backend::{Backend, Surface};
use exact_engine_api::Engine;
use exact_scene::{flag, state, Authored, Role, Text};
use std::sync::mpsc::{Receiver, RecvTimeoutError};
use std::time::{Duration, Instant};

mod input;
mod intersect;
pub(super) mod lines;
mod project;
pub(super) mod sizes;
use input::Visits;
pub(super) use input::{watch_parent, Action, Ended, Interactions, Jump, Port, Receipt, Target};
#[cfg(test)]
use project::reserve_list;
use project::{project, Pictures};

#[cfg(feature = "providers")]
impl Control {
    pub fn child_data(&self) -> Result<(&str, &str), String> {
        self.child
            .as_deref()
            .and_then(|data| data.split_once('\0'))
            .ok_or_else(|| "invalid Linux view payload".into())
    }
}

pub(super) struct Control {
    pub palette: paint::Palette,
    #[cfg(feature = "providers")]
    child: Option<String>,
    #[cfg(feature = "commands")]
    pub picker: Option<std::sync::Arc<exact_core_engine::forms::Picker>>,
    #[cfg(feature = "commands")]
    pub files: Option<exact_core_engine::forms::FileInput>,
    #[cfg(feature = "commands")]
    pub form: Option<Box<forms::Form>>,
    #[cfg(feature = "commands")]
    pub choices: Option<std::sync::Arc<exact_core_engine::forms::Choices>>,
    #[cfg(feature = "transfers")]
    pub transfer: Option<Box<drag::Site>>,
    #[cfg(feature = "reader")]
    pub document: Option<Box<reader::Packet>>,
    #[cfg(feature = "surfaces")]
    pub drawn: Option<Box<surface::Packet>>,
    #[cfg(feature = "showcase")]
    pub region: Option<Box<regions::Packet>>,
    pub port: Option<Port>,
    pub sticky: Option<scroll::Sticky>,
    /// It stays in place while the window's own content scrolls.
    pub pinned: bool,
    pub material: Option<u32>,
    pub background: Option<exact_scene::Paint>,
    pub row: Option<lines::Row>,
    /// For a presenter that composes every box, and for GTK text areas.
    pub inner: Option<Box<Inner>>,
    /// The width its text was measured with, before it moved to whole pixels.
    #[cfg_attr(not(feature = "wayland-desktop"), allow(dead_code))]
    pub span: f32,
    pub target: Target,
    pub kind: Kind,
    pub rect: Rect,
    pub enabled: bool,
    pub title: String,
    pub runs: Vec<text::Run>,
    pub name: String,
    /// The text of the elements in `aria-describedby`.
    pub description: String,
    pub meta: exact_core_engine::TerminalNodeMeta,
    pub motion: Option<Box<motion::Motion>>,
    pub hover: Option<Box<native::hover::Hover>>,
    /// What moves inside can leave this box without being cut off.
    pub spills: bool,
    /// Its opacity is below 1 or can change, so its widget draws it and its contents as one.
    pub fades: bool,
    pub menu: Option<Box<layers::Command>>,
    #[cfg(all(feature = "commands", feature = "origin"))]
    pub link: Option<std::sync::Arc<origin::links::Link>>,
    pub handle: Option<Box<height::Handle>>,
    pub role: Role,
    pub state: u32,
    pub value: u32,
    pub symbol: Option<&'static str>,
    /// The line runs right to left, so a theme icon that points along it is mirrored.
    pub rtl: bool,
    pub graphic: Option<vector::Graphic>,
    pub photo: Option<raster::Photo>,
    pub multiline: bool,
    pub hidden: bool,
    pub parent: Option<Target>,
    pub group: bool,
    pub passive: bool,
    pub modal: bool,
    pub font: Option<f32>,
    pub ink: Option<u32>,
    pub language: exact_schema::Language,
    pub style: Option<exact_scene::TextStyle>,
}

/// Where a box shows its content, as whole-pixel or authored insets from its
/// top, right, bottom and left edges.
#[derive(Clone, PartialEq, Default)]
pub(super) struct Inner {
    pub parts: inline::Parts,
    /// Set when the box clips what it contains.
    pub clip: Option<[i32; 4]>,
    /// The padding and border around the box's own text.
    pub text: [f32; 4],
}

pub(super) struct Modal {
    pub target: Target,
    pub dark: bool,
    pub opacity: f32,
    pub motion: Option<Box<motion::Motion>>,
    pub veil: Option<u32>,
    pub material: Option<u32>,
    pub radius: f32,
    pub title: String,
    pub rect: Rect,
    pub alert: bool,
}

pub(super) enum Background {
    Pixels(Vec<u8>),
    Fills(std::sync::Arc<[paint::Quad]>),
}

#[derive(Default)]
pub(super) struct Frame {
    #[cfg(feature = "origin")]
    pub refusal: Option<Box<origin::startup::Prompt>>,
    #[cfg(feature = "signed-live")]
    pub step: Step,
    /// Such a frame carries nothing else.
    #[cfg(feature = "signed-live")]
    pub fonts: Option<fonts::Change>,
    #[cfg(all(feature = "canvas-trial", exact_canvas_draw))]
    pub reload: bool,
    pub expedite: bool,
    /// The first frame asks GTK to track input even before a focus style mounts.
    pub watch_focus: bool,
    pub watch_keys: Option<bool>,
    /// The app asks when an element comes into view, or what is under a point.
    pub observed: bool,
    #[cfg(feature = "providers")]
    pub view_commands: Vec<crate::providers::ViewCommand>,
    #[cfg(feature = "account")]
    pub screen: account::Screen,
    #[cfg(feature = "commands")]
    pub commands: commands::Bindings,
    #[cfg(feature = "commands")]
    pub unshown: Vec<forms::files::Unshown>,
    #[cfg(feature = "commands")]
    pub epoch: u64,
    /// Such a frame carries nothing else.
    #[cfg(feature = "commands")]
    pub ranges: Option<native::ranges::Ask>,
    #[cfg(feature = "tray")]
    pub status: Vec<tray::Item>,
    /// Such a frame carries nothing else.
    #[cfg(feature = "tray")]
    pub asked: Option<tray::Ask>,
    /// The ticket and the element of each motion that an action awaits. The window shows the
    /// revision that starts it. Such a frame carries nothing else.
    pub motions: Vec<(u32, u32)>,
    /// An action called `close()`. Such a frame carries nothing else.
    pub closes: bool,
    /// Whether the window drops the selection of its paragraphs.
    #[cfg(feature = "commands")]
    pub unselect: bool,
    /// The app asked for the full screen, or for its window back. Such a frame carries
    /// nothing else.
    pub fill: Option<bool>,
    #[cfg(feature = "reader")]
    pub asks: Vec<(u32, crate::host::asks::Ask)>,
    /// Such a frame carries nothing else.
    #[cfg(feature = "surfaces")]
    pub drawn: Vec<surface::Pass>,
    pub title: Option<String>,
    pub url: String,
    /// The visits of the page and of the dialog over it.
    pub visits: [u64; 2],
    pub live: Vec<(Target, bool, String)>,
    // None retains the presented ground. One native-endian RGB24 word fills the viewport.
    pub background: Option<Background>,
    pub size: (u32, u32),
    #[cfg(all(feature = "canvas-trial", exact_canvas_draw))]
    pub projections: Vec<canvas::Layer>,
    pub controls: Vec<Control>,
    pub layers: layers::Stack,
    pub dialog: Option<Modal>,
    pub back: Option<u64>,
    #[cfg_attr(not(feature = "wayland-desktop"), allow(dead_code))]
    pub palette: paint::Palette,
    pub edit: u64,
    pub receipt: Receipt,
    pub parts: HashMap<u32, exact_core_engine::ReorderPart>,
    /// The nodes in closed disclosures, each with the button that opens it.
    pub folded: HashMap<u32, u32>,
    /// The elements around a box with an exit that have left the scene.
    pub lost: Vec<motion::Element>,
    pub details: details::Details,
    pub blur: Option<crate::host::Editor>,
    pub aim: Vec<(u32, crate::host::Aimed)>,
}

mod live;
use live::{limit_fills, next_ground, LiveRegions, ShownGround, MAX_MOVING};

pub(super) const PIXEL_LIMIT: i32 = 16_777_216;

pub(super) fn dimensions(w: i32, h: i32) -> Result<(u32, u32), String> {
    match w.checked_mul(h) {
        Some(1..=PIXEL_LIMIT) if w > 0 => Ok((w as u32, h as u32)),
        _ => Err("Linux window exceeds the 16 megapixel limit".into()),
    }
}

#[cfg(test)]
#[path = "../../tests/desktop/projection.rs"]
mod tests;

pub(super) struct Channels {
    pub open_web: Box<dyn Fn(String) + Send>,
    pub opening: Option<exact_core_plan::lists::program::Handoff>,
    pub scale: i32,
    /// The presenter draws every box, so the ground stays one colour.
    pub whole: bool,
    pub drain_on_close: bool,
    #[cfg(feature = "event-streams")]
    pub streams: String,
    pub settings: Option<settings::Store>,
    pub seen: appearance::Seen,
    pub entry: LaunchUrl,
    #[cfg(feature = "commands")]
    pub commands: bool,
    #[cfg(feature = "commands")]
    pub port: Option<windows::Port>,
    pub input: Sender<Action>,
    pub events: Receiver<Action>,
    pub frames: UnboundedSender<Result<Frame, String>>,
}

mod start;
pub(super) use start::work;
#[cfg(feature = "facts")]
pub(super) use start::work_session;

#[cfg(feature = "signed-live")]
use updates::live::{Control as DeliveryControl, Event as Update, Step};

pub(super) fn drive<const MOTION: bool, B: Backend>(
    mut host: B,
    mut interactions: Interactions,
    catalogue: vector::Catalogue,
    images: impl Into<raster::Opening>,
    symbol_size: f32,
    origin: Instant,
    Channels {
        open_web,
        opening,
        scale: _,
        whole,
        drain_on_close,
        #[cfg(feature = "event-streams")]
            streams: _,
        settings,
        entry: _,
        mut seen,
        input,
        events,
        frames,
        #[cfg(feature = "commands")]
        commands,
        #[cfg(feature = "commands")]
        mut port,
    }: Channels,
    #[cfg(feature = "signed-live")] mut update: Option<&mut DeliveryControl<'_, B>>,
) -> Result<(), String> {
    #[cfg(feature = "commands")]
    let ticket = windows::Ticket::for_port(port.as_ref());
    let drain_on_close = drain_on_close || settings.is_some();
    let read_only = settings.is_some_and(|s| !s.writable());
    let mut live = LiveRegions::default();
    #[cfg_attr(not(feature = "reader"), allow(unused_mut))]
    let mut images = images.into();
    // A refused account has no plan to read until a retry opens it.
    #[cfg(feature = "reader")]
    let (documents, installed) = (
        Cell::new(std::mem::take(&mut images.inputs.documents)),
        std::cell::OnceCell::new(),
    );
    let mut detailed = None;
    let mut grouped = None;
    let symbols = vector::symbols(&images.inputs)?;
    let ends = input.clone();
    let mut cache = raster::Cache::new(images, input);
    let clock = move || origin.elapsed().as_secs_f64() * 1000.;
    #[cfg(feature = "tray")]
    let mut icons = tray::Reader::default();
    let mut serial = 0;
    let mut visits = Visits::default();
    visits.rows = exact_core_plan::lists::program::Visit::new(opening);
    let mut session = |host: &mut B,
                       serial: &mut u64,
                       #[cfg(feature = "signed-live")] update: &mut Option<
        &mut DeliveryControl<'_, B>,
    >|
     -> Result<(), String> {
        let mut receipt = Receipt {
            id: *serial,
            ..Default::default()
        };
        #[cfg(feature = "transfers")]
        let mut transfers = drag::Session::default();
        #[cfg(feature = "commands")]
        let mut pickers = input::Pickers::default();
        #[cfg(feature = "commands")]
        cache.revoke(host);
        #[cfg(feature = "tray")]
        icons.retire();
        let mut pending = None;
        let mut shown: ShownGround = None;
        let mut displayed = paint::Palette::default();
        let mut last_positions = None;
        let mut watch = intersect::Watch::default();
        let mut sizes = sizes::Sizes::default();
        let mut around_exits = std::collections::HashSet::new();
        let mut drawn_lines = None;
        let mut resume_input = false;
        let mut queued = std::collections::VecDeque::new();
        #[cfg(feature = "reader")]
        let mut asks = Vec::new();
        #[cfg(feature = "surfaces")]
        let mut drawn = surface::Told::default();
        let mut hold = None;
        let mut edit = 0;
        let mut previous = None;
        let mut activated = false;
        let mut changed = false;
        #[cfg(feature = "commands")]
        let mut epoch = ticket.epoch();
        let mut draining = false;
        let mut flushing = false;
        #[cfg(feature = "account")]
        let mut screen = account::Screen::Fixed;
        loop {
            #[cfg(all(feature = "canvas-trial", exact_canvas_draw))]
            if host.take_reload() {
                let _ = frames.unbounded_send(Ok(Frame {
                    reload: true,
                    ..Default::default()
                }));
                break;
            }
            // A press with no revision must not advance a later background update.
            let activation = std::mem::take(&mut activated);
            #[cfg(feature = "commands")]
            let Some(turn) = ticket.enter()?
            else {
                return Ok(());
            };
            #[cfg(feature = "commands")]
            if let Some(port) = &mut port {
                if epoch != ticket.epoch() {
                    epoch = ticket.epoch();
                    #[cfg(feature = "tray")]
                    icons.retire();
                    queued.clear();
                    pending = None;
                    shown = None;
                    previous = None;
                    hold = None;
                    edit = 0;
                    changed = true;
                    resume_input = false;
                    live = LiveRegions::default();
                    cache.revoke(host);
                    pickers = input::Pickers::default();
                    host.revoke()?;
                }
                host.report(port);
            }
            #[cfg(feature = "tray")]
            while let asked @ Some(_) = host.take_ask() {
                let _ = frames.unbounded_send(Ok(Frame {
                    asked,
                    ..Default::default()
                }));
            }
            if host.take_close() {
                let _ = frames.unbounded_send(Ok(Frame {
                    closes: true,
                    ..Default::default()
                }));
            }
            let motions = host.take_motions();
            if !motions.is_empty() {
                if MOTION {
                    let _ = frames.unbounded_send(Ok(Frame {
                        motions,
                        ..Default::default()
                    }));
                } else {
                    // Nothing plays in this window.
                    let revision = host.surface().view.snapshot.header.revision;
                    for (ticket, _) in motions {
                        let _ = ends.send(Action::Moved(Ended {
                            ticket,
                            finished: true,
                            revision,
                        }));
                    }
                }
            }
            host.follow_window(seen.facts())?;
            if let fill @ Some(_) = host.take_screen() {
                let _ = frames.unbounded_send(Ok(Frame {
                    fill,
                    ..Default::default()
                }));
            }
            #[cfg(feature = "account")]
            {
                if screen.expired() {
                    #[cfg(feature = "tray")]
                    icons.retire();
                    // A retired screen may never paint. Its receipts and input cannot
                    // advance another engine, even if the scene starts at the same ids.
                    pending = None;
                    shown = None;
                    watch = Default::default();
                    sizes = Default::default();
                    displayed = paint::Palette::default();
                    #[cfg(feature = "commands")]
                    {
                        cache.revoke(host);
                        pickers = input::Pickers::default();
                    }
                    // The window keeps its size, so the next screen needs the last one.
                    for action in queued.drain(..) {
                        if matches!(action, Action::Size(..)) {
                            host.input(action)?;
                        }
                    }
                    resume_input = false;
                    previous = None;
                    hold = None;
                    live = LiveRegions::default();
                    let blank = Frame {
                        size: (1, 1),
                        screen: account::Screen::Waiting,
                        ..Default::default()
                    };
                    if frames.unbounded_send(Ok(blank)).is_err() {
                        return Ok(());
                    }
                }
                screen = host.screen();
                if matches!(screen, account::Screen::Waiting) {
                    if draining {
                        break;
                    }
                    match account::wait(&events, &frames, host, clock()) {
                        Action::End => break,
                        action @ (Action::Appearance(_) | Action::Screen(_)) => seen.hear(&action),
                        Action::Image(url, serial, image) => cache.finish(url, serial, image),
                        action @ (Action::Size(..) | Action::Retry(_)) => host.input(action)?,
                        _ => host.settle()?,
                    }
                    continue;
                }
            }
            if MOTION && pending.is_none() && queued.is_empty() {
                host.advance_height(clock())?;
            }
            // What shows is known once the display has the last frame.
            if receipt.id > 0 && pending.is_none() && !host.stale() {
                // As in a browser, an element hears its size before what is in view.
                sizes.report(host, visits.active)?;
                if !host.stale() {
                    watch.report(host, visits.active, seen.page)?;
                }
            }
            // A busy clock can dirty every frame before its receipt arrives.
            // Give a waiting input one turn before staging the next frame.
            let can_stage = pending.is_none() && !std::mem::take(&mut resume_input);
            #[cfg(feature = "signed-live")]
            let step = if can_stage && queued.is_empty() {
                match update.as_mut() {
                    Some(control) => control(host, Update::Idle)?,
                    None => Step::None,
                }
            } else {
                Step::None
            };
            #[cfg(feature = "signed-live")]
            if step != Step::None {
                changed = true;
                if step == Step::Replace {
                    #[cfg(feature = "tray")]
                    icons.retire();
                    detailed = None;
                    grouped = None;
                    shown = None;
                    watch = Default::default();
                    sizes = Default::default();
                    previous = None;
                    live = LiveRegions::default();
                    hold = None;
                    last_positions = None;
                    edit = 0;
                }
            }
            let palette = appearance::resolve(host.surface().engine.app_scheme(), seen.system);
            let ground = if can_stage {
                changed |= palette != displayed;
                host.appearance(palette.dark, palette.system_accent)?;
                host.picture(clock())?
            } else {
                None
            };
            #[cfg(feature = "commands")]
            {
                drop(turn);
                if ticket.retired() {
                    return Ok(());
                }
                if ticket.epoch() != epoch {
                    continue;
                }
            }
            #[cfg(feature = "reader")]
            {
                asks.extend(host.take_asks());
                changed |= !asks.is_empty();
            }
            let surface = host.surface();
            let scope = (
                surface.nav.visit,
                surface.nav.panels.clone(),
                surface.view.companion.open_modals.last().cloned(),
                #[cfg(all(feature = "commands", feature = "origin"))]
                surface.collection_modal,
            );
            if previous.as_ref() != Some(&scope) {
                let new_page = previous
                    .as_ref()
                    .is_none_or(|old| old.0 != scope.0 || old.1 != scope.1);
                #[cfg(feature = "transfers")]
                if transfers.leaves(scope.0, scope.2.is_some()) {
                    host.transfer(&mut transfers, drag::Event::Revoke)?;
                    changed = true;
                    continue;
                }
                visits.change(new_page, scope.2.is_some());
                previous = Some(scope);
            }
            let active = visits.active;
            // A turn can move passive leaves without publishing a new scene.
            let positions = surface.engine.presentation_offsets().map(|(id, _)| id);
            // A reply can change a handler while its old scene waits for paint.
            // Even a reply with identical pixels ends the contact.
            if MOTION && receipt.deliveries != host.deliveries() {
                changed = true;
                hold = None;
                receipt.hold = None;
            }
            #[cfg(feature = "transfers")]
            if can_stage && !changed && ground.is_none() && !host.stale() {
                changed = transfers.lifts_changed(surface.engine);
            }
            // A border that only hides a line changes no box and no paint.
            let read_lines = || {
                let images = surface.media.map_or(&[][..], |m| m.images.as_slice());
                lines::read(&surface, palette, images)
            };
            let mut checked = None;
            if can_stage && !changed && !host.stale() && grouped == Some(lines::Rows::Computed) {
                checked = Some(read_lines());
                changed = checked != drawn_lines;
            }
            if can_stage
                && (ground.is_some() || host.stale() || changed || positions != last_positions)
            {
                last_positions = positions;
                changed = false;
                let scene = surface.view.snapshot;
                let (rows, vectors) = surface
                    .media
                    .map(|m| (m.images.as_slice(), m.drawings.as_slice()))
                    .unwrap_or_default();
                // One item stands for the app, whatever its number of windows.
                #[cfg(all(feature = "tray", feature = "commands"))]
                let first = port.as_ref().is_none_or(windows::Port::first);
                #[cfg(all(feature = "tray", not(feature = "commands")))]
                let first = true;
                #[cfg(feature = "tray")]
                let statuses = if first { host.statuses() } else { &[] };
                #[cfg(feature = "tray")]
                cache.icons(statuses.iter().flat_map(|s| tray::pictures(scene, s)));
                let (photos, sizes) = {
                    #[cfg(feature = "commands")]
                    let _images = if rows.is_empty() {
                        None
                    } else {
                        let Some(turn) = ticket.enter()? else {
                            return Ok(());
                        };
                        Some(turn)
                    };
                    cache.resolve(host.provider(), scene, rows, symbol_size)
                };
                #[cfg(feature = "canvas-trial")]
                let photos = {
                    let mut photos = photos;
                    host.canvases(&mut photos);
                    photos
                };
                let mut drawings = vector::resolve(scene, &catalogue, vectors)?;
                for row in rows.iter().filter(|row| row.kind == 2) {
                    let Some(record) = surface
                        .view
                        .companion
                        .nodes
                        .get(&row.node)
                        .and_then(|m| m.image_source.as_ref())
                        .and_then(|source| symbols.get(source))
                    else {
                        continue;
                    };
                    if let Some(item) = scene.item(row.node) {
                        let size = (
                            item.node.width.round() as i32,
                            item.node.height.round() as i32,
                        );
                        // `currentColor` where nothing sets a colour arrives as zeros.
                        let tint = row.tint.filter(|pair| *pair != [0; 2]).or_else(|| {
                            let palette = |dark| crate::paint::Palette { dark, ..palette };
                            let ink = |dark| palette(dark).tint(None, row.tint_role);
                            Some([ink(false)?, ink(true)?])
                        });
                        drawings.insert(row.node, vector::Graphic::symbol(record, tint, size));
                    }
                }
                let outcomes = cache.outcomes(scene, rows, &drawings, symbol_size);
                #[cfg(feature = "tray")]
                let status = icons.read(
                    statuses,
                    &surface.view,
                    &photos,
                    &drawings,
                    seen.system.dark,
                );
                let mut parts = HashMap::new();
                if MOTION && interactions.reorder {
                    use exact_core_engine::ReorderPart::*;
                    for part in surface.engine.terminal_reorders() {
                        let (List { node, .. } | Row { node, .. } | Handle { node, .. }) = part;
                        parts.insert(node, part);
                    }
                }
                let has_lines = || lines::Rows::of(surface.engine.plan());
                let lines = match *grouped.get_or_insert_with(has_lines) {
                    lines::Rows::None => None,
                    _ => Some(checked.unwrap_or_else(read_lines)),
                };
                let observed = watch.hears(surface.engine);
                let mut fills = Vec::new();
                let (staged, controls, dialog) = project::<MOTION>(
                    &mut fills,
                    &surface,
                    ground,
                    &visits,
                    interactions.routed,
                    &parts,
                    Pictures {
                        palette,
                        whole,
                        #[cfg(feature = "commands")]
                        panes: port
                            .as_ref()
                            .and_then(|p| p.workspace.as_ref())
                            .map_or(&[], |w| w.layout.panes.as_slice()),
                        #[cfg(feature = "showcase")]
                        registry: host.provider().regions(),
                        #[cfg(feature = "reader")]
                        documents: host.provider().documents().or_else(|| {
                            let read = || {
                                let plan = surface.engine.plan();
                                reader::Documents::installed(plan, documents.take())
                            };
                            installed.get_or_init(read).as_ref()
                        }),
                        lines: lines.as_ref(),
                        observed,
                        drawings,
                        photos,
                        images: rows,
                    },
                    #[cfg(feature = "world-trial")]
                    &mut receipt,
                )?;
                if grouped == Some(lines::Rows::Computed) {
                    drawn_lines = lines;
                }
                #[cfg(feature = "commands")]
                let controls = pickers.stage(controls, active);
                let mut controls = controls;
                let plan = surface.engine.plan();
                let details =
                    match detailed.get_or_insert_with(|| exact_core_plan::access_details(plan)) {
                        true => details::read(&surface, &mut controls),
                        false => Default::default(),
                    };
                #[cfg(feature = "transfers")]
                transfers.remember_lifts(&controls);
                let mut lost = Vec::new();
                if MOTION {
                    receipt.deliveries = host.deliveries();
                    let gone = |&(node, generation): &motion::Element| {
                        let item = scene.item(node);
                        item.is_none_or(|item| item.node.generation != generation)
                    };
                    lost.extend(around_exits.extract_if(gone));
                    let motions = controls.iter().filter_map(|c| c.motion.as_ref());
                    around_exits.extend(motions.filter_map(|m| m.around()));
                }
                receipt.id += 1;
                receipt.revision = scene.header.revision;
                *serial = receipt.id;
                receipt.hold = hold.take();
                #[cfg(feature = "surfaces")]
                if let Some(frame) = drawn.stage(&surface, &controls) {
                    if frames.unbounded_send(Ok(frame)).is_err() {
                        return Ok(());
                    }
                }
                let (background, next) = next_ground(&shown, &staged.frame, &surface, fills);
                #[cfg_attr(not(feature = "commands"), allow(unused_mut))]
                let mut frame = Frame {
                    #[cfg(feature = "origin")]
                    refusal: None,
                    #[cfg(feature = "signed-live")]
                    step,
                    #[cfg(feature = "signed-live")]
                    fonts: None,
                    #[cfg(all(feature = "canvas-trial", exact_canvas_draw))]
                    reload: false,
                    expedite: receipt.id == 1 || activation,
                    watch_focus: shown.is_none()
                        && exact_core_plan::focus_looks(surface.engine.plan()),
                    watch_keys: shown.is_none().then(|| api::keydown(plan)),
                    observed: observed || surface.engine.reads_points(),
                    #[cfg(feature = "commands")]
                    epoch,
                    #[cfg(feature = "commands")]
                    ranges: None,
                    #[cfg(feature = "commands")]
                    unshown: Vec::new(),
                    #[cfg(feature = "tray")]
                    status,
                    #[cfg(feature = "tray")]
                    asked: None,
                    motions: Vec::new(),
                    closes: false,
                    fill: None,
                    #[cfg(feature = "account")]
                    screen: screen.clone(),
                    #[cfg(feature = "commands")]
                    commands: if commands {
                        commands::Bindings::read(&surface, active)
                    } else {
                        Default::default()
                    },
                    #[cfg(feature = "reader")]
                    asks: std::mem::take(&mut asks),
                    #[cfg(feature = "surfaces")]
                    drawn: Vec::new(),
                    parts,
                    folded: disclosure::folded(scene),
                    lost,
                    details,
                    url: surface.engine.url(),
                    visits: [visits.page, active],
                    title: if read_only {
                        Some("Settings won’t be saved in this window".into())
                    } else {
                        surface.title()
                    },
                    live: live.changes(&controls),
                    layers: layers::Stack::read(&surface, active),
                    background,
                    size: surface.view.size,
                    #[cfg(all(feature = "canvas-trial", exact_canvas_draw))]
                    projections: host.projections(&controls)?,
                    controls,
                    back: (dialog.is_some() || surface.nav.back).then_some(active),
                    dialog,
                    palette,
                    edit,
                    receipt,
                    blur: host.blur(),
                    aim: host.aim(),
                    #[cfg(feature = "commands")]
                    unselect: host.take_unselect(),
                    #[cfg(feature = "providers")]
                    view_commands: host.view_commands(),
                };
                #[cfg(feature = "commands")]
                {
                    let (surface, aim) = (host.surface(), &mut frame.aim);
                    frame.unshown = pickers.follow_unshown(&surface, active, aim, &frame.controls);
                }
                if frames.unbounded_send(Ok(frame)).is_err() {
                    return Ok(());
                }
                host.hold();
                pending = Some((staged, sizes, outcomes, palette, next));
            }
            #[cfg(feature = "surfaces")]
            if let Some(frame) = drawn.turn(host) {
                if frames.unbounded_send(Ok(frame)).is_err() {
                    return Ok(());
                }
            }
            let ready = if draining || flushing || pending.is_none() {
                queued.pop_front()
            } else {
                None
            };
            if ready.is_none() {
                flushing = false;
            }
            let action = if let Some(action) = ready.or_else(|| interactions.first.take()) {
                action
            } else if draining {
                break;
            } else if let Some(deadline) = host.deadline() {
                match events.recv_timeout(Duration::from_secs_f64(
                    ((deadline - clock()) / 1000.).max(0.),
                )) {
                    Ok(a) => a,
                    Err(RecvTimeoutError::Timeout) => {
                        #[cfg(feature = "commands")]
                        let Some(_turn) = ticket.enter()?
                        else {
                            return Ok(());
                        };
                        host.wake(clock())?;
                        continue;
                    }
                    Err(RecvTimeoutError::Disconnected) => break,
                }
            } else {
                events.recv().unwrap_or(Action::End)
            };
            #[cfg(feature = "commands")]
            let Some(_turn) = ticket.enter()?
            else {
                return Ok(());
            };
            // The worker must not wait on the frame clock. Hold only inputs that
            // might refer to the incoming frame until the display confirms it.
            match action {
                #[cfg(feature = "signed-live")]
                Action::Live(event) => {
                    let Some(control) = update.as_mut() else {
                        continue;
                    };
                    match event {
                        Update::Failed(id) if id == receipt.id && pending.is_some() => {
                            control(host, event)?;
                            pending = None;
                            shown = None;
                            queued.clear();
                        }
                        Update::Painted(_, id, _) if id == receipt.id && pending.is_some() => {
                            control(host, event)?;
                        }
                        #[cfg(feature = "signed-network")]
                        Update::Download(_) => {
                            control(host, event)?;
                        }
                        Update::Stable(..) => {
                            control(host, event)?;
                        }
                        _ => {}
                    }
                    continue;
                }
                // No more frames are guaranteed. Finish earlier user actions in order,
                // still checking each against the displayed and mounted controls.
                Action::End if drain_on_close && !queued.is_empty() => {
                    draining = true;
                    continue;
                }
                #[cfg(feature = "activities")]
                Action::Activity(_) => {
                    host.input(action)?;
                    continue;
                }
                #[cfg(feature = "surfaces")]
                Action::Drawn(_) => {
                    host.input(action)?;
                    continue;
                }
                #[cfg(feature = "notifications")]
                Action::Reminder(_) => {
                    host.input(action)?;
                    continue;
                }
                // It names the revision that it saw, so it need not wait for the next frame.
                Action::Moved(_) => {
                    host.input(action)?;
                    continue;
                }
                Action::End => {
                    #[cfg(feature = "transfers")]
                    if transfers.active() {
                        host.transfer(&mut transfers, drag::Event::Close)?;
                    }
                    break;
                }
                #[cfg(feature = "commands")]
                Action::Open(issuing, _) if issuing != epoch => continue,
                #[cfg(feature = "commands")]
                Action::Active(_) | Action::Open(..) => {
                    host.input(action)?;
                    continue;
                }
                #[cfg(feature = "tray")]
                Action::Status(issued, ..) if issued != icons.era() => continue,
                #[cfg(all(feature = "tray", feature = "account"))]
                Action::Status(..) if screen.expired() => continue,
                #[cfg(feature = "tray")]
                Action::Status(..) | Action::Kept(..) => {
                    host.input(action)?;
                    continue;
                }
                Action::Wake => {
                    host.settle()?;
                    #[cfg(feature = "reader")]
                    {
                        changed |= installed.get().is_some_and(Option::is_some)
                            || host.provider().documents().is_some();
                    }
                    #[cfg(feature = "transfers")]
                    {
                        changed |= transfers.active();
                    }
                    // A resource handle can change without a layout or text change.
                    #[cfg(feature = "showcase")]
                    {
                        changed |= host.provider().regions().is_some();
                    }
                    continue;
                }
                action @ (Action::Appearance(_) | Action::Screen(_) | Action::Page(_)) => {
                    seen.hear(&action);
                    continue;
                }
                Action::Presented(id) => {
                    if id == receipt.id {
                        if let Some((staged, sizes, outcomes, palette, next)) = pending.take() {
                            host.present(staged, &sizes)?;
                            displayed = palette;
                            if next.is_some() {
                                shown = next;
                            }
                            resume_input = !queued.is_empty();
                            if !outcomes.is_empty() {
                                host.image_results(outcomes)?;
                            }
                        }
                    }
                    continue;
                }
                Action::Image(url, serial, image) => {
                    cache.finish(url, serial, image);
                    changed = true;
                    continue;
                }
                _ if pending.is_some() && !draining && !flushing => {
                    // Focus loss and hide can suspend painting indefinitely.
                    // Process the earlier actions against the last displayed view.
                    if matches!(&action, Action::RequestClose) {
                        flushing = true;
                    }
                    #[cfg(feature = "world-trial")]
                    if matches!(&action, Action::Canvas(event) if event.boundary()) {
                        flushing = true;
                    }
                    // A burst of motion before the next paint has one final offset.
                    // Preserve ordering across distinct ports, edits and activations.
                    match (queued.back_mut(), &action) {
                        (Some(Action::Scroll(a, value)), Action::Scroll(b, next)) if a == b => {
                            *value = *next;
                        }
                        (Some(Action::Height(a, prev)), Action::Height(b, next))
                            if a == b && prev.follows(next) =>
                        {
                            prev.input = next.input;
                        }
                        #[cfg(all(feature = "canvas-trial", exact_canvas_draw))]
                        (Some(Action::CanvasSize(old)), Action::CanvasSize(next)) => *old = *next,
                        #[cfg(feature = "commands")]
                        (Some(Action::Contact(a, prev)), Action::Contact(b, next))
                            if a == b && prev.joins(next) =>
                        {
                            let [x, y] = prev.moved;
                            **prev = **next;
                            prev.moved[0] += x;
                            prev.moved[1] += y;
                        }
                        #[cfg(feature = "commands")]
                        (Some(Action::Select(a, _)), Action::Select(b, _)) if a == b => {
                            *queued.back_mut().unwrap() = action;
                        }
                        (Some(Action::Size(w, h)), Action::Size(x, y)) => {
                            (*w, *h) = (*x, *y);
                        }
                        _ => queued.push_back(action),
                    }
                    continue;
                }
                _ => {}
            }
            if matches!(action, Action::RequestClose) {
                host.input(action)?;
                changed = true;
                continue;
            }
            let surface = host.surface();
            let action = visits.validate(surface.engine, action);
            #[cfg(feature = "commands")]
            if let Action::Command(target, key) = &action {
                if commands
                    && commands::Bindings::read(&surface, active).owns(*target, key.as_ref())
                {
                    host.input(Action::Press(*target))?;
                    activated = true;
                }
                continue;
            }
            #[cfg(feature = "reader")]
            if let Action::Approve(grant, answer) = action {
                let _ = answer.send(grant.current(&surface, active));
                continue;
            }
            let live = |t: Target| {
                surface.view.snapshot.item(t.node).is_some_and(|i| {
                    t.visit == active && i.node.generation == t.generation && !surface.inert(t.node)
                })
            };
            #[cfg(feature = "transfers")]
            if let Action::Transfer(event) = action {
                if event.current(receipt.id, live) {
                    changed |= !matches!(*event, drag::Event::Preview { .. });
                    host.transfer(&mut transfers, *event)?;
                }
                continue;
            }
            let shown = |t: Target| {
                let n = surface.view.snapshot.item(t.node)?.node;
                if !live(t)
                    || n.flags & flag::DISABLED != 0
                    || !surface.presented?.controls.iter().any(|c| c.node == t.node)
                {
                    return None;
                }
                Kind::of(n.kind)
            };
            #[cfg(feature = "commands")]
            if let Action::Files(job) = action {
                let unshown = live(job.target) && pickers.unshown(&surface, job.target);
                if (unshown || shown(job.target) == Some(Kind::File))
                    && pickers.current(job.target, &job.field)
                    && surface.engine.picker(job.target.node).as_ref() == Some(&job.field)
                {
                    changed |= cache.import(*job, port.as_ref(), host)?;
                }
                continue;
            }
            match &action {
                #[cfg(feature = "world-trial")]
                Action::Canvas(event) if event.current(receipt.canvas) => {}
                #[cfg(feature = "reader")]
                Action::Measured(value) if value.grant.current(&surface, active) => {}
                #[cfg(feature = "reader")]
                Action::Message(value) if value.current(&surface, active) => {}
                #[cfg(feature = "providers")]
                Action::Child(t, message)
                    if message.active()
                        && live(*t)
                        && surface.view.snapshot.item(t.node).is_some_and(|i| {
                            i.node.flags & flag::DISABLED == 0
                                && Kind::of(i.node.kind) == Some(Kind::NativeView)
                        }) => {}
                #[cfg(all(feature = "canvas-trial", exact_canvas_draw))]
                Action::CanvasSize(_) => {}
                Action::Size(w, h) if dimensions(*w, *h)? != surface.view.size => {}
                Action::Jump(j) if j.key.is_some() && live(j.owner) => {}
                Action::Window(t, positions) if live(*t) => {
                    for position in *positions {
                        host.input(Action::Scroll(*t, position))?;
                    }
                    continue;
                }
                Action::Scroll(t, _) | Action::Hover(t, _) if live(*t) => {}
                #[cfg(feature = "context-menus")]
                Action::Context(t, ..) if live(*t) => {}
                Action::Hint(opener) if opener.is_none_or(live) => {}
                Action::Height(t, _) if MOTION && live(*t) => {}
                Action::Gesture(t, frame, kind)
                    if MOTION && live(*t) && receipt.accepts(*t, *frame) =>
                {
                    use exact_motion::gesture::GestureCommitKind::{
                        LongPress, PanRelease, TransformRelease,
                    };
                    // A pan can follow the hold, and a photo's transform its pan. The first
                    // action stages a frame that the second must outlive.
                    let still = !changed && !host.stale();
                    let admitted = match kind {
                        // Pictures that the pan's action shows can ask for a frame of their own.
                        TransformRelease { .. } if *frame != receipt.id => true,
                        PanRelease { .. } => still,
                        _ => still && *frame == receipt.id,
                    };
                    if !admitted {
                        continue;
                    }
                    if matches!(kind, LongPress | PanRelease { .. }) {
                        hold = Some((*t, *frame));
                    }
                    changed = true;
                }
                Action::Dismiss(v, serial, depth)
                    if *v == active
                        && surface
                            .view
                            .menus
                            .is_some_and(|m| m.serial == *serial && *depth < m.stack.len()) => {}
                Action::Menu(t, binding, _)
                    if matches!(shown(*t), Some(Kind::Button | Kind::Pressable))
                        && layers::Command::read(&surface, t.node).as_ref() == Some(binding) => {}
                Action::Back(v) if active == *v => {}
                Action::Key(visit, focus, ..)
                    if *visit == active
                        && focus.is_none_or(|(node, generation)| {
                            live(Target {
                                visit: *visit,
                                node,
                                generation,
                            }) && crate::host::displayed(surface.view.snapshot, node)
                                && surface
                                    .view
                                    .snapshot
                                    .item(node)
                                    .is_some_and(|i| i.node.flags & flag::DISABLED == 0)
                        }) => {}
                #[cfg(all(feature = "commands", feature = "origin"))]
                Action::Link(t, _)
                    if surface.collection_modal.is_some()
                        && matches!(shown(*t), Some(Kind::Button | Kind::Pressable)) =>
                {
                    host.input(action)?;
                    activated = true;
                    continue;
                }
                Action::Press(t) | Action::Click(t, ..)
                    if matches!(shown(*t), Some(Kind::Button | Kind::Pressable)) =>
                {
                    if input::intercept_press(&surface, *t, host, &open_web) {
                        continue;
                    }
                }
                #[cfg(feature = "commands")]
                Action::Check(t, _) if shown(*t) == Some(Kind::Checkbox) => {
                    changed = true;
                    let meta = surface.view.companion.nodes.get(&t.node);
                    if !meta.is_some_and(|m| m.has_press) {
                        use exact_core_engine::forms::ControlEdit;
                        host.input(Action::Control(*t, ControlEdit::Toggle))?;
                        continue;
                    }
                }
                #[cfg(feature = "commands")]
                Action::Control(t, edit)
                    if matches!(shown(*t), Some(Kind::Checkbox | Kind::Switch | Kind::Range)) =>
                {
                    // An intermediate range sample with no input handler has
                    // no revision. Restaging the old value would move the thumb.
                    use exact_core_engine::forms::ControlEdit::Adjust;
                    changed |= !matches!(edit, Adjust { commit: false, .. });
                }
                #[cfg(feature = "commands")]
                Action::Contact(t, contact)
                    if surface.view.snapshot.item(t.node).is_some_and(|i| {
                        // A press also ends on an element that is disabled or covered by now.
                        // A dialog has a later visit than its page.
                        contact.edge.ends()
                            && t.visit >= visits.page
                            && i.node.generation == t.generation
                            || live(*t) && i.node.flags & flag::DISABLED == 0
                    }) => {}
                #[cfg(feature = "commands")]
                Action::Select(t, _) if live(*t) => {}
                #[cfg(feature = "commands")]
                Action::Pick(t, picker, text) => {
                    changed = true;
                    if shown(*t) != Some(picker.kind)
                        || !pickers.take(*t, picker, text, surface.engine)
                    {
                        continue;
                    }
                }
                #[cfg(feature = "commands")]
                Action::Selected(..) => {}
                #[cfg(feature = "commands")]
                Action::Formats(t, _) if shown(*t) == Some(Kind::Field) => {}
                #[cfg(feature = "commands")]
                Action::Choose(t, frame, _) => {
                    changed = true;
                    if *frame != receipt.id || shown(*t) != Some(Kind::Select) {
                        continue;
                    }
                }
                #[cfg(all(feature = "canvas-trial", exact_canvas_draw))]
                Action::FieldKey(t, ..) if shown(*t) == Some(Kind::Field) => {}
                Action::RefreshField(t) if live(*t) => {
                    changed = true;
                    continue;
                }
                Action::Editor(t, _, true, _) | Action::Submit(t, _)
                    if shown(*t) == Some(Kind::Field) => {}
                #[cfg(feature = "origin")]
                Action::Editor(t, n, false, _) if shown(*t) == Some(Kind::Field) => {
                    if let Some(value) = host.take_change(*t, *n) {
                        // A change can retire the field. Check the blur against its result.
                        host.input(Action::Change(*t, value))?;
                        queued.push_front(action);
                        continue;
                    }
                }
                Action::Editor(t, _, false, _) if live(*t) => {}
                Action::Edit(t, n, _) if t.visit == active || t.visit == visits.page => {
                    // A field may have become disabled or covered since GTK sent the edit.
                    edit = *n;
                    changed = true;
                    if shown(*t) != Some(Kind::Field) {
                        continue;
                    }
                }
                _ => continue,
            }
            #[cfg(feature = "reader")]
            {
                changed |= installed.get().is_some_and(Option::is_some)
                    || host.provider().documents().is_some();
            }
            activated = action.activates();
            host.input(action)?;
        }
        host.close()
    };
    let result = loop {
        let result = session(
            &mut host,
            &mut serial,
            #[cfg(feature = "signed-live")]
            &mut update,
        );
        #[cfg(feature = "signed-live")]
        if result.is_err()
            && update
                .as_mut()
                .is_some_and(|control| control(&mut host, Update::Failed(serial)).is_ok())
        {
            continue;
        }
        break result;
    };
    let finish = host.finish(
        &events,
        #[cfg(feature = "commands")]
        &ticket,
    );
    result.and(finish)
}
