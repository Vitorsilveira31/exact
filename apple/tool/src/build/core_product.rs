//! Select a catalogue session or compile the links for a dedicated product (LLP 1190 C8).
pub use super::core_archive::*;
use super::*;

#[path = "watch_state.rs"]
mod watch_state;
#[path = "widgets/values.rs"]
mod widget_values;

#[derive(Debug)]
/// A product with a session archive of its own: Hello on the incremental core, the same
/// build with the current engine in the core's place, or the stampable `dev-device` host
/// linked against `exact_core_link::apple_window(false, images)` (LLP 1242 D2.2).
#[derive(Clone, Copy, PartialEq)]
pub(super) enum Own {
    Core,
    Seed,
    Tier2,
    DynamicCore,
}

impl Own {
    /// What names the product apart from the default one: its directory and identifier,
    /// and the build option that asks for it.
    fn suffix(self, observed: bool) -> &'static str {
        match (self, observed) {
            (Self::Core, false) => "-core",
            (Self::Seed, false) => "-core-seed",
            (Self::Tier2, false) => "-tier2",
            (Self::DynamicCore, _) => "-dev-device",
            (Self::Core, true) => "-core-observed",
            (Self::Seed, true) => "-core-seed-observed",
            (Self::Tier2, true) => "-tier2-observed",
        }
    }
}

#[derive(Debug)]
/// What a build holds of a product with a session archive of its own: which of the pair
/// it is, if either, whether it reports the host's launch mark on a device, and the core
/// links generated for its plan.
#[derive(Default)]
pub(super) struct Selected {
    pub(super) module_host: bool,
    /// The module host stays on this machine ([`push_quick`]).
    pub(super) quick: bool,
    pub(super) account_files: bool,
    pub(super) packages: super::native_views::local::Packages,
    pub(super) config: CoreArchivePlan,
    development: bool,
    text_root: bool,
    own: Option<Own>,
    /// Whether this is the second link of a pair, observed even on device.
    pub(super) observed: bool,
    stress_lab: bool,
    /// The manifest declares `background_tasks`: the app links `ExactBackgroundAdapter` and
    /// `apple/background/BackgroundHost.swift` (`LLP 1266.003`).
    pub(super) background_tasks: bool,
    /// An activity has buttons, which run an app source as a background task does.
    pub(super) activity_presses: bool,
    /// One of them has kind `module`.
    pub(super) module_tasks: bool,
    /// The watch app that this build embeds.
    pub(super) watch: Option<contract::WatchEntry>,
    /// The app's id and the states that it sends to its watch app.
    pub(super) watch_state: Option<(String, Vec<String>)>,
    pub(super) tools: Option<widgets::tools::Tools>,
    /// The Swift with which the app reads the choices of its placed widgets.
    pub(super) placed_widgets: Option<String>,
    pub(super) links: Option<String>,
    pub(super) delivery: Option<delivery::LinkedValues>,
}

impl Options {
    pub(super) fn development(simulator: bool) -> Self {
        Self {
            development: true,
            ..Self::release(simulator)
        }
    }

    pub(super) fn release(simulator: bool) -> Self {
        Self {
            simulator,
            development: false,
            reference: false,
        }
    }
}

fn product_for(
    options: Options,
    app: &str,
    source: &Path,
    own: Own,
    observed: bool,
) -> Result<Product> {
    // The reference app links no engine: a build of it under this product's name would
    // be measured as a product it is not.
    if options.reference {
        let named = &own.suffix(false)[1..];
        return Err(Failure::usage(
            exact_diag::ids::CLI_UNEXPECTED_ARGUMENT,
            format!(
                "reference builds the engine-free reference app, which has no engine for {named} to choose; name reference or {named}, not both"
            ),
        ));
    }
    let action = if observed {
        BuildAction::LinkObserved(own)
    } else {
        BuildAction::LinkOwn(own)
    };
    options.link_standalone(app, source, action)
}

fn hello(options: Options, own: Own, observed: bool) -> Result<Product> {
    let source = products::app_source("hello");
    product_for(options, "hello", &source, own, observed)
}

/// Build hello on the incremental core (LLP 1190 C8): a second, explicit build beside the
/// default one on the current engine, under its own product name and identifier.
pub fn build_core(options: Options) -> Result<Product> {
    hello(options, Own::Core, false)
}

/// The core product's build with the current engine in the core's place: the pair its
/// bytes and launch are read against, and the link the forbidden-object gate must refuse.
#[doc(hidden)]
pub fn build_core_seed(options: Options) -> Result<Product> {
    hello(options, Own::Seed, false)
}

/// Build the Tier-2 inline text vertical slice (`apps/tier2-text/app.contract`, `LLP 1186.003` D4):
/// `exact-text` + session-local `CoreTextShaper` + `CTFontDrawGlyphs` rendering.
pub fn build_tier2(options: Options) -> Result<Product> {
    let source = products::app_source("tier2-text");
    product_for(options, "tier2-text", &source, Own::Tier2, false)
}

/// Build any app whose plan the incremental core admits whole, on the core.
pub fn build_app_core(options: Options, app: &str) -> Result<Product> {
    build_app_core_from(options, app, &products::app_source(app))
}

/// Build any app source whose plan the incremental core admits whole, on the core.
pub fn build_app_core_from(options: Options, app: &str, source: &Path) -> Result<Product> {
    product_for(options, app, source, Own::Core, false)
}

/// Link an app selected by source path, preserving the identity declared in app.json.
pub fn build_path(options: Options, app: &str, source: &Path, core: bool) -> Result<Product> {
    options.link_standalone(app, source, BuildAction::LinkPath { core, out: None })
}

/// Require an explicit identity for a standalone Simulator app.
pub fn build_simulator_app(app: &str, source: &Path) -> Result<Product> {
    Options::release(true).link_standalone(app, source, BuildAction::LinkSimulatorApp)
}

/// The paired build of any app on the current engine using the core product's own recipe.
#[doc(hidden)]
pub fn build_app_core_seed(options: Options, app: &str) -> Result<Product> {
    let source = products::app_source(app);
    product_for(options, app, &source, Own::Seed, false)
}

/// Build the stampable unsigned physical-device development host (`dev-device`,
/// `PLATFORM_IOS = 2`) on `engine/core` with `StyleColumn::Ios`, live clock, and
/// unconditional `URLSession` transport, compiled without `-D RESIDENT` (LLP 1242 D2.2).
pub fn build_dev_device() -> Result<Product> {
    hello(Options::development(false), Own::DynamicCore, false)
}

/// The pair linked again for a device with the host's launch mark compiled in, the core
/// first: release products under identifiers of their own, unsigned. The shipping pair
/// links none of it.
pub fn build_observed_pair() -> Result<[Product; 2]> {
    let device = Options::release(false);
    Ok([
        hello(device, Own::Core, true)?,
        hello(device, Own::Seed, true)?,
    ])
}

impl Selected {
    pub(super) fn for_build(action: &BuildAction<'_>, development: bool) -> Self {
        Self {
            development,
            ..Self::of(action)
        }
    }

    pub(super) fn of(action: &BuildAction<'_>) -> Self {
        let (own, observed) = match action {
            BuildAction::ModuleHost(..) => (Some(Own::DynamicCore), false),
            BuildAction::LinkPath { core: true, .. } | BuildAction::LinkSimulatorApp => {
                (Some(Own::Core), false)
            }
            BuildAction::LinkOwn(own) => (Some(*own), false),
            BuildAction::LinkObserved(own) => (Some(*own), true),
            #[cfg(test)]
            BuildAction::ListSwift(build, _) => return Self::of(build),
            _ => (None, false),
        };
        Self {
            own,
            module_host: matches!(action, BuildAction::ModuleHost(..)),
            observed,
            stress_lab: own == Some(Own::Tier2),
            quick: matches!(action, BuildAction::ModuleHost(_, true)),
            ..Self::default()
        }
    }

    /// An app with a collection links the origin archives, also where its action names the core.
    pub(super) fn leave_core(&mut self, manifest: &contract::Manifest) -> Result<()> {
        if self.watch_state.is_some() {
            manifest.admit_watch_sync(true)?;
        }
        self.own = None;
        Ok(())
    }

    /// Whether the product builds on the incremental core.
    pub(super) fn is_core(&self) -> bool {
        self.module_host || matches!(self.own, Some(Own::Core | Own::Tier2))
    }

    /// Whether the product links only its plan's record.
    pub(super) fn is_record(&self) -> bool {
        self.own == Some(Own::Core) && !self.module_host
    }

    /// Whether the product selects the Tier-2 inline text stack (`LLP 1186.003` D4).
    pub(super) fn is_tier2(&self) -> bool {
        self.own == Some(Own::Tier2)
    }

    fn uses_local_provider(&self, plan: &exact_plan::Plan) -> bool {
        (!self.account_files && native_views::local::has_calls(plan))
            || native_views::local::has_views(plan)
    }

    pub(super) fn select_vector_features(&mut self, plan: &exact_plan::Plan) {
        use exact_schema::NodeType::{SvgClipPath, SvgLinearGradient, SvgMask, SvgRadialGradient};
        for node in plan.nodes.iter() {
            match exact_schema::NodeType::from_wire(node.node_type) {
                Some(SvgClipPath | SvgMask) => self.config.uikit.vector_clips = true,
                Some(SvgLinearGradient | SvgRadialGradient) => {
                    self.config.uikit.vector_gradients = true
                }
                _ => {}
            }
        }
    }

    pub(super) fn select_app_providers(
        &mut self,
        plan: &exact_plan::Plan,
        manifest: &serde_json::Value,
        standalone: bool,
    ) -> std::result::Result<(), String> {
        self.select_vector_features(plan);
        self.config.timer_delays = crate::selection::timer_delays(plan, self.config.any_expression);
        self.config.destructive_button = exact_core_link::plan_uses_destructive_button(plan);
        self.config.button_hints = selection::control_hints(plan);
        self.config.access_options = exact_core_plan::access_options(plan);
        self.config.uikit.list_rotors = exact_core_plan::list_rotors(plan);
        self.config.accessibility_actions = exact_core_plan::accessibility_actions(plan);
        self.config.uikit.access_focus = selection::accessibility_focus(plan);
        self.config.focus_pairs = plan.reads_focus_pairs();
        self.config.uikit.access_disabled = selection::access_disabled(plan);
        self.config.show_picker = super::sharing::uses_show_picker(plan);
        self.config.uikit.url_results = exact_apple_stamp::classify::url_results(plan);
        reject_if!(standalone && self.own == Some(Own::Seed) && self.config.uikit.url_results =>
            "canOpenURL and openURL(url, id) require a UIKit archive with URL results. Build with core.".into());
        reject_if!(standalone && self.own == Some(Own::Seed) && self.config.show_picker =>
            "showPicker requires a per-app UIKit archive. Build with core instead of core-seed.".into());
        self.config.uikit.shared_elements = exact_core_plan::shared_elements(plan);
        let per_app = standalone && !matches!(self.own, Some(Own::Seed | Own::DynamicCore));
        self.config.uikit.date_metrics = per_app && exact_apple_stamp::kinds::date_button(plan);
        self.config.uikit.button_metrics =
            self.config.uikit.date_metrics || per_app && super::button_metrics::sized(plan);
        self.config.uikit.remote_tab_icons =
            per_app && exact_core_link::native_tabs(plan, true).remote_icons;
        self.config.playback =
            crate::admit::playback(plan, manifest, per_app).map_err(|(_, message)| message)?;
        self.config.clipboard_writer = super::clipboard::select(plan, manifest, standalone)?;
        use exact_module_schema::local::{clipboard, sanitizes_clipboard};
        self.config.clipboard_html = [clipboard::WRITE_HTML, clipboard::WRITE_PNG]
            .into_iter()
            .any(|call| sanitizes_clipboard(plan, call));
        let tasks = manifest["background_tasks"].as_array();
        self.background_tasks =
            self.activity_presses || tasks.is_some_and(|entries| !entries.is_empty());
        self.module_tasks =
            tasks.is_some_and(|entries| entries.iter().any(|task| task["kind"] == "module"));
        reject_if!(self.background_tasks && !per_app =>
            "background_tasks and the press of live_activities require a per-app standalone UIKit product with ExactBackgroundAdapter linked".into());
        if let Some((_, message)) = exact_apple_stamp::classify::unlinked_wakelock(plan) {
            reject_if!(!standalone => message.into());
            self.config.wakelock = true;
        }
        if let Some((_, message)) = exact_apple_stamp::classify::unlinked_sounds(plan) {
            reject_if!(!per_app => message.into());
            self.config.sounds = true;
        }
        if let Some((_, message)) = exact_apple_stamp::classify::unlinked_reader(plan) {
            reject_if!(!per_app => message.into());
            self.config.reader = true;
            self.config.reader_selection = exact_core_link::reader::selection(plan);
            self.config.reader_links = !reader::listeners(plan, EventKind::Navigate).is_empty();
            self.config.reader_place = !reader::listeners(plan, EventKind::Scroll).is_empty()
                || reader::opens_at_a_place(plan);
            self.config.document_commands = exact_core_plan::document_commands_required(plan);
        }
        if let Some((_, message)) = exact_apple_stamp::classify::unlinked_field_decorations(plan) {
            reject_if!(!per_app => message.into());
            self.config.field_decorations = true;
        }
        if let Some((_, message)) = exact_apple_stamp::classify::unlinked_atom_faces(plan) {
            reject_if!(!per_app => message.into());
            self.config.inline_atoms = true;
            self.config.atom_press = exact_core_plan::atom_press(plan);
        }
        if let Some((_, message)) = exact_apple_stamp::classify::tier2_atom_faces(plan) {
            reject_if!(self.is_tier2() => message.into());
        }
        if let Some((_, message)) = exact_apple_stamp::classify::unlinked_orientationlock(plan) {
            reject_if!(!per_app => message.into());
            self.config.uikit.orientationlock = true;
        }
        let hatches = self.packages.has_hatches() || selection::scroll_edge_bar(plan);
        self.config.uikit.hatches = hatches;
        reject_if!(hatches && !per_app =>
            "UIKit element hatches require a per-app standalone UIKit archive".into());
        let screen = self.config.wakelock || self.config.uikit.orientationlock;
        if (!standalone || self.config.queries.is_none())
            && !self.config.uikit.remote_tab_icons
            && !self.config.playback.needs_own_app()
            && self.config.data_actor.is_empty()
            && (!standalone || self.config.event_streams.is_empty())
            && !self.uses_local_provider(plan)
            && !self.config.field_decorations
            && !self.config.inline_atoms
            && !hatches
            && !(standalone && self.config.clipboard_writer)
            && !(per_app && (self.config.show_picker || self.config.uikit.url_results))
            && !(standalone && self.config.geometry_observers)
            && !(standalone && (self.config.list_selection || self.config.list_pins))
            && !screen
            && !self.background_tasks
            && !self.config.sounds
            && !self.config.reader
            && !(per_app && self.config.timer_delays)
            && !self.config.uikit.button_metrics
            && !(per_app && exact_core_plan::max_zoom(plan))
            && !(per_app && exact_core_plan::text_language(plan))
            && !(per_app && exact_core_plan::inset::inset_clip(plan))
            && !(per_app && exact_core_plan::text_size_limit(plan))
        {
            return Ok(());
        }
        match self.own {
            None => self.own = Some(Own::Core),
            Some(Own::Core | Own::Tier2) => {}
            Some(Own::DynamicCore) if self.module_host => {}
            Some(Own::Seed | Own::DynamicCore) => {
                return Err(
                    "Swift providers require a per-app core or Tier-2 UIKit archive".into(),
                );
            }
        }
        Ok(())
    }

    pub(super) fn configure_plan_providers(
        &mut self,
        plan: &exact_plan::Plan,
        manifest: &serde_json::Value,
        (has_canvas, resident, origin): (bool, bool, bool),
    ) -> Result<()> {
        reject_if!(has_canvas && self.watch_state.is_some() =>
            "An iOS app with its own Canvas drawer cannot sync watch state. Remove watch.sync from app.json or remove the drawer.".into());
        super::native_views::configure(&mut self.packages, has_canvas, resident)?;
        if self.module_host {
            self.packages.enable_installed_abi();
        }
        self.config.apple_backdrop =
            super::scene_headers::holds_backdrops(plan, self.links_every_reader(resident));
        self.config.popover_side =
            resident || self.is_dynamic_core() || selection::popover_side(plan);
        self.config.modal_panels =
            resident || self.is_dynamic_core() || selection::modal_panels(plan);
        self.config.text_popover =
            resident || self.is_dynamic_core() || selection::text_popover(plan);
        self.config.popover_anchor =
            resident || self.is_dynamic_core() || selection::popover_anchor(plan);
        self.config.popover_rect =
            resident || self.is_dynamic_core() || selection::popover_rect(plan);
        self.config.shared_labels =
            resident || self.is_dynamic_core() || selection::shared_labels(plan);
        self.config.scroll_zoom =
            resident || self.is_dynamic_core() || exact_core_plan::max_zoom(plan);
        self.config.scroll_clip =
            resident || self.is_dynamic_core() || exact_core_plan::scroll_clip_margin(plan);
        self.config.box_edges = resident || self.is_dynamic_core() || selection::box_edges(plan);
        self.config.background_layers =
            resident || self.is_dynamic_core() || selection::background_layers(plan);
        let choice = exact_apple_stamp::classify::unlinked_pane_choice(plan);
        self.config.pane_choice = resident || self.is_dynamic_core() || choice.is_some();
        self.config.uikit.positions = !has_canvas && !resident && keyed_translation(plan);
        self.config.uikit.resource_usage =
            self.links_every_reader(resident) || selection::resource_usage(plan);
        if has_canvas || origin {
            if let Some((_, message)) = selection::unlinked_file_drops(plan) {
                return Err(message.into());
            }
        }
        let app_host = !resident && !origin && !has_canvas;
        reject_if!(!app_host && self.uses_local_provider(plan) =>
            "Local Swift providers require a standalone UIKit app".into());
        let standalone = app_host && !self.config.worlds;
        if let Some((_, message)) = exact_apple_stamp::classify::unlinked_list_pins(plan) {
            reject_if!(!(standalone || origin) || matches!(self.own, Some(Own::Seed | Own::DynamicCore)) => message.into());
            self.config.list_pins = true;
        }
        if let Some((_, message)) = exact_apple_stamp::classify::unlinked_list_selection(plan) {
            reject_if!(!(standalone || origin) || matches!(self.own, Some(Own::Seed | Own::DynamicCore)) => message.into());
            self.config.list_selection = true;
        }
        if let Some((_, message)) = exact_apple_stamp::classify::unlinked_geometry(plan) {
            reject_if!(!(standalone || origin) || matches!(self.own, Some(Own::Seed | Own::DynamicCore)) => message.into());
            self.config.geometry_observers = true;
        }
        if let Some((_, message)) = choice {
            reject_if!(!standalone => message.into());
        }
        self.select_app_providers(plan, manifest, standalone)
            .map_err(Into::into)
    }

    pub(super) fn native_inputs(&self, native_hints: bool, worker: bool) -> bool {
        self.config.geometry_observers || (native_hints && !worker)
    }

    pub(super) fn link_intersections(&self, swift: &mut String, worker: bool) {
        if self.config.geometry_observers {
            swift.push_str(&format!(
                "let observerDisplayNoneMask: UInt32 = {}\n",
                exact_scene::state::DISPLAYNONE
            ));
            swift.push_str(include_str!("../../../scene/GeometryObservers.swift"));
            swift.push_str(include_str!("../../../swift/Intersections.swift"));
            swift.push_str(if worker {
                "func geometryCanDefer(_ scene: Snapshot) -> Bool { scene.authority != nil }\n"
            } else {
                "func geometryCanDefer(_ scene: Snapshot) -> Bool { false }\n"
            });
        }
    }

    pub(super) fn select_session_archive(
        &self,
        plan: Option<&exact_plan::Plan>,
        dedicated_base: bool,
        ibex_carrier: bool,
        development_app: Option<&Path>,
    ) -> (bool, Option<SessionArchive>) {
        let dedicated = self.is_some() || dedicated_base;
        let archive = plan
            .filter(|_| !dedicated)
            .and_then(|plan| SessionArchive::for_plan(plan, ibex_carrier, development_app));
        (dedicated, archive)
    }

    /// Auto-promotes an ordinary or core product to Tier-2 inline text (`LLP 1186.003` D1)
    /// without attaching the demo Stress Lab overlay.
    pub(super) fn promote_tier2(&mut self) -> bool {
        if matches!(self.own, None | Some(Own::Core)) {
            self.own = Some(Own::Tier2);
            return true;
        }
        false
    }

    /// Whether to link the interactive benchmark & Stress Lab overlay (`apps/tier2-text`).
    pub(super) fn has_tier2_stress_lab(&self) -> bool {
        self.is_tier2() && self.stress_lab
    }

    pub(super) fn set_tools(&mut self, tools: Option<widgets::tools::Tools>) {
        if tools.is_some() {
            self.own.get_or_insert(Own::Core);
            self.config.uikit.app_intents = true;
        }
        self.tools = tools;
    }

    /// Selects `exact_apple_world` on a core product when the app declares `worlds`.
    pub(super) fn set_worlds(&mut self, worlds: bool) {
        self.config.worlds = worlds;
        if worlds && self.own.is_none() {
            self.own = Some(Own::Core);
        }
    }

    /// Compiles the launch mark's report into the observed link and `GlyphTextView.swift`
    /// into a Tier-2 product, and into no other.
    pub(super) fn mark(&self, sources: &mut Vec<PathBuf>) {
        sources.swift(self.observed, "swift/LaunchMark");
        if self.is_tier2() {
            sources.push(root().join("apple/selection/GlyphLayout.swift"));
            sources.push(root().join("apple/selection/GlyphInks.swift"));
            sources.push(root().join("apple/swift/GlyphTextView.swift"));
            let holds = |file: &PathBuf| file.ends_with("selection/InlineControls.swift");
            let controls = sources.iter().any(holds);
            sources.swift(controls, "selection/GlyphControls");
            sources.swift(self.has_tier2_stress_lab(), "tests/swift/Tier2StressLab");
        }
    }

    /// Extra Apple frameworks and link-time invariants required by an opt-in product
    /// (`CoreText` for Tier-2 text; `_exact_snapshot_admits_canvas` for Canvas/World).
    pub(super) fn link_frameworks(&self, canvas: bool, has_engine: bool, args: &mut Vec<String>) {
        if self.is_tier2() {
            args.extend(swift_args("-framework", ["CoreText", "CoreFoundation"]));
        }
        if has_engine && (canvas || self.config.worlds) {
            args.extend(swift_args(
                "-Xlinker",
                ["-u", "_exact_snapshot_admits_canvas"],
            ));
        }
    }

    pub(super) fn apply_plist(&self, opts: &mut exact_apple_stamp::plist::PlistOptions) {
        self.packages.apply_plist(opts);
        if self.config.playback.background || self.config.playback.picture {
            opts.add_background_modes(["audio".into()]);
        }
    }

    /// The property list, which names an observed link's product to the mark it reports: a
    /// signed bundle keeps that name under any identifier.
    pub(super) fn named(&self, plist: String) -> String {
        match self.own.filter(|_| self.observed) {
            Some(own) => plist.replace(
                "</dict></plist>",
                &format!(
                    "<key>ExactObserved</key><string>{}</string></dict></plist>",
                    &own.suffix(false)[1..]
                ),
            ),
            None => plist,
        }
    }

    /// Whether the product links a session archive of its own, outside the catalogue.
    pub(super) fn is_some(&self) -> bool {
        self.own.is_some()
    }

    pub(super) fn is_dynamic_core(&self) -> bool {
        self.own == Some(Own::DynamicCore)
    }

    pub(super) fn vector_data(
        &self,
        plan: &exact_plan::Plan,
        resident: bool,
        canvas: bool,
    ) -> std::result::Result<Option<Vec<u8>>, String> {
        use exact_apple_stamp::vectors;
        (!canvas && (resident || self.is_dynamic_core() || vectors::needed(plan)))
            .then(|| vectors::bake(plan))
            .transpose()
    }

    pub(super) fn simulator_checks(&self, options: Options) -> bool {
        options.simulator && !self.module_host
    }

    pub(super) fn is_shared_host(&self) -> bool {
        self.module_host || self.is_dynamic_core()
    }

    /// Whether the host opens app plans that its link never saw. Its placeholder's plan
    /// cannot select readers, so it links every one (LLP 1242 D4).
    pub(super) fn links_every_reader(&self, resident: bool) -> bool {
        resident || self.is_dynamic_core()
    }

    fn fixed_text_root(&self, plan: &exact_plan::Plan) -> bool {
        !self.development
            && !self.observed
            && !self.background_tasks
            && !self.packages.selected()
            // The text session has no part of any feature that the app or its host selects.
            && self.config == CoreArchivePlan::default()
            && CoreArchivePlan::fixed_text_root(plan)
    }

    pub(super) fn base_session(&mut self, plan: &exact_plan::Plan) -> &'static str {
        self.text_root = self.fixed_text_root(plan);
        if self.text_root || self.is_record() {
            "session"
        } else {
            // Transport exports the general session. Without a request entry
            // the linker strips the carrier.
            "transport"
        }
    }

    pub(super) fn select_plan_updates(&mut self, updates: bool, ibc: Option<&[u8]>) {
        if let Some(links) = &mut self.links {
            select_code(links, updates, ibc);
        }
    }

    pub(super) fn select_haptic_commands(
        &mut self,
        plan: &exact_plan::Plan,
        hooks: &swift_hooks::SwiftHooks,
    ) -> bool {
        let needed = exact_core_plan::haptic_commands_required(plan)
            || self.is_dynamic_core()
            || hooks.resident
            || hooks.delivery != swift_hooks::DeliveryHooks::None;
        self.config.worker_haptics = hooks.worker_engine && needed;
        needed
    }

    /// What names the product apart from the default one; nothing for the default.
    pub(super) fn suffix(&self) -> &'static str {
        self.own.map_or("", |own| own.suffix(self.observed))
    }

    /// For a product on the core, the links generated for its plan and its registry in
    /// place of the current engine's: no link registry, since the links are compiled into
    /// the engine, and no routed entries. In the registry's place the host passes null for
    /// a session that opens its root at creation, and a word the session never reads for
    /// one whose first open is the host's. A plan the core does not admit whole is
    /// refused by the keys it lacks. Any other product keeps what it has.
    pub(super) fn register(
        &mut self,
        plan: &exact_plan::Plan,
        map: Option<&contract::SourceMap>,
        router: bool,
        images: bool,
        native_hints: bool,
        scene_admission: bool,
        header: &mut String,
        registry: &mut String,
    ) -> Result<()> {
        self.config.switch_control = exact_core_plan::needs_switch(plan);
        self.config.system_spacing = exact_core_plan::needs_system_spacing(plan);
        self.config.lossless_changes = exact_core_plan::lossless_changes(plan);
        self.config.shared_streams = exact_core_plan::shares_streams(plan);
        self.config.uikit.scroll_drag_end = crate::selection::scroll_drag_end(plan);
        self.config.snap_changes = exact_core_plan::snap_changes(plan);
        self.config.swipe_toggles = exact_core_plan::presentation::has_swipe_toggles(plan);
        self.config.uikit.grouped_rows = exact_core_plan::presentation::has_grouped_rows(plan);
        self.config.uikit.tile_reorder = exact_core_plan::lists::uses_tile_reorder(plan);
        self.config.uikit.section_reorder = exact_core_plan::lists::uses_section_reorder(plan);
        self.config.uikit.section_rows = exact_core_plan::lists::windows_sections(plan);
        if !self.text_root && !matches!(self.own, Some(Own::Core | Own::Tier2 | Own::DynamicCore)) {
            return Ok(());
        }
        self.config.images = images;
        // The shared text session holds the links of a fixed text.
        if matches!(self.own, Some(Own::Core | Own::Tier2)) && !self.text_root {
            self.config.markdown_runs = crate::selection::markdown_labels(plan);
            self.config.control_label = crate::selection::control_label(plan);
            self.config.select_control = exact_core_link::plan_uses_select(plan);
            self.config.search_tokens = exact_core_plan::search_tokens(plan);
            self.config.live_options = exact_core_plan::select_mounts(plan).next().is_some();
            self.config.uikit.key_routes = crate::selection::window_keys(plan);
            self.config.uikit.pointer_events = exact_core_plan::pointer_events(plan);
            self.config.uikit.pointer_samples = plan.names_samples();
            self.config.uikit.context_events = crate::selection::context_events(plan);
            self.config.bundle_version = exact_core_plan::host_facts::reads_bundle_version(plan);
            self.config.localized = exact_origin_state::time::reads_region(plan);
            self.config.wall_clock = crate::selection::reads_wall_clock(plan);
            self.config.uikit.page = exact_core_plan::host_facts::reads_window_visibility(plan);
            self.config.uikit.activities = exact_core_plan::uses_activities(plan);
            self.config.root_settings = plan.root_settings_required();
            self.config.shared_settings =
                self.config.root_settings && publication::supports_multiple_scenes(plan);
            self.config.uikit.later_rows = exact_core_plan::lists::opens_long_pages(plan);
            let mut gaps = exact_core_link::ProductGaps::default();
            self.config.development = self.development;
            let links = self.config.emit_links(
                plan,
                self.is_tier2(),
                native_hints.then_some(scene_admission),
                &mut gaps,
            );
            self.links = Some(links.map_err(|reason| {
                let failure = map.and_then(|map| crate::admit::paint_failure(plan, map, &gaps));
                let message =
                    format!("the incremental core does not admit this plan whole: {reason}");
                failure.unwrap_or_else(|| Failure::finding(message, &build_fix("device")))
            })?);
            if !self.development && !self.config.worlds {
                let any = self.config.any_expression;
                self.delivery = Some(delivery::LinkedValues::collect(plan, images, any)?);
            }
        }
        header.clear();
        if self.is_tier2() {
            header.push_str(swift_hooks::TIER2_TEXT_C_HEADER);
            if self.config.uniform {
                header.push_str("#include \"Uniform.h\"\n");
            }
            if self.has_tier2_stress_lab() {
                header.push_str(swift_hooks::TIER2_STRESS_LAB_C_HEADER);
            }
        }
        let entries = if router {
            ""
        } else {
            "extension SessionView { func presentEntries() throws {} }\n"
        };
        let image_shims = if images { CORE_IMAGE_SHIMS } else { "" };
        *registry = format!("import UIKit\n{OPENS}\n{entries}{image_shims}");
        // A fixed label has no commands, callbacks or changing links.
        if self.text_root {
            registry.push_str(
                r"struct FixedTextPublication {
  var sequence: UInt64 { get { 0 } set {} }
  var unapplied: Bool { get { false } set {} }
  var failure: String? { get { nil } set {} }
}
func initialPublication(_: SessionView.Type) -> FixedTextPublication { .init() }
@inline(__always) func fixedTextRoot(_: SessionView) -> Bool { true }
",
            );
        }
        Ok(())
    }

    pub(super) fn emit_wall_clock(
        &self,
        (archive, canvas): (Option<SessionArchive>, Option<canvas::Configuration>),
        worker: bool,
        header: &mut String,
        registry: &mut String,
    ) {
        if self.config.wall_clock
            || self.is_dynamic_core()
            || archive.is_some_and(|a| a.wall_clock)
            || canvas.is_some_and(|c| c.wall_clock)
        {
            link_wall_clock(header, registry, worker, false);
            let localized = self.config.localized
                || self.is_dynamic_core()
                || archive.is_some_and(|a| a.localized)
                || canvas.is_some_and(|c| c.localized);
            *registry += "@MainActor private var wallClockNotifications: [Notification.Name] { [UIApplication.significantTimeChangeNotification, .NSSystemTimeZoneDidChange";
            if localized {
                *registry += ", NSLocale.currentLocaleDidChangeNotification";
            }
            *registry += "] }\n";
            *registry += include_str!("../../../swift/WallClock.swift");
        }
    }

    /// Wire `exact_images_sizes` for a core product with images to the session or captured
    /// archive's real `image_sizes` entry instead of a no-op stub (`LLP 1224.000` D2).
    pub(super) fn emit_image_sizes(
        &self,
        selected_inputs: Option<captured_inputs::CapturedInputs>,
        worker_engine: bool,
        header: &mut String,
        registry: &mut String,
    ) {
        return_if!(!self.config.images);
        let prefix = CapturedInputs::session_prefix(selected_inputs, worker_engine);
        let symbol = format!("{prefix}image_sizes");
        *header += &format!(
            "bool {symbol}(void *, const ExactSceneNaturalImageSize *, size_t, const uint8_t *, size_t);\n"
        );
        *registry += &format!("let exact_images_sizes = {symbol}\n");
    }

    pub(super) fn ios_plan(
        &self,
        development: bool,
        (catalogue, target, piece): (&str, &str, &str),
        host_requires_std: bool,
    ) -> CoreArchivePlan {
        CoreArchivePlan {
            target: target.into(),
            development,
            quick: development && target.ends_with("-sim"),
            catalogue: catalogue.into(),
            piece: piece.into(),
            tier2: self.is_tier2(),
            tier2_stress_lab: self.has_tier2_stress_lab(),
            text_root: self.text_root,
            host_requires_std,
            app_modules: self.packages.calls,
            app_module_views: self.packages.local_views(),
            bundle_version: self.config.bundle_version || self.config.uikit.delivery_check,
            ..self.config.clone()
        }
    }

    /// The uniform renderer's object, for an app that chooses it.
    pub(super) fn uniform_archive(
        &self,
        out: &Path,
        options: Options,
        (catalogue, target, piece): (&str, Option<&str>, &str),
        minimum_os: &str,
    ) -> Result<Option<PathBuf>> {
        let Some(target) = target.filter(|_| self.config.uniform) else {
            return Ok(None);
        };
        let plan = self.ios_plan(options.development, (catalogue, target, piece), false);
        let release = !options.development;
        super::uniform_archive(&plan, minimum_os, release, out).map(Some)
    }

    /// The archive the product links: its own session archive, built in its directory, or
    /// for every other product the catalogue's `piece` under `prebuilt`.
    pub(super) fn archive(
        &self,
        out: &Path,
        options: Options,
        prebuilt: &Path,
        (catalogue, target, piece): (&str, &str, &str),
        host_requires_std: bool,
    ) -> Result<PathBuf> {
        match self.own {
            Some(Own::DynamicCore) => dynamic_archive(out, options, (catalogue, piece), self),
            Some(_) => {
                let plan = self.ios_plan(
                    options.development,
                    (catalogue, target, piece),
                    host_requires_std,
                );
                let archive = build_target_core_archive(out, &plan, self.links.as_deref())?;
                #[cfg(unix)]
                if self.delivery.is_some() {
                    let deps = fs::read_to_string(archive.with_extension("d"))?;
                    let source = out.join("core-links.rs");
                    reject_if!(!catalogue::dependencies(&deps)?.any(|p| p == source)
                        || fs::read_to_string(source).ok() != self.links =>
                        "The archive did not compile the selected evaluator and styles. Rebuild without Cargo overrides.".into());
                }
                Ok(archive)
            }
            None => Ok(prebuilt.join(format!(
                "{catalogue}/{target}/release/libexact_apple_{piece}.a"
            ))),
        }
    }
}

/// What a core product's host passes where another product passes its link registry.
const OPENS: &str = "func appLinks(_ openAtCreation: Bool = true) -> UnsafeMutableRawPointer? { openAtCreation ? nil : UnsafeMutableRawPointer(bitPattern: 1) }";

/// Core products with images publish `ImageSource` and `ImageStyle` directly through the
/// primary scene tables, so `ImageHost.swift` reads sources from `exact_snapshot_side_text`
/// without linking the companion image archive.
pub(super) const CORE_IMAGE_SHIMS: &str = "\
func exact_images_snapshot_source(_ raw: UnsafeRawPointer?, _ id: UInt32, _ count: UnsafeMutablePointer<Int>?) -> UnsafePointer<UInt8>? {
  exact_snapshot_side_text(raw, SceneTable.imagesource.rawValue, UInt64(id), count)
}
";

/// A host that accepts replacement bytecode needs the full native prelude.
pub fn select_code(links: &mut String, updates: bool, ibc: Option<&[u8]>) {
    if updates {
        exact_core_link::enable_plan_updates(links);
    } else if let Some(ibc) = ibc {
        links.push_str(&exact_js_ibex::links::for_module(ibc));
    }
}

/// Bind the wall clock refresh entry to the object that owns this session's engine.
pub fn link_wall_clock(header: &mut String, swift: &mut String, worker: bool, origin: bool) {
    let owner = match (origin, worker) {
        (true, _) => "origin_view",
        (_, true) => "worker",
        _ => "session",
    };
    let entry = format!("exact_{owner}_refresh_wall_clock");
    *header += &format!("bool {entry}(void *);\n");
    *swift += &format!("let refreshSessionWallClock = {entry}\n");
}

#[cfg(test)]
#[path = "core_product_tests.rs"]
mod tests;
#[cfg(test)]
pub(super) use tests::{command, registered_product};

#[cfg(test)]
#[path = "menu_hooks_tests.rs"]
mod menu_hooks_tests;

#[cfg(test)]
#[path = "orientationlock_tests.rs"]
mod orientationlock_tests;

#[cfg(test)]
#[path = "audio_tests.rs"]
mod audio_tests;

#[cfg(test)]
#[path = "beside_drawing_tests.rs"]
mod beside_drawing_tests;

#[cfg(test)]
#[path = "hatches_tests.rs"]
mod hatches_tests;
