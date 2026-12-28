//! Shared form controls for desktop presenters (LLP 1258.001 D1, LLP 1231.000 D22).
use super::*;
use exact_core::SmallSort;

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    pub(super) fn control_value(
        &self,
        id: exact_core::SlotId,
        value: &str,
    ) -> Result<(Value, Value), Verdict> {
        let session = self.session.as_ref().ok_or(Verdict::CommitRefused)?;
        let node_kind = self.view.sites.site(session.core(), id).map(|(k, _)| k);
        crate::input::controls::control_args(node_kind, value, &self.plan, || {
            session.reader().get(id).map(|row| row.properties)
        })
    }
}

#[cfg(all(feature = "form-controls", not(exact_core_no_std)))]
mod desktop {
    use super::*;
    use crate::input::controls::import_failure;
    use exact_plan::EventKind;
    use exact_scene::Snapshot;

    /// The options for the next file dialog. As in a browser, a change leaves an open one alone.
    #[derive(Clone, Debug, PartialEq, Eq)]
    pub struct FileInput {
        pub accept: String,
        pub multiple: bool,
        /// `webkitdirectory`: the person chooses a folder and gets every file in it.
        pub folder: bool,
    }

    /// The binding and constraints that must survive while a desktop picker is open.
    #[derive(Clone, Debug, PartialEq, Eq)]
    pub struct Picker {
        pub kind: Kind,
        pub value: String,
        pub min: Option<String>,
        pub max: Option<String>,
        /// The days or minutes between two choices, counted from `min`, 1970-01-01 or midnight.
        pub step: Option<i64>,
        pub read_only: bool,
        site: u32,
        row: Option<exact_core::keyed::Scalar>,
    }

    impl Picker {
        pub fn accepts(&self, text: &str) -> bool {
            use crate::input::controls::{accepts_time, simple_color, time_units};
            if self.kind == Kind::Color {
                return simple_color(text, false);
            }
            accepts_time(self.kind, text, |id| {
                let limit = match id {
                    PropId::Min => &self.min,
                    PropId::Max => &self.max,
                    PropId::Step => return self.step,
                    _ => return None,
                };
                time_units(self.kind, limit.as_deref()?)
            })
        }
    }

    impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
        CoreEngine<DATA, EDITS, ROUTES, SELECT>
    {
        pub fn picker(&self, node: u32) -> Option<Picker> {
            use crate::input::controls::{step_units, time_units};
            use exact_core::scene_delta::columns::Value;
            let target = self.form_target(node)?;
            let session = self.session.as_ref()?;
            let slot = session.shown_target(&self.view.numbers, node, target.generation)?;
            let (kind @ (Kind::Date | Kind::Time | Kind::File | Kind::Color), _) =
                self.view.sites.site(session.core(), slot)?
            else {
                return None;
            };
            let reader = session.reader();
            let properties = reader.get(slot)?.properties;
            let carried = properties.carried();
            let text = |id: PropId| match carried.as_ref()?.get(id as u16)? {
                Value::Str(value) => Some(value.with_str(str::to_owned)),
                _ => None,
            };
            let bound = |id| text(id).filter(|s| time_units(kind, s).is_some());
            let min = bound(PropId::Min);
            let max = bound(PropId::Max)
                .filter(|hi| kind == Kind::Time || min.as_ref().is_none_or(|lo| hi >= lo));
            Some(Picker {
                kind,
                value: properties
                    .owned(StringProperty::Value)
                    .ok()?
                    .unwrap_or_default(),
                min,
                max,
                step: text(PropId::Step).and_then(|s| step_units(kind, &s)),
                // In HTML, `readonly` does not apply to a colour.
                read_only: kind != Kind::Color
                    && properties.flag(PropId::Editable as u16) == Some(false),
                site: session.node_site(slot)?.0,
                row: session
                    .core()
                    .repeated_row(slot)
                    .and_then(|row| row.key(0))
                    .cloned(),
            })
        }

        pub fn file_input(&self, node: u32) -> Option<FileInput> {
            use exact_core::scene_delta::columns::Value;
            let target = self.form_target(node)?;
            let session = self.session.as_ref()?;
            let slot = session.shown_target(&self.view.numbers, node, target.generation)?;
            let reader = session.reader();
            let properties = reader.get(slot)?.properties;
            let carried = properties.carried();
            Some(FileInput {
                accept: match carried.as_ref().and_then(|v| v.get(PropId::Accept as u16)) {
                    Some(Value::Str(s)) => s.with_str(str::to_owned),
                    _ => String::new(),
                },
                multiple: properties.flag(PropId::Multiple as u16) == Some(true),
                folder: properties.flag(PropId::Webkitdirectory as u16) == Some(true),
            })
        }
    }

    pub use exact_engine_api::FieldChoice as Choice;
    fn text(scene: &Snapshot, node: u32) -> &str {
        let row = scene.row::<exact_scene::Text>(node);
        row.map_or("", |(_, text)| text)
    }

    /// The option at `node`, with the flags of the group that holds it.
    fn option(scene: &Snapshot, node: u32, group_flags: u32) -> Option<Choice> {
        let item = scene.item(node)?;
        let title = text(scene, node);
        let label = scene.row::<exact_scene::Label>(node);
        let label = label.map_or(title, |(_, label)| label);
        let value = label.split_once('\0').map_or(label, |(value, _)| value);
        Some(Choice {
            node,
            generation: item.node.generation,
            title: title.to_owned(),
            value: value.to_owned(),
            // The host judges the select, so an option answers only for itself.
            enabled: (item.node.flags | group_flags)
                & (exact_scene::flag::DISABLED | exact_scene::flag::AUTHOREDINERT)
                == 0,
        })
    }

    /// The options of a `datalist`, which has no groups.
    pub fn options(scene: &Snapshot, node: u32) -> Option<Vec<Choice>> {
        let children = scene.item(node)?.children.iter();
        children.map(|&child| option(scene, child, 0)).collect()
    }

    #[derive(Clone, Debug, PartialEq, Eq)]
    pub struct Choices {
        pub options: Vec<Choice>,
        pub selected: Option<usize>,
        /// The groups that hold options, in their order.
        #[cfg(any(not(exact_core_product), exact_option_groups))]
        pub groups: Vec<OptionGroup>,
    }
    #[cfg(any(not(exact_core_product), exact_option_groups))]
    #[derive(Clone, Debug, PartialEq, Eq)]
    pub struct OptionGroup {
        pub label: String,
        pub options: core::ops::Range<usize>,
    }
    /// A row of a menu that has no sections of its own.
    #[cfg(any(not(exact_core_product), exact_option_groups))]
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub enum MenuRow<'a> {
        Heading(&'a str),
        /// The options after it stand in no group.
        GroupEnd,
        Option(usize, &'a Choice),
    }
    impl Choices {
        #[cfg(any(not(exact_core_product), exact_option_groups))]
        pub fn rows(&self) -> impl Iterator<Item = MenuRow<'_>> {
            let mut groups = self.groups.iter().peekable();
            let mut end = None;
            self.options
                .iter()
                .enumerate()
                .flat_map(move |(i, option)| {
                    let ended = end.take_if(|end| *end == i).is_some();
                    let edge = match groups.next_if(|group| group.options.start == i) {
                        Some(group) => {
                            end = Some(group.options.end);
                            Some(MenuRow::Heading(&group.label))
                        }
                        None => ended.then_some(MenuRow::GroupEnd),
                    };
                    edge.into_iter().chain([MenuRow::Option(i, option)])
                })
        }

        pub fn read(scene: &Snapshot, node: u32) -> Option<Self> {
            let control = scene.item(node)?;
            if Kind::of(control.node.kind) != Some(Kind::Select) {
                return None;
            }
            let mut options = Vec::new();
            #[cfg(any(not(exact_core_product), exact_option_groups))]
            let mut groups = Vec::new();
            for &child in &control.children {
                #[cfg(any(not(exact_core_product), exact_option_groups))]
                if let Some(group) = scene
                    .item(child)
                    .filter(|item| Kind::of(item.node.kind) != Some(Kind::Text))
                {
                    let start = options.len();
                    for &held in &group.children {
                        options.push(option(scene, held, group.node.flags)?);
                    }
                    if options.len() > start {
                        let label = scene.row::<exact_scene::Label>(child);
                        groups.push(OptionGroup {
                            label: label.map_or("", |(_, label)| label).to_owned(),
                            options: start..options.len(),
                        });
                    }
                    continue;
                }
                options.push(option(scene, child, 0)?);
            }
            let selected = match scene.row::<exact_scene::Text>(node) {
                Some((_, value)) => options.iter().position(|c| c.value == *value),
                None => options.iter().position(|c| c.enabled),
            };
            Some(Self {
                options,
                selected,
                #[cfg(any(not(exact_core_product), exact_option_groups))]
                groups,
            })
        }
    }
    impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
        CoreEngine<DATA, EDITS, ROUTES, SELECT>
    {
        /// Check that the option shown in a native menu is still offered before dispatching its events.
        pub fn choice_target(&self, node: u32, choice: &Choice) -> Result<Option<Target>, String> {
            let scene = self.view.scene.snapshot();
            let holder = scene.parent(choice.node);
            // A group that has been disabled since the menu opened disables its options.
            let grouped = |group| {
                let generation = scene.item(group)?.node.generation;
                let target = Target::new(scene.header.revision, group, generation);
                self.live_native_slot(target, true)?;
                scene.parent(group)
            };
            let groups = cfg!(any(not(exact_core_product), exact_option_groups));
            if !choice.enabled
                || holder != Some(node) && !(groups && holder.and_then(grouped) == Some(node))
                || scene.item(node).and_then(|i| Kind::of(i.node.kind)) != Some(Kind::Select)
            {
                return Ok(None);
            }
            let option = Target::new(scene.header.revision, choice.node, choice.generation);
            let Some(slot) = self.live_native_slot(option, true) else {
                return Ok(None);
            };
            // The engine retains topology. The displayed text lives in
            // the presenter's scene, so compare it to the live option.
            let reader = self.session.as_ref().unwrap().reader();
            let Some(row) = reader.get(slot) else {
                return Ok(None);
            };
            let prop = |key| {
                row.properties
                    .owned(key)
                    .map_err(|e| format!("option value: {e:?}"))
            };
            let value = prop(StringProperty::Value)?;
            let transform = (self.session.as_ref().unwrap().core())
                .computed_style(slot)
                .map_or(0, |style| style.text_transform());
            let shown = row.text.with_str(|text| {
                exact_core::style_ir::apply_text_transform(text, transform) == choice.title
            });
            if !shown || value.as_deref().unwrap_or(&choice.title) != choice.value {
                return Ok(None);
            }
            Ok(Some(Target::new(
                scene.header.revision,
                node,
                scene.item(node).unwrap().node.generation,
            )))
        }
    }
    impl CoreEngine {
        /// Import metadata travels through the same Picked decoder as native control events.
        /// An empty `value` reports a failed copy, [`TOO_MANY_FILES`] a folder that holds too many,
        /// and `None` that the person cancelled: `false` means that no action heard of it.
        pub fn pick_files(&mut self, node: u32, value: Option<&str>) -> Result<bool, String> {
            let Some(target) = self.form_target(node) else {
                return Ok(false);
            };
            if !self
                .picker(node)
                .is_some_and(|p| !p.read_only && p.kind == Kind::File)
            {
                return Ok(false);
            }
            let report = match value {
                None => Some((EventKind::Cancel, None)),
                Some(wire) => {
                    import_failure(wire).map(|reason| (EventKind::Error, Some(Value::str(reason))))
                }
            };
            if let Some((kind, reason)) = report {
                let listener = self
                    .live_native_slot(target, true)
                    .filter(|&id| self.session.as_ref().unwrap().handler(id, kind).is_some());
                let Some(id) = listener else {
                    return Ok(false);
                };
                self.dispatch_control(id, kind, reason.as_slice())?;
                return Ok(true);
            }
            let value = value.unwrap_or_default();
            if self.change_control(target, value, &COMMITTED)? {
                return Ok(true);
            }
            // A file button can display its selection without an app handler.
            Ok(self
                .live_native_slot(target, true)
                .is_some_and(|slot| self.control_value(slot, value).is_ok()))
        }
    }

    impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
        CoreEngine<DATA, EDITS, ROUTES, SELECT>
    {
        pub fn choose(&mut self, node: u32, choice: &Choice) -> Result<bool, String> {
            let Some(target) = self.choice_target(node, choice)? else {
                return Ok(false);
            };
            self.change_control(target, &choice.value, &COMMITTED)
        }

        pub(super) fn change_control(
            &mut self,
            target: Target,
            value: &str,
            events: &[EventKind],
        ) -> Result<bool, String> {
            let mut delivered = false;
            for &kind in events {
                let Some(id) = self.live_native_slot(target, true) else {
                    break;
                };
                if self
                    .session
                    .as_ref()
                    .and_then(|s| s.handler(id, kind))
                    .is_none()
                {
                    continue;
                }
                let Ok((payload, record)) = self.control_value(id, value) else {
                    break;
                };
                self.dispatch_control(id, kind, &[payload, record])?;
                delivered = true;
            }
            Ok(delivered)
        }

        fn dispatch_control(
            &mut self,
            id: exact_core::SlotId,
            kind: EventKind,
            args: &[Value],
        ) -> Result<(), String> {
            let sample = self.sample_turn_clock();
            let changed = self
                .session
                .as_mut()
                .unwrap()
                .dispatch_at_args(id, kind, args, sample)
                .map_err(|e| format!("control dispatch failed: {e:?}"))?;
            // Nothing on Android commits window requests and resets after this.
            #[cfg(exact_native)]
            {
                let windows = self.project_changes(&changed, false);
                self.apply_changes(windows);
            }
            #[cfg(not(exact_native))]
            self.after_companion_event(&changed);
            Ok(())
        }
    }
}
#[cfg(all(feature = "form-controls", not(exact_core_no_std)))]
pub use crate::input::controls::TOO_MANY_FILES;
#[cfg(all(feature = "form-controls", not(exact_core_no_std)))]
pub use desktop::{options, Choice, Choices, FileInput, Picker};
#[cfg(all(
    feature = "form-controls",
    not(exact_core_no_std),
    any(not(exact_core_product), exact_option_groups)
))]
pub use desktop::{MenuRow, OptionGroup};
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum FormState {
    Toggle {
        checked: bool,
        mixed: bool,
    },
    Range {
        value: f64,
        min: f64,
        max: f64,
        step: Option<f64>,
    },
}

#[cfg(all(feature = "form-controls", not(exact_core_no_std)))]
pub use exact_engine_api::ControlEdit;

/// What an edit that ends at once sends.
#[cfg(all(feature = "form-controls", not(exact_core_no_std)))]
pub(crate) const COMMITTED: [exact_plan::EventKind; 2] =
    [exact_plan::EventKind::Input, exact_plan::EventKind::Change];

#[cfg(all(feature = "form-controls", not(exact_core_no_std)))]
impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    pub(super) fn form_target(&self, node: u32) -> Option<Target> {
        let scene = self.view.scene.snapshot();
        Some(Target::new(
            scene.header.revision,
            node,
            scene.item(node)?.node.generation,
        ))
    }

    fn form_row<R>(
        &self,
        node: u32,
        read: impl FnOnce(Kind, &exact_core::scene_delta::Properties) -> Option<R>,
    ) -> Option<R> {
        let target = self.form_target(node)?;
        let session = self.session.as_ref()?;
        let slot = session.shown_target(&self.view.numbers, node, target.generation)?;
        let (kind, _) = self.view.sites.site(session.core(), slot)?;
        let reader = session.reader();
        read(kind, &reader.get(slot)?.properties)
    }

    pub fn form_state(&self, node: u32) -> Option<FormState> {
        self.form_row(node, FormState::read)
    }

    /// The id of the `datalist` that a control names.
    pub fn suggestion_list(&self, node: u32) -> Option<String> {
        self.form_row(node, |_, properties| {
            let set = properties.carried()?;
            let id = crate::carried::column_text(set.as_ref(), PropId::List)?;
            Some(id.with_str(str::to_owned))
        })
    }

    /// A range that names suggestions, and those that it can hold.
    #[cfg(all(feature = "form-controls", not(exact_core_no_std)))]
    pub fn track_marks(
        &self,
        scene: &exact_scene::Snapshot,
        companion: &crate::TerminalCompanion,
        node: u32,
    ) -> Option<(FormState, Vec<f64>)> {
        let list = self.suggestion_list(node)?;
        let state = self.form_state(node)?;
        let named = companion.nearest(scene, |id| id == list);
        let options = options(scene, named.find(scene, node, &list)?)?;
        let marks = state.marks(&options);
        Some((state, marks))
    }

    /// The value of an edit and the events that it sends.
    pub(super) fn control_edit(
        &self,
        node: u32,
        edit: ControlEdit,
    ) -> Option<(String, &'static [exact_plan::EventKind])> {
        use exact_plan::EventKind::Change;
        self.form_row(node, |kind, properties| {
            let state = FormState::read(kind, properties)?;
            let (value, events): (f64, &[_]) = match (state, edit) {
                (FormState::Toggle { checked, .. }, ControlEdit::Toggle) => {
                    let value = if kind == Kind::Radio {
                        if checked {
                            return None;
                        }
                        properties
                            .owned(StringProperty::Value)
                            .ok()?
                            .unwrap_or_else(|| "on".into())
                    } else {
                        (!checked).to_string()
                    };
                    return Some((value, &COMMITTED[..]));
                }
                (FormState::Range { .. }, ControlEdit::Adjust { value, commit }) => {
                    (value, &COMMITTED[..1 + usize::from(commit)])
                }
                (FormState::Range { .. }, ControlEdit::Commit(value)) => (value, &[Change]),
                _ => return None,
            };
            value.is_finite().then(|| (value.to_string(), events))
        })
    }

    pub fn edit_control(&mut self, node: u32, edit: ControlEdit) -> Result<bool, String> {
        let Some(target) = self.form_target(node) else {
            return Ok(false);
        };
        let Some((value, events)) = self.control_edit(node, edit) else {
            return Ok(false);
        };
        self.change_control(target, &value, events)
    }
}

impl FormState {
    /// The nearest value that a range can hold.
    #[cfg(feature = "form-controls")]
    pub fn stop(&self, value: f64) -> f64 {
        match *self {
            Self::Range { min, max, step, .. } => {
                crate::carried::sanitize_range_value(min, max, step, value)
            }
            Self::Toggle { .. } => value,
        }
    }

    /// The suggestions that a range can hold, in order. Any other one has no place on its track.
    #[cfg(all(feature = "form-controls", not(exact_core_no_std)))]
    pub fn marks(&self, suggestions: &[Choice]) -> Vec<f64> {
        let Self::Range { min, max, .. } = *self else {
            return Vec::new();
        };
        let enabled = suggestions.iter().filter(|c| c.enabled);
        let numbers = enabled.filter_map(|c| c.value.trim().parse::<f64>().ok());
        let mut marks: Vec<_> = numbers
            .filter(|n| (min..=max).contains(n) && (self.stop(*n) - n).abs() < 1e-9)
            .collect();
        marks.small_sort_by(f64::total_cmp);
        marks.dedup();
        marks
    }

    /// The suggestions to mark on a track of this length in pixels: all of them, or none
    /// where two would touch.
    #[cfg(all(feature = "form-controls", not(exact_core_no_std)))]
    pub fn spaced<'a>(&self, marks: &'a [f64], track: f64) -> &'a [f64] {
        /// The least distance between two marks, in pixels.
        const GAP: f64 = 8.;
        let Self::Range { min, max, .. } = *self else {
            return &[];
        };
        let gap = GAP * (max - min) / track.max(1.);
        let crowded = marks.windows(2).any(|pair| pair[1] - pair[0] < gap);
        if crowded {
            &[]
        } else {
            marks
        }
    }

    pub(super) fn read(
        kind: Kind,
        properties: &exact_core::scene_delta::Properties,
    ) -> Option<Self> {
        use exact_core::scene_delta::columns::Value;
        match kind {
            exact_scene::Kind::Checkbox | exact_scene::Kind::Switch | exact_scene::Kind::Radio => {
                let set = properties.carried();
                let checked = set.as_ref().is_some_and(|c| {
                    matches!(c.get(PropId::Checked as u16), Some(Value::Bool(true)))
                });
                let mixed = kind == exact_scene::Kind::Checkbox
                    && set.as_ref().is_some_and(|c| {
                        matches!(
                            c.get(PropId::AccessibilityChecked as u16),
                            Some(Value::Str(text)) if *text == "mixed"
                        )
                    });

                Some(Self::Toggle { checked, mixed })
            }
            exact_scene::Kind::Range | exact_scene::Kind::Stepper => {
                let (min, max, step) = crate::carried::range_bounds_from_props(properties);
                let text = properties.owned(StringProperty::Value).ok().flatten();
                let shown = crate::carried::shown_range_value(
                    min,
                    max,
                    step,
                    text.as_deref().unwrap_or_default(),
                );

                Some(Self::Range {
                    value: shown,
                    min,
                    max,
                    step,
                })
            }
            _ => None,
        }
    }
}
