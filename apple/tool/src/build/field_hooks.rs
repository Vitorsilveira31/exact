//! What fields and selectable paragraphs link.
use super::super::{captured_inputs, core_archive::CoreArchivePlan, SwiftFiles};
use super::SwiftHooks;
use crate::selection;
use exact_core_plan::AdmissionHost;
use exact_plan::{EventKind, Plan};
use std::path::PathBuf;

/// The app and the host whose fields are selected.
pub(in super::super) struct FieldScope<'a> {
    pub plan: &'a Plan,
    pub app: &'a str,
    /// An edit can add any field to the running app.
    pub reloadable: bool,
    pub canvas: bool,
    pub origin: bool,
    pub account: bool,
    pub simulator: bool,
}

impl SwiftHooks {
    pub(super) fn select_paragraph_reports(
        &mut self,
        plan: &Plan,
        reloadable: bool,
        sources: &mut Vec<PathBuf>,
    ) {
        self.paragraph_selection = reloadable
            || exact_core_plan::paragraph_readers::<{ u32::MAX }>(plan, AdmissionHost::UIKit).any(
                |id| exact_core_plan::handles(plan, &plan.node(id), EventKind::Selectionchange),
            );
        sources.swift(self.paragraph_selection, "selection/ParagraphSelection");
        sources.swift(
            self.paragraph_selection && (reloadable || selection::selection_actions(plan)),
            "selection/ParagraphMenu",
        );
    }

    pub(in super::super) fn emit_field_strings(
        &self,
        companion: bool,
        header: &mut String,
        registry: &mut String,
    ) {
        let prefix = if companion { "exact_images_" } else { "exact_" };
        for (selected, symbol, function) in [
            (self.list_rotors, "list_rotor", "listRotorName"),
            (self.keyboard_context, "keyboard_context", "keyboardContext"),
            (self.suggestions, "suggestion", "suggestion"),
        ] {
            if selected {
                let read = format!("{prefix}snapshot_{symbol}");
                *header += &format!("const uint8_t *{read}(const void *, uint32_t, size_t *);\n");
                *registry += &format!("func {function}(_ scene: Snapshot, _ id: UInt32) -> String {{ stringBytes {{ {read}(scene.raw, id, $0) }} }}\n");
            }
        }
    }

    /// Selects the hooks and adds the sources. Returns whether the host links the `textarea`.
    pub(in super::super) fn select_fields(
        &mut self,
        config: &mut CoreArchivePlan,
        scope: FieldScope<'_>,
        sources: &mut Vec<PathBuf>,
    ) -> bool {
        let FieldScope {
            plan,
            app,
            reloadable,
            canvas,
            origin,
            account,
            simulator,
        } = scope;
        let enabled = |test: fn(&Plan) -> bool| reloadable || test(plan);
        config.field_length = (!origin || account) && enabled(selection::field_length);
        config.field_graphemes = config.field_length && enabled(selection::field_graphemes);
        self.field_length = self.field && config.field_length;
        self.padded_fields = self.field && enabled(selection::field_insets);
        self.spaced_fields = self.field && enabled(selection::spaced_field);
        sources.swift(
            self.field && self.colour_scopes && enabled(selection::caret_color),
            "accent/CaretColour",
        );
        let textarea = self.field && enabled(selection::textarea);
        self.field_decorations = config.field_decorations;
        self.decoration_checks = simulator && app == "field-decorations" && self.field_decorations;
        if simulator {
            let pads_runs = enabled(exact_core_plan::pads_runs);
            self.select_text_checks(app, config, pads_runs, sources);
        }
        self.keyboard_context = self.field && enabled(selection::keyboard_context);
        config.uikit.keyboard_context = self.keyboard_context;
        config.uikit.keyboard_accessory = textarea && enabled(selection::keyboard_accessory);
        config.uikit.number_field = self.field && enabled(selection::number_field);
        sources.swift(
            config.uikit.keyboard_accessory,
            "keyboard/TextAreaAccessory",
        );
        config.vertical_input = enabled(exact_core_link::plan_uses_vertical_input);
        self.vertical_input = self.field && config.vertical_input;
        self.growing_textarea = textarea && enabled(selection::growing_textarea);
        sources.swift(
            textarea && enabled(selection::textarea_dismissal),
            "swift/TextAreaDismissal",
        );
        self.field_selection = self.field && enabled(selection::field_selection);
        config.selection_events =
            self.field_selection || !canvas && enabled(exact_core_plan::selection_events);
        self.selection_actions = (self.field || !canvas) && enabled(selection::selection_actions);
        self.keyboard_actions = self.field && enabled(selection::keyboard_actions);
        let actions = self.selection_actions || self.keyboard_actions;
        let scan = self.field && enabled(selection::scan_text);
        sources.swift(scan, "keyboard/ScanText");
        sources.swift(actions || scan, "scene/ActionButtons");
        sources.swift(actions && config.text_ranges, "selection/PressRange");
        sources.swift(self.keyboard_actions, "keyboard/KeyboardActions");
        sources.swift(
            self.selection_actions && self.field,
            "selection/SelectionActions",
        );
        config.writing_suggestions = self.select_typing(plan, reloadable);
        config.composition =
            self.field && captured_inputs::add_composition_sources(sources, plan, reloadable);
        let paste = reloadable && !canvas && !origin;
        self.textarea = textarea;
        self.select_paste(plan, paste, sources);
        (config.paste, config.paste_html) = (self.paste, self.paste_html);
        textarea
    }
}

#[cfg(test)]
fn field_sources(
    plan: &Plan,
    canvas: bool,
    reloadable: bool,
) -> (CoreArchivePlan, Vec<PathBuf>, SwiftHooks) {
    let commands = super::super::sharing::select(plan, canvas, false, reloadable).unwrap();
    let mut config = CoreArchivePlan {
        text_ranges: commands.text_ranges,
        ..Default::default()
    };
    let mut sources = Vec::new();
    let mut hooks = SwiftHooks {
        field: commands.field,
        colour_scopes: reloadable || selection::colour_scopes(plan),
        ..Default::default()
    };
    hooks.select_fields(
        &mut config,
        FieldScope {
            plan,
            app: "words",
            reloadable,
            canvas,
            origin: false,
            account: false,
            simulator: false,
        },
        &mut sources,
    );
    (config, sources, hooks)
}

#[test]
fn keyboard_accessory_links_only_for_the_opt_in_or_reload() {
    for (attribute, reloadable, expected) in [
        ("", false, false),
        (r#"enterkeyhint="done""#, false, false),
        (r#"-exact-keyboard-accessory="done""#, false, true),
        ("", true, true),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    textarea aria-label=\"Words\" {attribute}\n"
        ))
        .unwrap();
        let (config, sources, _) = field_sources(&plan, false, reloadable);
        assert_eq!(config.uikit.keyboard_accessory, expected);
        assert_eq!(
            sources
                .iter()
                .any(|p| p.ends_with("TextAreaAccessory.swift")),
            expected
        );
    }
}

#[test]
fn caret_colour_links_only_with_a_field_and_a_caret_declaration() {
    for (style, child, canvas, expected) in [
        ("caret-color", r#"input aria-label="Query""#, false, true),
        ("accent-color", r#"input aria-label="Query""#, false, false),
        ("caret-color", r#"text "Caption""#, false, false),
        (
            "caret-color",
            "canvas surface=rectangle(2) width=9 height=9",
            true,
            false,
        ),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    column {style}=\"#123456\":\n      {child}\n"
        ))
        .unwrap();
        let (_, sources, _) = field_sources(&plan, canvas, false);
        assert_eq!(
            sources.iter().any(|p| p.ends_with("CaretColour.swift")),
            expected,
            "{style} on the parent of {child}"
        );
    }
}

#[test]
fn only_a_wrapping_input_links_the_axis() {
    for (field, wraps) in [
        ("input", false),
        (r#"textarea field-sizing="content""#, false),
        (
            r#"input -exact-text-axis="vertical" field-sizing="content""#,
            true,
        ),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state address = \"\"\n  view:\n    {field} bind=address aria-label=\"Address\"\n"
        )).unwrap();
        let (config, _, _) = field_sources(&plan, false, false);
        assert_eq!(
            selection::textarea(&plan),
            field.starts_with("textarea") || wraps
        );
        assert_eq!(
            config
                .product_rustflags()
                .iter()
                .any(|flag| flag.contains("exact_vertical_input")),
            wraps,
            "{field}"
        );
    }
}

#[test]
fn keyboard_context_emits_the_override_and_reader_together() {
    for (tag, attrs, reloadable) in [
        ("input", "", false),
        ("input", r#"-exact-keyboard-context="word""#, false),
        ("textarea", r#"-exact-keyboard-context="definition""#, false),
        ("input", "", true),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    {tag} aria-label=\"Word\" {attrs}\n"
        ))
        .unwrap();
        let selected = reloadable || !attrs.is_empty();
        let (config, _, hooks) = field_sources(&plan, false, reloadable);
        assert_eq!(config.uikit.keyboard_context, selected);
        let (mut header, mut swift) = (String::new(), String::new());
        hooks.emit_field_strings(false, &mut header, &mut swift);
        hooks.emit_control_hooks(&mut swift);
        assert_eq!(header.contains("exact_snapshot_keyboard_context"), selected);
        assert_eq!(swift.contains("func keyboardContext("), selected);
        assert_eq!(
            swift.contains("override var textInputContextIdentifier"),
            selected
        );
    }
}

#[test]
fn keyboard_actions_link_without_selection_or_command_menus() {
    let source = include_str!("../../tests/fields/field-actions.contract");
    for (attribute, keyboard, menu) in [
        (r#"toolbarPlacement="keyboard""#, true, false),
        (r#"-exact-menu="selection""#, false, true),
    ] {
        let plan = contract::compile(&source.replace(r#"toolbarPlacement="keyboard""#, attribute))
            .unwrap();
        let (_, sources, hooks) = field_sources(&plan, false, false);
        assert_eq!(hooks.selection_actions, menu);
        assert!(sources.iter().any(|p| p.ends_with("PressRange.swift")));
        assert_eq!(
            sources.iter().any(|p| p.ends_with("KeyboardActions.swift")),
            keyboard
        );
        assert!(!selection::menu_commands(&plan));
        assert!(selection::native_hints(&plan));
    }
}

#[test]
fn scan_text_links_only_the_camera_recipient_and_field_binding() {
    let scan = include_str!("../../tests/fields/scan-text.contract");
    let plain = scan
        .lines()
        .filter(|s| !s.contains("commandfor"))
        .collect::<Vec<_>>()
        .join("\n");
    for (source, enabled) in [(scan, true), (plain.as_str(), false)] {
        let plan = contract::compile(source).unwrap();
        let (_, sources, _) = field_sources(&plan, false, false);
        let linked = |name: &str| sources.iter().any(|p| p.ends_with(name));
        assert_eq!(linked("ScanText.swift"), enabled);
        assert_eq!(linked("ActionButtons.swift"), enabled);
        assert!(!linked("KeyboardActions.swift") && !linked("SelectionActions.swift"));
        assert!(!selection::menu_commands(&plan));
        assert!(exact_core_link::admit_ios(&plan, false).is_ok());
    }
}

#[test]
fn paragraphs_select_reports_without_editors() {
    let fixture = include_str!("../../tests/fields/paragraph.contract");
    for observed in [true, false] {
        let source = if observed {
            fixture.to_owned()
        } else {
            fixture
                .replace(" selectionchange=capture", "")
                .replace(" -exact-menu=\"selection\"", "")
        };
        let plan = contract::compile(&source).unwrap();
        let (config, sources, hooks) = field_sources(&plan, false, false);
        assert_eq!(config.selection_events, observed);
        assert_eq!(
            sources.iter().any(|p| p.ends_with("ActionButtons.swift")),
            observed
        );
        assert!(!sources
            .iter()
            .any(|p| p.ends_with("SelectionActions.swift")));
        assert!(!hooks.field_selection);
    }
}
