use super::SwiftFiles;
use crate::root;
use exact_core_plan::{node_bindings, BindingKey};
use exact_plan::{NodesId, Plan};
use exact_schema::{NodeType, PropId};
use std::{
    collections::{BTreeMap, BTreeSet},
    path::PathBuf,
};

pub(crate) use exact_core_plan::needs_button_metrics as sized;

/// Swift files for the button title and its accompanying content.
pub(super) fn link_faces(plan: &Plan, reloadable: bool, sources: &mut Vec<PathBuf>) {
    let subtitle = reloadable || exact_core_plan::button_subtitles(plan);
    sources.swift(subtitle, "glass/ButtonSubtitle");
    let fit = reloadable || exact_core_plan::shrinking_titles(plan);
    sources.swift(fit, "glass/ButtonFit");
    let ink = reloadable || exact_core_link::plan_uses_prominent_glass(plan);
    sources.swift(ink, "glass/ButtonInk");
    let spinner = reloadable || exact_core_plan::button_spinner(plan);
    sources.swift(spinner, "glass/ButtonSpinner");
    sources.swift(spinner, "scene/SpinnerWords");
}

/// Capture the sizes and styles each metrics-eligible button can select.
fn configurations_for(plan: &Plan, node: &exact_plan::NodesRow) -> Vec<(u32, u32)> {
    let mut sizes = BTreeSet::new();
    let mut styles = Vec::new();
    for binding in node_bindings(plan, node) {
        if exact_core_plan::button_size_binding(&binding)
            && !exact_core_plan::button_sizes(plan, &binding, |size| {
                sizes.insert(exact_core_plan::measured_button_size(size as u8, 0));
            })
        {
            return Vec::new();
        }
        if binding.is_prop(PropId::ButtonStyle) {
            exact_core_plan::closed_string_words(plan, &binding, |word| {
                if let Some(style) = exact_core_plan::measured_button_style(word) {
                    styles.push(style);
                }
            });
        }
    }
    if styles.is_empty() {
        styles.push(1);
    }
    styles
        .into_iter()
        .flat_map(|style| sizes.iter().map(move |&size| (style, size)))
        .collect()
}

/// The text size categories that the page can limit a button to: all of them where one comes from
/// data.
pub(super) fn limits(plan: &Plan) -> BTreeSet<u8> {
    use exact_schema::MaxTextSize;
    let mut limits = BTreeSet::new();
    let limit = exact_schema::StyleId::MaxTextSize;
    for binding in plan.bindings.iter().filter(|b| b.is_style(limit)) {
        let closed = exact_core_plan::closed_string_words(plan, &binding, |word| {
            limits.extend(MaxTextSize::from_name(word).map(|size| size as u8));
        });
        if !closed {
            limits.extend(MaxTextSize::ALL.map(|size| size as u8));
        }
    }
    limits.remove(&0);
    limits
}

#[derive(Default)]
pub(super) struct Content {
    date_languages: BTreeSet<String>,
    symbols: BTreeSet<(String, String)>,
    limits: BTreeSet<u8>,
    pub(super) titles: BTreeMap<(u32, u32), BTreeSet<String>>,
}

/// Collect pre-capture faces, titles, and symbols for buttons that qualify for `ButtonMetrics`
/// (`LLP 1258.004`). Buttons with custom face overrides or runtime text fall back to `CoreLeaf`.
pub(super) fn content(plan: &Plan) -> Content {
    let mut content = Content::default();
    if exact_apple_stamp::kinds::date_button(plan) {
        // The request carries the tag as the style keeps it.
        let mut capture = |tag: &str| {
            let tag = exact_schema::Language::parse(tag).tag().to_owned();
            content.date_languages.insert(tag);
        };
        capture("");
        for table in &plan.locales {
            capture(plan.str(table.name));
        }
        for binding in plan.bindings.iter().filter(|b| b.is_prop(PropId::Lang)) {
            exact_core_plan::closed_string_words(plan, &binding, &mut capture);
        }
    }
    let mut cache = Default::default();
    let mounts = exact_core_plan::Mounts::new(plan, &mut cache);
    let eligible = mounts.button_metrics_eligible_nodes(true);
    return_if!(!eligible.contains(&true) => content);
    content.limits = limits(plan);
    let mut by_node = vec![Vec::new(); eligible.len()];
    for index in (0..eligible.len()).filter(|&i| eligible[i]) {
        let id = NodesId(index as u32);
        let faces = configurations_for(plan, &plan.node(id));
        for &face in &faces {
            content.titles.entry(face).or_default();
        }
        by_node[index] = faces;
    }
    for node in plan.nodes.iter() {
        let prop = match NodeType::from_wire(node.node_type) {
            Some(NodeType::Text) => PropId::Text,
            Some(NodeType::Image) => PropId::ImageSource,
            _ => continue,
        };
        let faces: Vec<_> = mounts
            .ancestors(&node)
            .into_iter()
            .flat_map(|id| &by_node[id.0 as usize])
            .collect();
        if faces.is_empty() {
            continue;
        }
        for binding in node_bindings(plan, &node) {
            // The other titles of the button, one to a line.
            let listed = prop == PropId::Text && binding.is_prop(PropId::TextReservation);
            if !listed && !binding.is_prop(prop) {
                continue;
            }
            exact_core_plan::closed_string_words(plan, &binding, |word| {
                if prop == PropId::Text {
                    // Core Text metrics alone do not identify UIKit's caption insets.
                    let titles = word.split(|c| listed && c == '\n');
                    let words = titles.flat_map(|title| title.trim().split(' '));
                    let words = words.filter(|s| !s.is_empty());
                    for &face in &faces {
                        let parts = content.titles.get_mut(face).unwrap();
                        parts.extend(words.clone().map(str::to_owned));
                    }
                } else if let Some((role, key)) = exact_core_plan::button_symbol(word) {
                    content.symbols.insert((role.to_owned(), key.to_owned()));
                }
            });
        }
    }
    content
}

/// The first sized glass button. All four glass configurations use a different factory before
/// iOS 26. The other titles a button names change its size and not its face.
fn sized_glass(plan: &Plan) -> Option<NodesId> {
    let mut cache = Default::default();
    let mounts = exact_core_plan::Mounts::new(plan, &mut cache);
    let eligible = mounts.button_metrics_eligible_nodes(false);
    let buttons = (0..eligible.len()).filter(|&i| eligible[i]);
    let mut buttons = buttons.map(|i| NodesId(i as u32));
    buttons.find(|&id| {
        let faces = configurations_for(plan, &plan.node(id));
        faces.iter().any(|face| (9..=12).contains(&face.0))
    })
}

pub(crate) fn target_error(
    plan: &Plan,
    manifest: &contract::Manifest,
) -> Option<(NodesId, &'static str)> {
    if let Some(owner) = sized_glass(plan) {
        let Ok(version) = exact_apple_stamp::plist::minimum_os(manifest, Some("16.0")) else {
            return Some((owner, "Set host.ios.minimumOS to a valid version of 26.0 or later for sized glass buttons."));
        };
        if version
            .split('.')
            .next()
            .and_then(|v| v.parse::<u32>().ok())
            .is_none_or(|major| major < 26)
        {
            return Some((owner, "A sized glass button needs host.ios.minimumOS of 26.0 or later. Use bordered on earlier systems."));
        }
    }
    None
}

/// A product without a text size limit keeps the single snapshot and its callbacks.
pub fn emit_snapshots(limits: &BTreeSet<u8>, sources: &mut Vec<PathBuf>, registry: &mut String) {
    emit_caption_type(limits, sources, registry, "SessionButtonSnapshot");
}

fn emit_caption_type(
    limits: &BTreeSet<u8>,
    sources: &mut Vec<PathBuf>,
    registry: &mut String,
    name: &str,
) {
    if limits.is_empty() {
        *registry += &format!("typealias {name} = ButtonSnapshot\n");
    } else {
        sources.swift(true, "glass/ButtonTextSizes");
        let limits: Vec<_> = limits.iter().copied().collect();
        *registry += &format!(
            "typealias {name} = ButtonTextSizes\n\
             let admittedButtonLimits: [UInt32] = {limits:?}\n"
        );
    }
}

impl Content {
    pub(super) fn emit(
        self,
        worker: bool,
        sources: &mut Vec<PathBuf>,
        header: &mut String,
        registry: &mut String,
    ) {
        sources.push(root().join("apple/glass/ButtonMetrics.swift"));
        sources.push(root().join("apple/glass/ButtonEnvironment.swift"));
        let prefix = if worker {
            "exact_worker"
        } else {
            "exact_session"
        };
        *header += &format!(
            "typedef void (*ExactButtonMeasure)(void *, uint32_t, uint32_t, const uint8_t *, size_t, int32_t, int32_t, int32_t, ExactSceneMetrics *);\n\
             typedef void (*ExactButtonSymbol)(void *, const uint8_t *, size_t, ExactSceneMetrics *);\n\
             bool {prefix}_button_metrics(void *, uint64_t, void *, ExactButtonMeasure, ExactButtonSymbol, void (*)(void *));\n"
        );
        *registry += "@MainActor func refreshMeasuredFaces(_ view: SessionView) {\n";
        if !self.titles.is_empty() {
            *registry += "  view.refreshButtonAppearance()\n";
        }
        if !self.date_languages.is_empty() {
            *registry +=
                "  for (id, face) in view.views { (face as? SceneDatePicker)?.apply(view, id) }\n";
        }
        *registry += "}\n";
        if self.date_languages.is_empty() {
            emit_snapshots(&self.limits, sources, registry);
        } else {
            sources.swift(true, "glass/DateMetrics");
            emit_caption_type(&self.limits, sources, registry, "CaptionSnapshot");
            let tags: Vec<_> = self.date_languages.into_iter().collect();
            *registry += &format!(
                "typealias SessionButtonSnapshot = DateMetrics\nlet dateLanguages = {tags:?}\n"
            );
        }
        let faces = self
            .titles
            .into_iter()
            .map(|((style, size), titles)| {
                let titles: Vec<_> = titles.into_iter().collect();
                format!("ButtonFace(style: {style}, size: {size}): {titles:?}")
            })
            .collect::<Vec<_>>()
            .join(", ");
        let faces = if faces.is_empty() { ":" } else { &faces };
        let symbols = self
            .symbols
            .into_iter()
            .map(|(role, key)| format!("({role:?}, {key:?})"))
            .collect::<Vec<_>>()
            .join(", ");
        *registry += &format!(
            "let publishButtonMetrics = {prefix}_button_metrics\n\
             let admittedButtonSymbols: [(String, String)] = [{symbols}]\n\
             let admittedButtons: [ButtonFace: [String]] = [{faces}]\n\
             @MainActor func buttonOpening(_ view: SessionView, _ open: Bool) -> Bool {{ false }}\n\
             @MainActor func prepareButtonMetrics(_ view: SessionView, _ raw: UnsafeMutableRawPointer, _ open: Bool) throws {{ try ButtonEnvironment.install(view, raw, open) }}\n\
             @MainActor func refreshButtonMetrics(_ view: SessionView) {{ ButtonEnvironment.refresh(view) }}\n"
        );
    }
}
