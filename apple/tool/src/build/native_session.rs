//! Build-time bindings for a UIKit host that owns a clocked, shown-input session.
//!
//! Use the product builder when Exact owns your app. Use this emitter when you
//! already link `exact_clock_shown_create_styled_inputs_dialogs`. Your bridge
//! supplies that constructor, styled measurement and dialog entries. Your app
//! supplies its launch screen (`LaunchScreen`), session view (including
//! `controlPress(_:value:)`), registry and transport.
//!
//! Declare the presenters that you link. The emitter refuses a plan that needs one you
//! did not declare. It neither binds nor refuses a presenter that [Host] has no method
//! for, such as a select, slider, switch, picker, video or motion. Your host admits only
//! plans without them, observes wall-clock changes if a plan reads the time, and checks
//! the final link. It refuses `format`, since it does not bind the Markdown editor.
//!
//! Compile the presenters with [Bindings::required_sources] and
//! [Bindings::required_flags]. For a plan with drawings, embed [Bindings::vectors] as
//! `vectors.bin` and select the vector catalogue in the session archive and scene headers.
//!
//! ```
//! # fn example(plan: &exact_plan::Plan) -> exact_apple_tool::Result<()> {
//! use exact_apple_tool::build::native_session::Host;
//! let bindings = Host::default().field().native_hints().command_drain().emit(plan)?;
//! # Ok(())
//! # }
//! ```

use super::captured_inputs::{self, CapturedInputs, DialogEntries, FieldEntries, LinkSelection};
use super::core_product::Selected;
use super::sharing::{self, Commands};
use super::swift_flags::*;
use super::swift_hooks::{self, swift as link_or, SwiftHooks, GESTURE_BRIDGE_C_HEADER};
use super::swift_link::{self, SwiftFlags};
use super::{haptics, strings, SwiftFiles};
use crate::{selection, Failure, Result};
use exact_plan::{
    EventKind::{Change, Hover, Input, Keyup},
    Plan,
};
use std::path::{Path, PathBuf};

/// The session services and UIKit implementations linked by your host.
/// The default declares none and keeps Exact's fallback for each.
#[derive(Default)]
#[must_use]
pub struct Host {
    hooks: SwiftHooks,
    links: LinkSelection,
    command_drain: bool,
    title_sizing: bool,
}

/// Generated source for the host's build.
#[must_use]
#[non_exhaustive]
pub struct Bindings {
    /// Append these declarations to your bridging header.
    pub header: String,
    /// The baked UIKit drawings for the bundle, absent when the plan has none.
    pub vectors: Option<Vec<u8>>,
    /// Compile this file alongside your session view and registry.
    pub swift: String,
    /// Include these C declarations where the gesture bridge sees them.
    /// Empty unless the host links gestures.
    pub gesture_header: &'static str,
    /// Compile these SDK files with the presenters you declare, each once.
    pub required_sources: Vec<PathBuf>,
    /// Pass these arguments to `swiftc`. They define what the declared presenters and the
    /// plan select in the SDK files, such as `FIELD_POLICY`.
    pub required_flags: Vec<String>,
    /// Build your session archive with these `--cfg` names. They add the fields to its rows that
    /// `required_flags` adds in C, and the two sizes have to be equal.
    pub required_cfgs: Vec<&'static str>,
}

/// A capability of [Host]: whether the plan or another presenter needs it, whether the
/// host declares it, and what to link for it.
struct Need {
    needed: bool,
    declared: bool,
    method: &'static str,
    link: &'static str,
}

macro_rules! needs {
    ($need:ident, $host:ident;
     $($name:ident $(($needed:expr, $declared:expr))? => $link:literal),+ $(,)?) => {
        [$(needs!(@row $need $host $name $link $($needed, $declared)?)),+]
    };
    (@row $need:ident $host:ident $name:ident $link:literal) => {
        needs!(@row $need $host $name $link $need.$name, $host.$name)
    };
    (@row $need:ident $host:ident $name:ident $link:literal $needed:expr, $declared:expr) => {
        Need { needed: $needed, declared: $declared, method: stringify!($name), link: $link }
    };
}

macro_rules! capabilities {
    (($record:ident) $($name:ident => $description:literal),+ $(,)?) => {
        $(#[doc = $description]
        pub fn $name(mut self) -> Self {
            self.$record.$name = true;
            self
        })+
    };
}

impl Host {
    /// Link ExactTitleSurface and its SwiftUI view for a single wrapping title.
    /// Publish the resolved UILabel after each applied scene, including Dynamic Type changes.
    pub fn title_sizing(mut self) -> Self {
        self.title_sizing = true;
        self
    }

    /// Acknowledge host commands even when the initial plan has none.
    pub fn command_drain(mut self) -> Self {
        self.command_drain = true;
        self
    }

    /// Link `LayoutPan.swift`, which sends a layout pan directly to the session.
    pub fn layout_pan(mut self) -> Self {
        self.hooks.layout_pan = Some(Default::default());
        self
    }

    capabilities! {(links)
        reports => "Report list scrolls and renewals to this session.",
        navigation => "Bind the C entries for windows, owners and navigation. Your host supplies the Swift that calls them.",
    }
    capabilities! {(hooks)
        appearance => "Use the scene's styled controls and boxes.",
        heading => "Use native headings.",
        text_styles => "Link the TEXT_STYLES implementation.",
        typography => "Use TypographyLabel for text.",
        button => "Use native buttons. [Native hints](Self::native_hints) supply authored face overrides.",
        field => "Compile Field.swift and KeyboardHost.swift.",
        padded_fields => "Use InsetTextField for fields with padding or borders.",
        spaced_fields => "Draw the letter spacing of one-line fields.",
        field_input => "Deliver edits from [fields](Self::field).",
        field_keys => "Link hardware keys, including capture and bubble handlers.",
        textarea => "Use native text areas.",
        growing_textarea => "Use GrowingTextArea for [text areas](Self::textarea).",
        native_hints => "Link NATIVE_HINTS and the synchronous decision entries for presenters that call nativeInput.",
        images => "Use the host's image views. Your bridge supplies the `exact_images` entries.",
        material => "Use native material effects.",
        box_shadow => "Paint box shadows.",
        transform => "Apply native transforms.",
        hover => "Install the hover receiver.",
        visual_effects => "Paint opacity and other native appearances.",
        test_identifiers => "Bind test identifiers to this session.",
        scene_content => "Mount the host's scene content.",
        accessibility => "Use native accessibility.",
        row_recycle => "Reuse native list rows.",
        scroll => "Use native scroll views.",
        scroll_touch => "Use scroll touch handling.",
        viewport => "Send viewport samples.",
        fold_env => "Use the host's fold environment.",
        clock => "Wake the view for session deadlines.",
        alerts => "Use native alerts.",
        apple_backdrop => "Draw the `::backdrop` of a dialog that [alerts](Self::alerts) presents. The rows of your session archive hold it when you build the archive with [Bindings::required_cfgs].",
        gestures => "Compile GestureBridge.swift. Boxes without paint receive touches through [appearance](Self::appearance). Custom haptic resources require the product builder.",
        gesture_commits => "Deliver commits through the [gesture bridge](Self::gestures).",
    }

    /// What the plan needs from this host, and what its presenters need from each other.
    fn needs(&self, plan: &Plan) -> Result<(impl IntoIterator<Item = Need>, Commands, SwiftFlags)> {
        if selection::tab_presentation(plan) {
            return Err(Failure::check("Read `tabBarPlacement` and `isTabBarShowingSections` in a standalone app or always show the page shortcuts."));
        }
        if selection::accessory_environment(plan) {
            return Err(Failure::check(
                "Read `tabAccessoryEnvironment` in a standalone UIKit app or omit the field and use an accessory layout that fits both placements.",
            ));
        }
        if exact_core_plan::snap_changes(plan) {
            return Err(Failure::check(sharing::SNAP_CHANGE_REFUSAL));
        }
        if let Some(row) = crate::admit::keyboard_context_refusal(plan) {
            return Err(Failure::check(row.message));
        }
        if selection::scroll_drag_end(plan) {
            return Err(Failure::check(sharing::SCROLL_DRAG_END_REFUSAL));
        }
        if selection::accessibility_focus(plan) {
            return Err(Failure::check(
                "accessibilityfocuschange requires the iOS product builder to link the observer and receiver",
            ));
        }
        let mut own = Selected::default();
        own.config.apple_backdrop = super::scene_headers::holds_backdrops(plan, false);
        let host = &self.hooks;
        let mut sources = Vec::new();
        let mut need = swift_link::select_opt_in_hosts(
            plan,
            Path::new(""),
            false,
            false,
            false,
            &mut sources,
            &own,
        )?;
        need.select_gestures(plan, &own, None);
        need.gesture_commits = plan
            .nodes
            .iter()
            .any(|node| super::bridge_events(plan, &node).next().is_some());
        let commands = sharing::select(plan, false, false, false)
            .map_err(|(_, reason)| Failure::check(reason))?;
        if commands.show_picker {
            return Err(Failure::check(
                "command.showPicker requires the iOS product builder to link the native picker controls",
            ));
        }
        if commands.restart {
            return Err(Failure::check("command.restartSession requires the iOS product builder to replace the window session"));
        }
        if commands.motion_results {
            return Err(Failure::check(
                "command.motion.then requires the iOS product builder to link motion completion",
            ));
        }
        if exact_core_plan::any_command(plan, |name, _| name == "format") {
            return Err(Failure::check(
                "command.format requires the product builder, which links the Markdown editor",
            ));
        }
        let mut owner = swift_hooks::owner_policy(plan);
        need.fold_env = owner.select_geometry(plan, false, false, false);
        let dialogs = DialogEntries::for_plan(plan, false, false, false);
        let (dialog_commands, back_guards) =
            dialogs.map_or((false, false), |d| (d.commands, d.guards));
        let composition = captured_inputs::add_composition_sources(&mut sources, plan, false);
        let scheme = exact_core_link::plan_uses_set_scheme(plan);
        let length = selection::field_length(plan);
        let landmarks = selection::landmarks(plan);
        let mut flags = SwiftFlags {
            scene_admission: landmarks || scheme,
            landmarks,
            dialog_commands,
            back_guards,
            field_policy: length || selection::field_policy(plan),
            field_change: selection::field_handles(plan, Change),
            accessibility_hidden: selection::accessibility_hidden(plan),
            status_announcements: selection::status_announcements(plan),
            authored_inert: super::prebuilt::authored_inert(plan),
            box_paint: selection::emits_paint(plan),
            ..Default::default()
        };

        need.images = selection::native(plan, "Image");
        need.hover = selection::listens(plan, Hover);
        need.clock = selection::clock(plan);
        need.viewport = exact_core_plan::uses_display_corner(plan)
            || selection::viewport(plan)
            || need.fold_env
            || owner.scroll_geometry;
        need.visual_effects = selection::visual_effects(plan);
        need.test_identifiers = selection::test_identifiers(plan);
        need.row_recycle = selection::reports(plan);
        need.alerts = dialog_commands || selection::alerts(plan) || host.apple_backdrop;
        need.field_keys = selection::window_keys(plan);
        need.padded_fields = selection::field_insets(plan);
        need.spaced_fields = selection::spaced_field(plan);
        need.growing_textarea = selection::growing_textarea(plan);
        need.field_input =
            length || flags.field_change || composition || selection::field_handles(plan, Input);
        need.typography = selection::inline_paragraphs(plan) || selection::typography(plan);

        // A declared presenter brings its companions even when the plan does not use it.
        let need_or_host = |need: &SwiftHooks, has: fn(&SwiftHooks) -> bool| has(need) || has(host);
        let router = plan.router.is_some();
        need.textarea = selection::textarea(plan) || need_or_host(&need, |h| h.growing_textarea);
        need.field = commands.field
            || need_or_host(&need, |h| {
                h.textarea || h.padded_fields || h.spaced_fields || h.field_input
            });
        need.transform |= need_or_host(&need, |h| h.layout_pan.is_some());
        need.gestures |= need_or_host(&need, |h| h.gesture_commits);
        need.text_styles = selection::text_styles(plan) || need_or_host(&need, |h| h.typography);
        need.heading = router || selection::heading(plan);
        need.scene_content = router || need_or_host(&need, |h| h.alerts);
        need.accessibility = selection::accessibility(plan) || need_or_host(&need, |h| h.alerts);
        need.appearance = need.select_appearance(plan, false, &mut sources)
            || host.select_appearance(plan, false, &mut sources);
        let (inline, text) =
            swift_link::text_sources(&mut sources, true, need.typography, plan, None);
        let presses = need.button
            || need.control_label
            || inline
            || text
            || selection::hrefs(plan)
            || selection::native(plan, "Pressable");
        let scrolls = selection::native(plan, "Scroll");
        need.scroll_touch = scrolls && presses;
        need.scroll = scrolls || host.scroll_touch;
        need.native_hints = selection::uikit_native_hints(plan, true)
            || need.needs_native_hints(plan)
            || host.needs_native_hints(plan)
            || flags.field_policy
            || selection::separator_keys(plan)
            || host.field_keys;
        flags.field_input = host.field_input;
        flags.prompt_fields = need.alerts && need.field && selection::prompt_fields(plan);
        flags.image_control_hit = need.images && selection::image_control_hit(plan);
        let drains = commands.field_drain
            || commands.documents
            || commands.share
            || commands.open_url
            || commands.flash
            || commands.player
            || commands.key_surface
            || owner.element_scroll
            || scheme;

        let needs = needs! { need, host;
            appearance => "apple/swift/Style.swift with APPEARANCE",
            heading => "apple/swift/Heading.swift with HEADING",
            text_styles => "apple/swift/TextStyle.swift with TEXT_STYLES",
            typography => "apple/swift/Typography.swift with TYPOGRAPHY",
            button => "apple/swift/Button.swift with BUTTON",
            field => "apple/swift/Field.swift with FIELD",
            padded_fields => "apple/swift/InsetTextField.swift",
            spaced_fields => "apple/swift/FieldSpacing.swift",
            field_input => "FIELD_INPUT",
            field_keys => "apple/keyboard/FieldKeys.swift with FIELD_KEYS",
            textarea => "apple/swift/TextArea.swift",
            growing_textarea => "apple/swift/GrowingTextArea.swift",
            native_hints => "NATIVE_HINTS in Swift and C",
            images => "apple/swift/ImageHost.swift with IMAGES in Swift and C",
            material => "apple/glass/GlassHost.swift",
            box_shadow => "apple/shadow/BoxShadowHost.swift",
            transform => "apple/transform/TransformHost.swift",
            hover => "apple/hover/Hover.swift with HOVER",
            visual_effects => "apple/swift/NativeAppearance.swift with VISUAL_STYLE",
            test_identifiers => "apple/accessibility/TestIdentifiers.swift with TEST_IDENTIFIERS",
            scene_content => "the SceneContent view of apple/swift/App.swift",
            accessibility => "apple/accessibility/Accessibility.swift with ACCESSIBILITY",
            row_recycle => "apple/swift/RowRecycle.swift with REPORTS",
            scroll => "SCROLL",
            scroll_touch => "apple/swift/ScrollTouch.swift",
            viewport => "apple/swift/Viewport.swift with VIEWPORT",
            fold_env => "apple/fold/FoldHost.swift",
            clock => "apple/swift/Wake.swift with CLOCK",
            alerts => "apple/swift/Dialogs.swift with ALERTS",
            apple_backdrop => "--cfg exact_apple_backdrop to the build of your session archive",
            gestures => "apple/swift/GestureBridge.swift",
            gesture_commits => "the commit dispatcher of the gesture bridge",
            layout_pan(need.layout_pan.is_some(), host.layout_pan.is_some()) => "apple/transform/LayoutPan.swift",
            command_drain(drains, self.command_drain) => "apple/swift/FieldCommands.swift",
            reports(need.row_recycle, self.links.reports) => "apple/swift/Reports.swift with REPORTS",
            navigation(router, self.links.navigation) => "your own navigation host",
        };
        let commands = Commands {
            reveal: owner.element_scroll,
            scheme,
            ..commands
        };
        Ok((needs, commands, flags))
    }

    /// Generate the C and Swift sides of the same session.
    ///
    /// # Errors
    ///
    /// Refuses a plan that needs a capability of this builder that the host does not
    /// declare, and a presenter declared without its companions. The message names each
    /// method to call and what to link with it.
    pub fn emit(mut self, plan: &Plan) -> Result<Bindings> {
        self.hooks.select_event_fields(plan, false);
        let (needs, commands, flags) = self.needs(plan)?;
        let missing: Vec<_> = needs
            .into_iter()
            .filter(|need| need.needed && !need.declared)
            .map(|need| format!("Declare {}() and add {}.", need.method, need.link))
            .collect();
        if !missing.is_empty() {
            return Err(Failure::check(missing.join("\n")));
        }

        let hooks = &mut self.hooks;
        hooks.layout_pan = swift_hooks::layout_pan(plan).or(hooks.layout_pan);
        hooks.tap_positions = plan.uses_tap_positions();
        // An embedded host can receive its first swipe after the seed plan.
        hooks.gesture_cues = hooks.gestures;
        hooks.swipe_haptics = hooks.gestures;
        hooks.percent_knees = exact_core_plan::presentation::percent_knees(plan);
        hooks.destructive_button = exact_core_link::plan_uses_destructive_button(plan);
        hooks.field_length = selection::field_length(plan);
        hooks.vertical_input = exact_core_link::plan_uses_vertical_input(plan);
        hooks.list_rotors = exact_core_plan::list_rotors(plan);
        hooks.keyboard_context = selection::keyboard_context(plan);
        hooks.select_typing(plan, false);
        hooks.middle_ellipsis = selection::middle_ellipsis(plan);
        hooks.line_room = selection::line_room(plan);
        hooks.numerals = selection::numerals(plan);
        hooks.face_options = selection::face_options(plan);
        hooks.scroll_zoom = exact_core_plan::max_zoom(plan);
        let scroll_clip = exact_core_plan::scroll_clip_margin(plan);
        hooks.inset_clip = exact_core_plan::inset::inset_clip(plan);
        hooks.accessibility_actions = exact_core_plan::accessibility_actions(plan);
        hooks.text_size_limit = exact_core_plan::text_size_limit(plan);
        hooks.symbol_variants = selection::symbol_variants(plan);
        hooks.symbol_value = hooks.images && selection::symbol_value(plan);
        hooks.symbol_replace = hooks.images && selection::symbol_replace(plan);
        hooks.owner.scroll_geometry = selection::geometry_scroll(plan);
        hooks.owner.scroll_phase = exact_core_plan::geometry_scroll_phase(plan);
        hooks.owner.status_bar_ports = swift_hooks::multiple_ports(plan);
        hooks.owner.sibling_scrolls = swift_hooks::sibling_scrolls(plan);
        hooks.scrolls_left = exact_core_plan::lists::scrolls_left(plan);
        hooks.key_releases = hooks.field_keys && selection::listens(plan, Keyup);
        let carrier = CapturedInputs::CLOCK_SHOWN;
        hooks.captured_shown = carrier.shown;
        hooks.captured_clock = hooks.clock;
        hooks.frame_timers = selection::frame_timers(plan);
        hooks.popover_rect = selection::popover_rect(plan);
        hooks.popover_side = hooks.popover_rect;
        hooks.popover_range = exact_core_plan::native_tables::popover_range(plan);
        let mut sources = Vec::new();
        super::system_colours::attach_colours(hooks, plan, false, false, &mut sources);
        let mut selected = Selected::default();
        let vectors = selected
            .vector_data(plan, false, false)
            .map_err(Failure::check)?;
        hooks.vectors = vectors.is_some();
        let number = hooks.field && selection::number_field(plan);
        let mut bindings = Bindings {
            vectors,
            header: String::new(),
            swift: String::from("import UIKit\n"),
            required_sources: sources,
            required_flags: swift_defines(swift_link::host_defines(hooks, &flags))
                .chain(swift_defines([
                    (hooks.field && flags.field_change, "FIELD_CHANGE"),
                    (true, "CAPTURED_SESSION"),
                    (hooks.captured_clock, "CAPTURED_CLOCK"),
                    (hooks.captured_shown, "CAPTURED_SHOWN"),
                ]))
                .collect(),
            required_cfgs: [
                (
                    exact_core_plan::lists::uses_tile_reorder(plan),
                    "exact_tile_reorder",
                ),
                (commands.share_results, "exact_share_results"),
                (commands.url_results, "exact_url_results"),
                (commands.share_html, "exact_share_html"),
                (hooks.destructive_button, "exact_destructive_button"),
                (hooks.apple_backdrop, "exact_apple_backdrop"),
                (hooks.popover_side, "exact_popover_side"),
                (hooks.popover_rect, "exact_popover_rect"),
                (scroll_clip, "exact_scroll_clip"),
                (hooks.scroll_zoom, "exact_scroll_zoom"),
                (hooks.inset_clip, "exact_inset_clip"),
                (hooks.accessibility_actions, "exact_accessibility_actions"),
                (selection::access_disabled(plan), "exact_access_disabled"),
                (hooks.text_size_limit, "exact_text_size_limit"),
                (hooks.vertical_input, "exact_vertical_input"),
                (hooks.list_rotors, "exact_list_rotors"),
                (hooks.keyboard_context, "exact_keyboard_context"),
                (hooks.focus_pairs, "exact_focus_pairs"),
                (number, "exact_number_field"),
                (
                    exact_core_plan::presentation::conditional_pan(plan),
                    "exact_layout_pan",
                ),
            ]
            .into_iter()
            .filter_map(|(selected, cfg)| selected.then_some(cfg))
            .collect(),
            gesture_header: link_or(hooks.gestures, GESTURE_BRIDGE_C_HEADER, ""),
        };
        for (selected, flag) in [
            (hooks.vectors, SWIFT_VECTORS),
            (hooks.images, SWIFT_IMAGES),
            (hooks.native_hints, SWIFT_NATIVE_HINTS),
            (flags.scene_admission, SWIFT_SCENE_ADMISSION),
            (hooks.apple_backdrop, SWIFT_APPLE_BACKDROP),
            (hooks.popover_side, &["-Xcc", "-DEXACT_POPOVER_SIDE"]),
        ] {
            if selected {
                bindings.required_flags.extend(strings(flag));
            }
        }
        let header = &mut bindings.header;
        let swift = &mut bindings.swift;
        let files = &mut bindings.required_sources;
        let display_corner = exact_core_plan::uses_display_corner(plan);
        files.swift(display_corner, "display-corner/DisplayCorner");
        if hooks.vectors {
            selected.select_vector_features(plan);
            let uikit = &selected.config.uikit;
            files.swift(true, "vectors/Host");
            files.group("vectors/swift", &["VectorRecord", "VectorView"]);
            files.swift(uikit.vector_gradients, "vectors/swift/VectorGradients");
            files.swift(hooks.vector_loops, "vectors/swift/VectorLoops");
            if hooks.vector_motion {
                files.group("vectors/swift", &["VectorMotion", "VectorDashes"]);
                files.swift(true, "vectors/Timing");
                files.swift(true, "transform/TransitionTiming");
            }
            let colours = !hooks.vector_colours.is_empty();
            if colours {
                *swift += &super::system_colours::swift(&hooks.vector_colours);
            }
            bindings.required_flags.extend(swift_defines([
                (uikit.vector_clips, "VECTOR_CLIPS"),
                (uikit.vector_gradients, "VECTOR_GRADIENTS"),
                (hooks.vector_motion, "VECTOR_DASHES"),
                (colours, "VECTOR_SYSTEM_COLOURS"),
            ]));
        }
        files.swift(self.title_sizing, "embedding/TitleSurface");
        files.swift(self.title_sizing, "embedding/TitleFit");
        files.swift(self.title_sizing, "swift/FittingWidth");
        hooks.layout_sources(hooks.field, files);
        files.swift(hooks.button, "glass/ButtonConfiguration");
        files.swift(
            hooks.button && exact_core_plan::shrinking_titles(plan),
            "glass/ButtonFit",
        );
        let prominent_glass = hooks.button && exact_core_link::plan_uses_prominent_glass(plan);
        files.swift(prominent_glass, "glass/ButtonInk");
        files.swift(hooks.button, "swift/BoxlessControl");
        files.applier_sources(hooks, false);
        files.swift(hooks.alerts, "swift/AlertUpdate");
        hooks.link_popover_sources(files);
        files.swift(selection::modal_panels(plan), "controls/ModalPanels");
        files.swift(hooks.line_room, "fonts/LineRoom");
        files.swift(hooks.inset_clip, "clip/InsetClip");
        files.swift(hooks.inset_clip && hooks.button, "clip/ButtonClip");
        files.swift(hooks.text_size_limit, "text-size/TextSizeCategory");
        files.swift(hooks.text_size_limit, "text-size/TextSizeLimit");
        files.swift(hooks.key_releases, "keyboard/KeyRelease");
        if let Some(pan) = hooks.layout_pan {
            pan.companions(files);
        }
        hooks.gesture_companions(plan, false, files);
        files.element_actions();
        files.swift(hooks.list_rotors, "accessibility/ListRotors");
        let scroll_policy = hooks.gestures || hooks.layout_pan.is_some() || flags.back_guards;
        files.swift(scroll_policy, "swift/GestureScroll");
        self.links.native = hooks.native_hints;
        carrier.emit(header, swift, self.links);
        if hooks.scroll_zoom {
            super::scroll_zoom::emit(false, header, swift);
            files.swift(true, "scroll/ScrollZoom");
        }
        if hooks.scroll_zoom || display_corner {
            let sources = [
                hooks
                    .scroll_zoom
                    .then_some(include_str!("../../../scroll/ScrollZoom.swift")),
                display_corner
                    .then_some(include_str!("../../../display-corner/DisplayCorner.swift")),
            ];
            *swift += &super::moments::moments(sources.into_iter().flatten());
        }
        if scroll_clip {
            super::scroll_clip::emit(false, header, swift);
            files.swift(true, "clip/ScrollPaint");
        }
        super::text_size_limit::emit(hooks, false, header, swift);

        let submit = selection::field_submit(plan);
        let separator = selection::separator_keys(plan);
        files.swift(separator, "accessibility/Separator");
        let key_surface = selection::key_box(plan);
        files.swift(key_surface, "keyboard/KeySurface");
        files.focus(key_surface);
        if separator {
            *swift += selection::separator_base(key_surface);
        }
        let disclosures = selection::disclosures(plan);
        files.disclosure(disclosures, hooks.field || key_surface);
        files.swift(
            disclosures && exact_core_plan::presentation::has_section_disclosures(plan),
            "panes/SectionDisclosure",
        );
        let keys = selection::window_keys(plan) || separator;
        let receiver = hooks.gesture_commits || hooks.layout_pan.is_some();
        let receivers = [flags.field_policy, submit, keys, hooks.hover, receiver];
        let elapsed = !hooks.clock && exact_engine_origin::reads_elapsed_clock(plan);
        captured_inputs::emit_session_installers(
            header,
            swift,
            carrier.prefix(),
            false,
            receivers,
            elapsed.then_some("session"),
        );
        if hooks.test_identifiers {
            carrier.emit_identifiers(header, swift, false);
        }
        *swift += &swift_hooks::create_app_session(
            "exact_clock_shown_create_styled_inputs_dialogs",
            swift_hooks::measurement(true).1,
            false,
        );
        hooks.select_paste(plan, false, files);
        hooks.emit_field_strings(false, header, swift);
        hooks.emit(swift);
        let commands = Commands {
            field_drain: hooks.field,
            // The declared drain links even before the plan has a command.
            player: self.command_drain,
            ..commands
        };
        let answers = commands.reveal_results
            || commands.selection_results
            || commands.text_ranges
            || commands.share_results
            || commands.url_results;
        sharing::emit(Some(carrier), commands, files, header, swift);
        let composition =
            hooks.field && captured_inputs::add_composition_sources(files, plan, false);
        let native = hooks.press_detail
            || receiver
            || keys
            || hooks.hover
            || hooks.alerts
            || composition
            || answers
            || hooks.paste;
        captured_inputs::add_event_sources(files, plan, hooks.field, false, native);
        files.swift(hooks.focus_pairs && hooks.field, "focus/FocusPairs");
        if hooks.field {
            files.swift(hooks.field_length, "controls/FieldLength");
            let refuses = hooks.field_length || selection::field_refuses(plan);
            files.swift(refuses, "controls/FieldPaste");
            files.swift(refuses, "controls/FieldLimit");
            files.swift(selection::field_graphemes(plan), "controls/FieldGraphemes");
            let fields = FieldEntries {
                selected: Some(carrier),
                submit,
                next: selection::next_on_pad(plan),
                number,
                completion: selection::field_completion(plan),
                commands: self.command_drain,
                autofocus: selection::autofocus(plan),
                secure: selection::secure_field_text(plan),
                shown: carrier.shown,
                ..Default::default()
            };
            captured_inputs::emit_field_entries(files, header, swift, fields);
        }
        hooks.select_menus(swift, files, false, false, false);
        haptics::Patterns::default().link(None, hooks.gestures, header, swift, files);

        Ok(bindings)
    }
}

#[cfg(test)]
#[path = "native_session_tests.rs"]
mod tests;
