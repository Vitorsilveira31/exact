use super::*;
use exact_core::scene_names::{HostRow, NodeNumbers};
use exact_core::style_ir::Display;
use exact_core_plan::Site;
use exact_scene::{Font, Item, Kind, Node, Tables, Text, TextColour, TextStyle};

#[cfg(exact_accent_roles)]
pub(crate) mod accents;
mod project;
mod sites;
mod structure;
mod update;

#[cfg(any(
    exact_native,
    exact_host_appkit,
    all(target_os = "linux", not(exact_core_no_std))
))]
type RepeatedSites = core::cell::RefCell<alloc::collections::BTreeMap<u32, Option<(Kind, Site)>>>;

type Concentric = (&'static exact_core_plan::paint::Following, Vec<SlotId>);

pub(super) struct Sites<const SELECT: u32> {
    // Authored rows never grow. A boxed slice saves the word that `concentric` needs.
    authored: Box<[(Kind, Site)]>,
    clips: Option<&'static exact_core_plan::ClipUnit>,
    #[cfg(any(exact_host_appkit, all(target_os = "linux", not(exact_core_no_std))))]
    pub(super) repeated: RepeatedSites,
    #[cfg(all(exact_native, not(any(exact_host_appkit, target_os = "linux"))))]
    repeated: Option<Box<RepeatedSites>>,
    columns: Option<&'static exact_core_plan::ColumnLink>,
    #[cfg(exact_inline_atoms)]
    pub(super) atoms: alloc::rc::Rc<crate::carried::atoms::Reader>,
    #[cfg(exact_native)]
    pub(super) native: Option<&'static exact_core_plan::native_tables::NativeTables>,
    #[cfg(exact_native)]
    presentation: exact_core_plan::presentation::Policies,
    pub roots: Vec<SlotId>,
    root_font: bool,
    pub(super) hidden_text: bool,
    pub stacking: bool,
    #[cfg(exact_fixed_boxes)]
    fixed: bool,
    /// Tracks writes and clone copies of retained stacking inputs during development.
    pub(super) stacking_written: crate::stacking::Written,
    pub(super) plan: exact_core_plan::PlanRef,
    pub(super) keyboard_policy: core::cell::OnceCell<Option<KeyboardPolicy>>,
    #[cfg(feature = "development")]
    unsupported_colours: Vec<(u32, &'static str, String)>,
    pub back_guards: bool,
    pub drawn_bars: bool,
    pub(super) uikit: bool,
    #[cfg(exact_dynamic_slider_text)]
    slider_text: bool,
    #[cfg(any(
        exact_hover_look,
        not(any(target_os = "android", target_os = "ios", exact_no_scene_colours))
    ))]
    hovers: Option<Box<exact_core_plan::paint::hover::StateLooks>>,
    #[cfg(exact_canvas_images)]
    pub portable_symbols: bool,
    #[cfg(exact_native)]
    pub navigation: bool,
    #[cfg(all(exact_native, exact_host_appkit))]
    pub history_policy: bool,
    #[cfg(exact_native)]
    pub dialogs: bool,
    #[cfg(exact_native)]
    pub modal_back: bool,
    #[cfg(all(exact_native, exact_invokers))]
    pub invokers: bool,
    #[cfg(exact_native)]
    pub submit: bool,
    #[cfg(exact_native)]
    pub field_policy: bool,
    #[cfg(exact_native)]
    pub selectable_paragraphs: Option<Box<Vec<u32>>>,
    #[cfg(not(exact_core_no_std))]
    pub focus_bubbles: bool,
    #[cfg(exact_native)]
    pub hover: bool,
    #[cfg(all(exact_native, any(exact_host_appkit, exact_key_routes)))]
    pub key_capture: bool,
    #[cfg(all(exact_native, any(exact_host_appkit, exact_key_routes)))]
    pub key_release: bool,
    #[cfg(all(exact_native, any(exact_host_appkit, exact_key_routes)))]
    pub bubbling_keys: alloc::collections::BTreeSet<exact_plan::ActionsId>,
    #[cfg(all(exact_native, any(exact_host_appkit, exact_pointer_events)))]
    pointer: bool,
    /// The boxes with a corner that follows the box around, and the code for them.
    pub(super) concentric: core::cell::Cell<Option<Box<Concentric>>>,
    /// The style whose changes alone publish only a transform: `translate`, where the plan
    /// computes one. Snap points read the boxes that it moves.
    #[cfg(exact_native)]
    pub moves: Option<u16>,
    #[cfg(exact_accent_roles)]
    accents: Option<Box<accents::Accents>>,
    #[cfg(exact_native)]
    pub snap: bool,
    #[cfg(exact_native)]
    pub reorder: bool,
    #[cfg(exact_native)]
    pub refresh: bool,
    /// Seed: an update in place fails after its first rebuilt row.
    #[cfg(test)]
    pub refuse_after_row: bool,
    /// Seed: a structural revision rebuilds every child of each changed parent.
    #[cfg(test)]
    pub rebuild_siblings: bool,
    /// Seed a needless clone of the stacking map while publishing the original.
    #[cfg(test)]
    pub copy_stacking: bool,
    #[cfg(test)]
    pub repeated_reads: core::cell::Cell<usize>,
    /// Seeds in the structural builder.
    #[cfg(test)]
    pub defects: Defects,
}

/// Defects a structural revision can be seeded with.
#[cfg(test)]
#[derive(Clone, Copy, Default)]
pub(super) struct Defects {
    /// It leaves the kept place of each row a splice moved.
    pub unshifted: bool,
    /// It keeps a removed row's entry in the published-row index.
    pub stale_index: bool,
    /// It splices each changed parent's children as one run.
    pub one_splice: bool,
    /// It numbers new siblings and all children of new nodes in reverse order.
    pub misnumbered: bool,
    /// It leaves the created nodes' side rows out of its revision and the kept tables.
    pub drop_fresh_side: bool,
    /// It keeps the snap rows of every other node, whatever changed.
    pub stand: bool,
}

pub(super) fn side<R: exact_scene::Side>(sides: &mut exact_scene::Sides, row: R) {
    insert(sides, row, String::new())
}
pub(super) fn insert<R: exact_scene::Side>(sides: &mut exact_scene::Sides, row: R, text: String) {
    R::of_mut(sides).insert(row.key(), (row, text));
}

/// The kind of a control whose plan sets no property word, as the kernel answers it.
pub(super) const UNNAMED_CONTROL: exact_schema::ControlKind = exact_schema::ControlKind::Checkbox;

impl<const SELECT: u32> Sites<SELECT> {
    pub(super) fn stacking_inputs(
        &self,
        core: &exact_core_plan::paint::Reader<'_>,
        row: &TextNode,
        kind: Kind,
        site: Site,
    ) -> crate::stacking::Inputs {
        let button = SELECT & exact_core_plan::CARRIED != 0
            && kind == Kind::Button
            && site.node_type == NodeType::Control as u8
            && crate::carried::button_policy(&row.properties);
        #[cfg(not(exact_fixed_boxes))]
        let fixed = Default::default();
        #[cfg(exact_fixed_boxes)]
        let fixed = match self.fixed {
            true => crate::stacking::fixed(&self.plan, row, site),
            false => Default::default(),
        };
        crate::stacking::read(core, row, site, button, fixed)
    }

    fn keep_paint_order(&self, node: u32, held: &exact_scene::Sides, new: &mut exact_scene::Sides) {
        if const { SELECT & exact_core_plan::PAINT_ORDER != 0 } && self.stacking {
            let key = u64::from(node);
            if let Some(row) = held.stacking.get(&key) {
                new.stacking.insert(key, row.clone());
            }
        }
    }

    /// One node's item and side rows.
    fn row(
        &self,
        core: &exact_core_plan::paint::Reader<'_>,
        host: HostRow,
        sides: &mut exact_scene::Sides,
    ) -> Result<Item, String> {
        let site_pair = self.site(core, host.row.id).ok_or("missing mounted site")?;
        self.row_with_site(core, host, site_pair, sides)
    }

    fn row_with_site(
        &self,
        core: &exact_core_plan::paint::Reader<'_>,
        host: HostRow,
        (kind, site): (Kind, Site),
        sides: &mut exact_scene::Sides,
    ) -> Result<Item, String> {
        let kind = if site.node_type == NodeType::Control as u8 {
            Self::kind(&self.plan, site, Some(&host.row), self.hidden_text)
                .map_err(fault)?
                .0
        } else {
            kind
        };
        let finish = |node, children| Ok(Item { node, children });
        let (row, node) = (&host.row, host.node);
        #[cfg(all(exact_native, exact_scene_admission))]
        if kind == Kind::Head {
            if !host.children.is_empty() {
                return Err("a Head holds no children; move them out of the Head".into());
            }
            if let Some(title) = self.native.and_then(|rows| rows.title) {
                title(&row.properties, node, sides)?;
            }
            let head = Node::new(node, host.generation, kind as u32, 0, 0., 0., 0., 0.);
            return finish(head, host.children);
        }
        if SELECT & exact_core_plan::PROPERTY_WORDS != 0 && row.properties.role().is_none() {
            if let Some(tokens) = row
                .properties
                .owned(StringProperty::RoleTokens)
                .map_err(fault)?
            {
                return Err(format!(
                    "role `{tokens}` is not in scene/tables/scene.json; add it there"
                ));
            }
        }
        let [x, y, width, height] = core.host_frame(row);
        let generation = if const { SELECT & exact_core_plan::WINDOWS != 0 } {
            core.list_generation(row.id).unwrap_or(host.generation)
        } else {
            host.generation
        };
        let record = |flags| Node::new(node, generation, kind as u32, flags, x, y, width, height);
        if const { SELECT & exact_core_plan::HIDDEN_TEXT != 0 } && site.hidden {
            return finish(record(exact_scene::flag::AUTHOREDINERT), host.children);
        }
        if cfg!(exact_text_root) {
            let text = row.text.try_string().map_err(fault)?;
            #[cfg(exact_android_canvas)]
            helpers::fixed_label(&host, sides, text);
            #[cfg(not(exact_android_canvas))]
            insert(sides, Text::new(node), text);
            return finish(record(kind.flags()), host.children);
        }
        let extended = core.reader_extended(row.id);
        let carried = (SELECT & exact_core_plan::CARRIED != 0)
            .then(|| row.properties.carried())
            .flatten();
        let carried_ref = carried.as_deref();
        #[cfg(all(exact_native, exact_keyboard_context))]
        if kind == Kind::Field {
            if let Some(role) =
                carried_ref.and_then(|set| carried::column_text(set, PropId::KeyboardContext))
            {
                insert(
                    sides,
                    exact_scene::KeyboardContext::new(node),
                    role.try_string().map_err(fault)?,
                );
            }
        }
        #[cfg(all(exact_native, exact_suggestions))]
        {
            let text = |key| {
                carried_ref
                    .and_then(|set| carried::column_text(set, key))
                    .map(|s| s.try_string())
                    .transpose()
            };
            let value = if matches!(kind, Kind::Field | Kind::Date | Kind::Range) {
                text(PropId::List)
            } else {
                match row.properties.string(StringProperty::SemanticTag) {
                    Some(tag) if tag == "datalist" => row.properties.owned(StringProperty::Id),
                    Some(tag) if tag == "option" => text(PropId::Title),
                    _ => Ok(None),
                }
            }
            .map_err(fault)?;
            if let Some(value) = value {
                insert(sides, exact_scene::Suggestion::new(node), value);
            }
        }
        let carried_flag = |id: PropId| {
            use exact_core::scene_delta::columns::Value;
            matches!(
                carried_ref.and_then(|s| s.get(id as u16)),
                Some(Value::Bool(true))
            )
        };
        #[cfg(not(exact_tab_images))]
        let size = [width, height];
        // The tab bar draws a photo that has no box. Its corners are a share of the authored size.
        #[cfg(exact_tab_images)]
        let size = match row.properties.string(StringProperty::ImageSource) {
            Some(_) if [width, height] == [0.; 2] => {
                core.computed_style(row.id).map_or([0.; 2], |style| {
                    [style.width, style.height].map(|v| match v {
                        exact_core::style_ir::StyleValue::Length(units) => units as f32 / 64.,
                        exact_core::style_ir::StyleValue::Points(bits) => f32::from_bits(bits),
                        _ => 0.,
                    })
                })
            }
            _ => [width, height],
        };
        let mut paint = (SELECT & exact_core_plan::MOUNTED_STYLE != 0)
            .then(|| core.paint(site.declaration, row, size))
            .flatten();
        if let Some(paint) = &mut paint {
            self.round(core, row, paint);
        }
        #[cfg(exact_accent_roles)]
        let accented = self.accent(core, row, paint.as_mut());
        #[cfg(exact_accent_roles)]
        let row = accented.as_ref().map_or(row, accents::Accented::row);
        #[cfg(exact_native)]
        {
            let linked = self.native.copied();
            if kind == Kind::Field {
                let mut site = site;
                site.placeholder_colour = paint.as_ref().and_then(|p| p.placeholder);
                let dynamic_type = carried_ref
                    .and_then(|s| crate::carried::column_text(s, PropId::Type))
                    .and_then(|t| t.try_string().ok());
                let control = dynamic_type.as_deref().or_else(|| site.control(&self.plan));
                let margins = extended.map(|e| e.field_margins()).unwrap_or_default();
                crate::native::field(sides, node, margins, site, control, row, linked)?;
                #[cfg(exact_field_decorations)]
                crate::native::decorations::publish(
                    &self.plan,
                    sides,
                    node,
                    &row.properties,
                    self.columns,
                )?;
                #[cfg(exact_inline_atoms)]
                self.atoms.publish_field(
                    &self.plan,
                    row,
                    node,
                    sides,
                    #[cfg(exact_atom_press)]
                    self.hears_atoms(site),
                );
            }
            if kind == Kind::Box && SELECT & exact_core_plan::STYLE_MASK != 0 {
                helpers::mount_view_reader(core, row.id, node, sides);
            }
            if let Some(tables) = linked {
                if let Some(viewport) = tables.viewport {
                    let root = self.roots.first() == Some(&row.id);
                    viewport(&row.properties, node, root, sides)?;
                }
                if let Some(effect) = tables.effect {
                    let disabled = carried_flag(PropId::DisabledStyled);
                    effect(
                        node,
                        paint.as_ref().and_then(|p| p.opacity),
                        extended.and_then(|e| e.interactive),
                        disabled,
                        sides,
                    );
                }
            }
            let insets = extended.and_then(|e| e.content_insets());
            let ignores = extended.is_some_and(|e| e.ignores_bottom());
            if (ignores || insets.is_some())
                && row
                    .properties
                    .string(StringProperty::NavigationKey)
                    .is_some()
            {
                helpers::route_insets(node, sides, insets.unwrap_or_default(), ignores);
            } else if let Some([top, right, bottom, left]) = insets {
                side(
                    sides,
                    exact_scene::FieldInsets::new(node, top, right, bottom, left),
                );
            }
        }
        let computed_style = (SELECT & exact_core_plan::STYLE_MASK != 0)
            .then(|| core.computed_style(row.id))
            .flatten();
        #[cfg(exact_accent_roles)]
        let paired = accented.as_ref().zip(computed_style.as_ref());
        #[cfg(exact_accent_roles)]
        let paired = paired.and_then(|(accented, style)| accented.style(style));
        #[cfg(exact_accent_roles)]
        let computed_style = paired.as_ref().or(computed_style.as_deref());
        #[cfg(feature = "development")]
        if !self.unsupported_colours.is_empty() {
            if let Some((_, prop, raw)) = self
                .unsupported_colours
                .iter()
                .find(|(decl, _, _)| *decl == site.declaration)
            {
                return Err(format!(
                    "node {node} has an unsupported colour for {prop} ({raw:?}); add its colour record to the scene"
                ));
            }
        }
        if let Some(style) = computed_style.as_ref() {
            let symbol = cfg!(exact_canvas_images)
                && row
                    .properties
                    .string(StringProperty::ImageSource)
                    .is_some_and(|s| s.starts_with("symbol:"));
            let project = if SELECT & exact_core_plan::BORDERS != 0 {
                crate::border::paint::<true>
            } else {
                crate::border::paint::<false>
            };
            let text_like = matches!(kind, Kind::Text | Kind::Field)
                || (cfg!(exact_native) && kind == Kind::Button);
            let border = extended.map_or_else(Default::default, |e| e.border);
            #[cfg(exact_accent_roles)]
            let border = accented.as_ref().map_or(border, |row| row.border(border));
            if let Some(p) = project(
                sides,
                node,
                border,
                style,
                paint.as_ref(),
                text_like,
                symbol,
                cfg!(exact_native) && kind == Kind::Button,
            )? {
                side(sides, p);
            }
        }
        #[cfg(any(exact_apple_world, test))]
        if kind == Kind::Canvas {
            side(sides, exact_scene::Site::new(node, site.declaration));
        }
        #[cfg(exact_native)]
        let presentation = self
            .presentation
            .binary_search_by_key(&site.declaration, |(declaration, _)| *declaration)
            .map(|index| self.presentation[index].1)
            .unwrap_or_default();
        #[cfg(all(exact_native, any(target_os = "ios", test)))]
        if presentation.grouped_edges == 0
            && carried_ref.is_some_and(|set| {
                set.get(exact_schema::PropId::NavigationDetent as u16)
                    .is_some()
            })
            && row
                .properties
                .string(StringProperty::NavigationKey)
                .is_some()
        {
            side(sides, exact_scene::Site::new(node, site.declaration));
        }
        #[cfg(all(exact_native, any(exact_host_appkit, target_os = "ios")))]
        if presentation.grouped_edges != 0 {
            let mut record = exact_scene::Site::new(node, site.declaration);
            record.grouped_edges =
                helpers::grouped_edges(presentation.grouped_edges, computed_style.as_deref());
            side(sides, record);
        }
        #[cfg(exact_geometry_observers)]
        input::observations::project(&self.plan, site.declaration, core, row, node, sides);
        #[cfg(exact_native)]
        crate::native::present::<SELECT>(
            core,
            sides,
            [width, height],
            node,
            kind,
            row,
            computed_style.as_deref(),
            paint.as_ref(),
            presentation,
        )?;
        #[cfg(exact_native)]
        if let Some(owner) = paint.as_ref().and_then(|p| p.press_owner) {
            self.place_press(sides, node, core, row.id, owner);
        }
        #[cfg(exact_native)]
        crate::input::input_scroll::placement_row::<SELECT>(sides, node, kind, core, row.id);
        #[cfg(all(exact_native, exact_scene_admission))]
        crate::native::record_colour_scope(sides, node, paint.as_ref());
        #[cfg(exact_canvas_images)]
        let tinted = kind == Kind::Image && paint.as_ref().is_some_and(|p| p.tint.is_some());
        #[cfg(not(exact_canvas_images))]
        let tinted = false;
        #[cfg(exact_native)]
        let has_material = SELECT & exact_core_plan::CARRIED != 0
            && crate::carried::material_row_in(
                node,
                carried_ref,
                computed_style.as_deref(),
                paint.as_ref().and_then(|p| p.glass_tint),
            )
            .is_some_and(|mat| {
                let isolates = mat.material != 0;
                side(sides, mat);
                isolates
            });
        #[cfg(exact_native)]
        if kind == Kind::Select || cfg!(exact_host_appkit) && kind == Kind::Field {
            #[cfg(any(not(exact_core_product), exact_search_tokens))]
            if kind == Kind::Select && row.properties.flag(PropId::Multiple as u16) == Some(true) {
                // The label row and the edit both use NUL to separate strings.
                let reader = core.reader();
                let order = reader.child_order(row.id);
                let mut seen = alloc::collections::BTreeSet::new();
                for option in (0..order.len()).filter_map(|i| reader.get(order.get(i)?)) {
                    let value = option
                        .properties
                        .owned(StringProperty::Value)
                        .map_err(fault)?;
                    if !value.is_some_and(|id| !id.contains('\0') && seen.insert(id)) {
                        return Err(
                            "Give each search option a distinct value without NUL characters"
                                .into(),
                        );
                    }
                }
            }
            if let Some(control_size) = computed_style
                .as_deref()
                .map(|s| s.button_configuration()[1])
                .filter(|&size| size != 0)
            {
                side(
                    sides,
                    exact_scene::ButtonFace {
                        node,
                        control_size,
                        ..Default::default()
                    },
                );
            }
        } else if kind == Kind::Button {
            let reader = core.reader();
            let order = reader.child_order(row.id);
            let mut seen_text = false;
            let mut symbol_after_text = None;
            let mut first_text_style = None;
            for i in 0..order.len() {
                let Some(cid) = order.get(i) else { continue };
                let Some((_, csite)) = self.site(core, cid) else {
                    continue;
                };
                let text = csite.node_type == NodeType::Text as u8;
                if !text && csite.node_type != NodeType::Image as u8 {
                    continue;
                }
                let cstyle = (SELECT & exact_core_plan::STYLE_MASK != 0)
                    .then(|| core.computed_style(cid))
                    .flatten();
                if cstyle
                    .as_deref()
                    .is_some_and(|s| s.display == Display::None)
                {
                    continue;
                }
                if !text {
                    symbol_after_text.get_or_insert(seen_text);
                } else if reader
                    .get(cid)
                    .is_some_and(|cn| cn.text.with_str(|t| !t.trim().is_empty()))
                {
                    first_text_style = first_text_style.or(cstyle);
                    seen_text = true;
                }
            }
            let padding = computed_style
                .as_deref()
                .map(|style| crate::carried::padding(style, core.layout_driver(), row.id));
            if let Some(mut face) = crate::carried::button_face_row(
                node,
                carried_ref,
                computed_style.as_deref(),
                padding.unwrap_or_default(),
                first_text_style.as_deref(),
                paint.as_ref(),
                symbol_after_text.unwrap_or(false),
            ) {
                // A runtime corner style can reach a host or caption that cannot use a circle.
                if face.corner_style == 7
                    && (seen_text
                        || symbol_after_text.is_none()
                        || !(self.uikit || cfg!(exact_host_appkit)))
                {
                    face.corner_style = 5;
                }
                side(sides, face);
            }
        }
        // A menu stacks the two texts of a row unless its author wrote a horizontal direction.
        // The image placement cannot say so: a block with a trailing symbol has one too.
        #[cfg(exact_native)]
        if self.dialogs
            && (crate::native::UIKIT_BAR_MENUS || cfg!(exact_host_appkit))
            && matches!(kind, Kind::Button | Kind::Pressable)
            && computed_style.as_deref().is_some_and(helpers::written_row)
            && helpers::in_popover(core, row.id)
        {
            let (face, _) = sides.button_faces.entry(u64::from(node)).or_default();
            face.node = node;
            face.flags |= 1 << 8;
        }
        #[cfg(not(exact_native))]
        let has_material = carried_ref
            .and_then(|c| crate::carried::column_text(c, PropId::BackgroundMaterial))
            .is_some_and(|s| s.with_str(|w| exact_schema::MATERIALS.contains(&w)));
        if !self.stacking {
            let button = kind == Kind::Button
                && site.node_type == NodeType::Control as u8
                && crate::carried::button_policy_in(carried_ref);
            if let Some((positioned, policy)) = row.paint_position_for(
                tinted || button || has_material || kind == Kind::Canvas,
                SELECT & exact_core_plan::PROPERTY_WORDS != 0,
            ) {
                let rank = i64::from(positioned || policy);
                side(
                    sides,
                    exact_scene::PaintOrder::new(node, rank, 0, policy.into()),
                );
            }
        }
        // An authored direction sets the inline start of text, progress and a button's caption, and
        // the starting side of controls and the direction of radio navigation.
        let picker =
            helpers::PICKERS && matches!(kind, Kind::Date | Kind::Time | Kind::DateTimeLocal);
        let directed = picker
            || matches!(
                kind,
                Kind::Text
                    | Kind::Field
                    | Kind::Progress
                    | Kind::Button
                    | Kind::Switch
                    | Kind::Radio
                    | Kind::Range
                    | Kind::Stepper
                    | Kind::Select
            );
        // A symbol such as a chevron points along the line.
        #[cfg(any(exact_canvas_images, not(exact_core_no_std)))]
        let directed = directed || site.node_type == NodeType::Image as u8;
        let rtl = directed
            && row.layout.is_some_and(|l| {
                l.text.directed() && l.direction() == exact_core_plan::Direction::Rtl
            });
        #[cfg(all(exact_native, exact_list_selection))]
        let bound_list = kind == Kind::Scroll && self.bound_list(site.declaration);
        #[cfg(all(exact_native, target_os = "ios"))]
        let leading_edge =
            presentation.grouped_edges & !exact_core_plan::presentation::GROUPED_TITLE != 0;
        #[cfg(all(exact_native, target_os = "ios", exact_list_selection))]
        let leading_edge = leading_edge || bound_list;
        #[cfg(all(exact_native, exact_host_appkit))]
        let leading_edge =
            presentation.grouped_edges & exact_core_plan::presentation::GROUPED_TITLE != 0;
        #[cfg(all(exact_native, any(exact_host_appkit, target_os = "ios")))]
        let rtl = rtl
            || (leading_edge
                && row
                    .layout
                    .is_some_and(|l| l.direction() == exact_core_plan::Direction::Rtl));
        // A scroller whose content continues to the left starts at its right end.
        let rtl = rtl
            || kind == Kind::Scroll
                && computed_style.as_ref().is_some_and(|s| s.scrolls_left())
                && extended
                    .and_then(|e| e.scroll())
                    .is_some_and(|s| s.travel().0 > 0.);
        let indicators = match extended.map(|e| e.scrollbar_width()) {
            Some(1) => exact_scene::flag::SCROLLBARTHIN,
            Some(2) => exact_scene::flag::SCROLLBARHIDDEN,
            _ => 0,
        };
        let mut listeners = 0;
        let mut scroll_events = 0;
        if SELECT & exact_core_plan::SCROLL_ACTIONS != 0
            && kind == Kind::Scroll
            && site.declaration != exact_core_plan::lists::VIEW
        {
            let declaration = self.plan.node(exact_plan::NodesId(site.declaration));
            for id in declaration.handlers.iter() {
                match self.plan.handler(id).event {
                    exact_plan::EventKind::Scrolldragstart
                    | exact_plan::EventKind::Scrolldragend => scroll_events |= 1,
                    exact_plan::EventKind::Scroll => listeners |= exact_scene::flag::SCROLLCHANGES,
                    exact_plan::EventKind::Scrollsnapchange => {
                        scroll_events |= 2;
                        listeners |= exact_scene::flag::SCROLLCOMPLETION
                    }
                    exact_plan::EventKind::Scrollend => {
                        listeners |= exact_scene::flag::SCROLLCOMPLETION
                    }
                    #[cfg(any(not(exact_core_product), exact_swipe_toggles))]
                    exact_plan::EventKind::Toggle
                        if exact_core_plan::swipes::has_swipe(&self.plan, &declaration) =>
                    {
                        listeners |= exact_scene::flag::SCROLLCOMPLETION
                    }
                    _ => {}
                }
            }
        }
        // UIKit can publish a text button without linking the native side tables.
        let text_action = cfg!(exact_native)
            || (cfg!(target_os = "ios") && SELECT & exact_core_plan::PROPERTY_WORDS != 0);
        // Without native_flags a pressed layout box still needs a UIKit control.
        let box_action = cfg!(all(target_os = "ios", not(exact_native)))
            && SELECT & exact_core_plan::CARRIED != 0
            && kind == Kind::Box;
        let activation = if (text_action && kind == Kind::Text || box_action) && site.press {
            exact_scene::flag::PRESSABLE | exact_scene::flag::FOCUSABLE
        } else {
            0
        };
        let flags = kind.flags()
            | activation
            | listeners
            | indicators
            | helpers::header_flags::<SELECT>(&self.plan, site, row)
            | if rtl { exact_scene::flag::LAYOUTRTL } else { 0 }
            | helpers::editor_flags(kind, row);
        #[cfg(exact_native)]
        let flags =
            if presentation.target && row.layout.is_some_and(|layout| layout.pinned_bottom()) {
                flags | exact_scene::flag::HEIGHTDRAGPINNEDBOTTOM
            } else {
                flags
            };
        #[cfg(exact_native)]
        let (mut flags, preview) = crate::submit::native_flags(self, site, row, flags);
        // Android shares bit 6 between field values and image measurement.
        #[cfg(all(exact_native, exact_canvas_images))]
        if exact_core::style_ir::ANDROID_IMAGE_SIZES && kind == Kind::Image {
            use exact_core::layout_seam::LayoutOutput;
            let needs_size = |l: LayoutOutput| l.appearance & LayoutOutput::IMAGE_SIZE != 0;
            if row.layout.is_none_or(needs_size) {
                flags |= exact_scene::flag::FIELDLITERAL;
            }
        }
        #[cfg(exact_native)]
        crate::native::publish_drop(node, &row.properties, sides, preview);
        #[cfg(exact_native)]
        let implicit_role = match row.properties.owned(StringProperty::Href).map_err(fault)? {
            Some(href) if !href.is_empty() => {
                crate::native::publish_drag_offer(node, &row.properties, sides, &self.plan, site)?;
                let external = !href.starts_with('/') || href.starts_with("//");
                if external && !exact_core_plan::valid_href_scheme(&href) {
                    return Err(format!(
                        "href `{href}` needs an absolute app path or URL; write a path starting / or include the URL scheme"
                    ));
                }
                let springload = !external && carried_flag(PropId::Springload);
                let link = exact_scene::Href::new(node, external.into(), springload.into());
                insert(sides, link, href);
                flags |= exact_scene::flag::PRESSABLE | exact_scene::flag::FOCUSABLE;
                Some(exact_scene::Role::Link as u32)
            }
            _ => crate::carried::separator_role(kind, row, core),
        };
        #[cfg(exact_canvas_images)]
        let loading = if kind == Kind::Image {
            crate::carried::ImageLoading::read(carried_ref)
        } else {
            Default::default()
        };
        // Carried columns put focus and disabled flags on the node and accessibility state on its row.
        let (flags, mut state) = match (carried_ref.is_some(), self.columns) {
            (true, Some(columns)) => {
                use exact_scene::flag as f;
                let mut flags =
                    (columns.flags)(&row.properties, flags, [f::FOCUSABLE, f::DISABLED]);
                if carried_flag(PropId::Inert) {
                    flags |= f::AUTHOREDINERT;
                }
                if carried_flag(PropId::Autofocus) {
                    flags |= f::AUTOFOCUS;
                }
                #[cfg(exact_canvas_images)]
                if loading == crate::carried::ImageLoading::Lazy {
                    flags |= f::IMAGELAZY;
                }
                (flags, (columns.state)(&row.properties))
            }
            _ => (flags, (0, 0)),
        };
        #[cfg(all(exact_native, exact_android_canvas, exact_key_routes))]
        let flags = {
            let own = carried_ref.and(self.columns).map_or(0, |columns| {
                use exact_scene::flag::{DISABLED, FOCUSABLE};
                (columns.flags)(&row.properties, 0, [FOCUSABLE, DISABLED])
            });
            crate::submit::key_flags(self, core, row, flags, own)
        };
        #[cfg(exact_native)]
        let flags = if flags & exact_scene::flag::EDITABLE != 0
            || cfg!(any(exact_mac_focus, exact_key_routes))
                && flags & exact_scene::flag::FOCUSABLE != 0
        {
            crate::submit::focus_flags(self, core, row.id, flags)
        } else {
            flags
        };
        #[cfg(all(feature = "painted-range", not(any(exact_native, exact_core_no_std))))]
        if matches!(
            kind,
            Kind::Range | Kind::Checkbox | Kind::Switch | Kind::Radio
        ) {
            use crate::forms::FormState;
            match FormState::read(kind, &row.properties) {
                Some(FormState::Range {
                    value, min, max, ..
                }) => crate::carried::range_position(value, min, max, &mut state),
                Some(FormState::Toggle { checked, .. }) if checked => {
                    state.0 |= exact_scene::state::CHECKED;
                }
                _ => {}
            }
        }
        #[cfg(exact_native)]
        {
            #[cfg(any(not(exact_core_product), exact_control_label))]
            if SELECT & exact_core_plan::PROPERTY_WORDS != 0
                && kind == Kind::Box
                && row
                    .properties
                    .string(StringProperty::SemanticTag)
                    .is_some_and(|tag| tag == "label")
            {
                side(
                    sides,
                    exact_scene::FormControl::new(node, 0, 0., 0., 0., 0.),
                );
            }
            // A listener alone needs a form row even without carried properties.
            let cancel = cfg!(any(not(exact_core_product), exact_file_cancel))
                && kind == Kind::File
                && exact_core_plan::handles(
                    &self.plan,
                    &self.plan.node(exact_plan::NodesId(site.declaration)),
                    exact_plan::EventKind::Cancel,
                );
            let file_error = cfg!(any(not(exact_core_product), exact_file_error))
                && kind == Kind::File
                && exact_core_plan::handles(
                    &self.plan,
                    &self.plan.node(exact_plan::NodesId(site.declaration)),
                    exact_plan::EventKind::Error,
                );
            let switch_press = cfg!(any(not(exact_core_product), exact_switch_control))
                && kind == Kind::Switch
                && site.press;
            if SELECT & exact_core_plan::CARRIED != 0 || cancel || file_error || switch_press {
                if let Some(mut fc) =
                    crate::carried::form_control_row(node, kind, &row.properties, &mut state)
                {
                    fc.flags |= (u32::from(cancel) << 6)
                        | (u32::from(switch_press) << 7)
                        | (u32::from(file_error) << 8);
                    #[cfg(exact_slider_limits)]
                    if kind == Kind::Range {
                        if let Some((low, high)) = crate::carried::slider_limits(&row.properties) {
                            side(
                                sides,
                                exact_scene::SliderLimits::new(node, low as f32, high as f32),
                            );
                        }
                    }
                    side(sides, fc);
                }
            }
        }
        #[cfg(exact_native)]
        self.publish_refresh(sides, node, kind, site.declaration, &row.properties);
        #[cfg(all(exact_native, exact_list_selection))]
        if kind == Kind::Scroll && self.list_selection(site.declaration).is_some() {
            use exact_scene::state::{BOUNDLIST, SELECTED, SELECTIONMODE};
            // On AppKit `SELECTED` says that the list has a selected row, which a menu can take,
            // and `SELECTIONMODE` that its `delete=` can.
            let held = cfg!(exact_host_appkit) && state.0 & SELECTED != 0;
            let deletes = held
                && self
                    .plan
                    .node(exact_plan::NodesId(site.declaration))
                    .handlers
                    .iter()
                    .any(|h| self.plan.handler(h).event == exact_plan::EventKind::Delete);
            state.0 &= !(if held { 0 } else { SELECTED });
            state.0 |= if bound_list { BOUNDLIST } else { 0 };
            state.0 |= if deletes { SELECTIONMODE } else { 0 };
        } else if row
            .properties
            .flag(PropId::AccessibilitySelected as u16)
            .is_some()
            && self.selection_row(core, row.id)
        {
            state.0 |= exact_scene::state::SELECTIONMODE;
        }
        if row.layout.is_some_and(|l| l.display == Display::None) {
            state.0 |= exact_scene::state::DISPLAYNONE;
        }
        if kind == Kind::Progress && SELECT & exact_core_plan::PROPERTY_WORDS != 0 {
            state.0 &= !exact_scene::state::VALUED;
            state.1 = 0;
            if let Some(scaled) =
                crate::carried::progress_valued_state(&row.properties).map_err(fault)?
            {
                state.0 |= exact_scene::state::VALUED;
                state.1 = scaled;
            }
        }
        #[cfg(exact_native)]
        crate::native::press_feedback(sides, node, flags, paint.as_ref());
        #[cfg(any(
            exact_hover_look,
            not(any(target_os = "android", target_os = "ios", exact_no_scene_colours))
        ))]
        if let Some(looks) = self.hovers.as_ref().and_then(|looks| looks.hover.as_ref()) {
            if let Some(hover) = self.look_row(looks, core, row, site, node, paint.as_ref()) {
                side(sides, hover);
            }
        }
        let item = record(flags);
        let clips = site.clips.now(computed_style.as_deref());
        if clips || flags & super::viewport::SCROLL_OWNERS != 0 {
            super::viewport::publish_overflow::<SELECT>(
                core,
                sides,
                &host,
                clips,
                scroll_events,
                extended,
                &item,
                computed_style.as_deref(),
            )?;
        }
        let fields = crate::carried::display_fields(row, kind).map_err(fault)?;
        #[cfg(exact_inset_clip)]
        if matches!(kind, Kind::Text | Kind::Button | Kind::Pressable)
            && site.declaration != exact_core_plan::lists::VIEW
        {
            let declaration = self.plan.node(exact_plan::NodesId(site.declaration));
            if let Some(([t, r, b, l], percent)) =
                exact_core_plan::inset::clip(&self.plan, &declaration)
            {
                side(
                    sides,
                    exact_scene::InsetClip::new(node, t, r, b, l, percent),
                );
            }
        }
        #[cfg(exact_box_edges)]
        if kind == Kind::Box && carried_ref.is_some() {
            let extend = crate::carried::image_edges(row).map_err(fault)?;
            if extend != 0 {
                side(sides, exact_scene::BoxEdges::new(node, extend));
            }
        }
        #[cfg(exact_canvas_images)]
        if kind == Kind::Image {
            let resolve = if self.portable_symbols {
                (|s| s) as fn(&str) -> &str
            } else {
                exact_schema::apple_symbol_name
            };
            if let Some(image) = row.image(resolve).map_err(fault)? {
                let tint = self.image_paint(
                    core,
                    row,
                    image.kind,
                    image.tint,
                    paint.as_ref().and_then(|p| p.tint),
                );
                if let Some(layout) = row.layout.filter(|_| image.kind == 2) {
                    // Android draws the symbol of a button with the size layout measured.
                    if cfg!(exact_android_canvas) || layout.text.font() {
                        side(sides, Font::new(node, layout.text.size(layout.font_size)));
                    }
                    let weight = layout.text.scene_weight(false);
                    if weight != 0 {
                        side(
                            sides,
                            TextStyle {
                                node,
                                weight: weight.into(),
                                own_weight: layout.text.own_weight().into(),
                                ..Default::default()
                            },
                        );
                    }
                }
                insert(
                    sides,
                    exact_scene::ImageSource::new(node, loading.kind(image.kind)),
                    image.source,
                );
                let fit = paint.as_ref().map_or(0, |p| p.object_fit);
                let (ink, tint) = match tint {
                    Some(exact_core_plan::paint::Tint::Role(id)) if image.kind == 2 => {
                        (u32::from(id), None)
                    }
                    Some(t) => (0, Some(crate::border::image_tint(sides, node, row, t)?)),
                    None => (0, None),
                };
                let extend = crate::carried::image_edges(row).map_err(fault)?;
                let symbol = paint
                    .as_ref()
                    .map(|p| p.symbol(image.kind))
                    .unwrap_or_default();
                if let Some(s) =
                    exact_scene::ImageStyle::for_image(node, fit, extend, tint, ink, symbol)
                {
                    side(sides, s);
                }
            }
        }
        #[cfg(exact_native)]
        if kind == Kind::WebView {
            if let Some(src) = carried_ref.and_then(|c| crate::carried::column_text(c, PropId::Src))
            {
                #[cfg_attr(not(exact_android_frames), expect(unused_mut))]
                let mut text = src.try_string().map_err(fault)?;
                // The name of a partition can change at run time. It follows the address, which
                // is one line beside a partition.
                #[cfg(exact_android_frames)]
                if let Some(name) =
                    carried_ref.and_then(|c| crate::carried::column_text(c, PropId::Partition))
                {
                    text.push('\n');
                    text += &name.try_string().map_err(fault)?;
                }
                insert(sides, exact_scene::WebViewSource::new(node), text);
            }
        }
        #[cfg(exact_native)]
        if kind == Kind::Video {
            let fit = paint.as_ref().map_or(0, |p| p.object_fit);
            crate::carried::publish_media(sides, node, &row.properties, fit).map_err(fault)?;
            #[cfg(all(exact_canvas_images, exact_video_poster))]
            crate::carried::publish_poster(sides, node, &row.properties, fit).map_err(fault)?;
        }
        #[cfg(exact_native)]
        if let Some(payload) = crate::carried::native_view_payload(self, core, kind, row) {
            insert(sides, exact_scene::NativeViewData::new(node), payload);
        }
        #[cfg(all(exact_native, exact_hatches))]
        if let Some(payload) =
            crate::carried::hatch_payload(kind, &row.properties, &self.plan, self.uikit)
        {
            insert(sides, exact_scene::Hatch::new(node), payload);
        }
        #[cfg(exact_vectors)]
        if matches!(kind, Kind::Svg | Kind::SvgPart) {
            crate::border::project_vector_paint(
                &self.plan,
                self.uikit,
                sides,
                node,
                kind,
                site,
                row,
                paint.as_ref(),
                core,
                |id| self.site(core, id).map(|(_, s)| s),
                |colour| {
                    #[cfg(exact_accent_roles)]
                    let colour = self.drawn_accent(core, row.id, colour);
                    colour
                },
            )?;
        }
        #[cfg(exact_native)]
        let fields = {
            let mut fields = fields;
            #[cfg(any(exact_slider_text, exact_dynamic_slider_text))]
            {
                // No native control holds the number of an own spinbutton for a screen reader.
                let own = (cfg!(exact_own_spinbutton)
                    || !cfg!(target_os = "android") && (self.uikit || cfg!(exact_host_appkit)))
                    && kind == Kind::Box
                    && fields.role == Some(exact_scene::Role::Spinbutton as u32);
                #[cfg(exact_dynamic_slider_text)]
                let carried_ref = carried_ref.filter(|_| self.slider_text);
                let written = |set, prop| {
                    carried::column_text(set, prop).filter(|text| !text.with_str(str::is_empty))
                };
                // TalkBack does not adjust a range past its ends, so one without both has none.
                #[cfg(exact_own_spinbutton)]
                if own
                    && carried_ref.is_some_and(|set| {
                        written(set, PropId::AccessibilityValueMin).is_none()
                            || written(set, PropId::AccessibilityValueMax).is_none()
                    })
                {
                    state.0 &= !exact_scene::state::VALUED;
                    state.1 = 0;
                }
                if let Some(text) = carried_ref
                    .filter(|_| own || matches!(kind, Kind::Range | Kind::Stepper))
                    .and_then(|set| {
                        let written = |prop| written(set, prop);
                        let text = written(PropId::AccessibilityValueText);
                        if own {
                            text.or_else(|| written(PropId::AccessibilityValueNow))
                        } else {
                            text
                        }
                    })
                {
                    fields.text = Some(text.try_string().map_err(fault)?);
                }
            }
            fields.role = fields.role.or(implicit_role);
            #[cfg(exact_access_sets)]
            if fields.role.is_none() {
                let tag = row.properties.string(StringProperty::SemanticTag);
                fields.role = tag
                    .and_then(|tag| tag.with_str(carried::table_role))
                    .map(|role| role as u32);
            }
            #[cfg(any(exact_host_appkit, exact_android_canvas))]
            if fields.text.is_none() && crate::submit::selects_runs(self, site) {
                fields.text = Some(String::new());
            }
            fields
        };
        // The image companion replaces the box after roles and hints have been published.
        let (default_role, decorative) = if cfg!(all(
            exact_advisory,
            not(any(exact_canvas_images, exact_host_appkit))
        )) && site.node_type == NodeType::Image as u8
        {
            (exact_scene::Role::Image, true)
        } else {
            (kind.role(), kind.decorative_when_unnamed())
        };
        let authored = fields.authored_role(
            default_role as u32,
            decorative,
            exact_scene::Role::None as u32,
        );
        let role = authored.unwrap_or(default_role as u32);
        // UIKit gives a plain text its access itself, unless the text has this row.
        #[cfg(all(exact_access_options, not(exact_host_appkit)))]
        let placed = carried_ref.is_some_and(carried::places_touch);
        #[cfg(not(all(exact_access_options, not(exact_host_appkit))))]
        let placed = false;
        if authored.is_some() || state.0 != 0 || placed {
            #[cfg(exact_native)]
            if (cfg!(exact_host_appkit) || crate::native::UIKIT_BAR_MENUS)
                && role == exact_scene::Role::Group as u32
            {
                use exact_core::style_ir::{Display, FlexDirection};
                if computed_style.as_ref().is_some_and(|style| {
                    style.display == Display::Flex && style.flex_direction == FlexDirection::Row
                }) {
                    state.0 |= exact_scene::state::HORIZONTALGROUP;
                }
            }
            if helpers::custom_segments::<SELECT>(role, row) {
                state.0 |= exact_scene::state::CUSTOMSEGMENTS;
            }
            side(
                sides,
                exact_scene::Authored::new(node, role, state.0, state.1),
            );
        }
        #[cfg(all(exact_native, any(exact_host_appkit, exact_pointer_events)))]
        if self.pointer {
            // Only macOS shows an authored cursor.
            let cursor = paint.as_ref().filter(|_| cfg!(exact_host_appkit));
            let cursor = cursor.map(|p| p.cursor).unwrap_or_default();
            let pressable = flags & exact_scene::flag::PRESSABLE != 0;
            crate::carried::pointer_target(&self.plan, site, node, cursor, pressable, sides);
        }
        #[cfg(any(
            exact_inline_atoms,
            exact_text_language,
            not(any(target_os = "android", target_os = "ios", exact_no_scene_colours))
        ))]
        let labelled = fields.label.is_some();
        if let Some(label) = fields.label {
            insert(sides, exact_scene::Label::new(node), label);
        }
        #[cfg(exact_access_sets)]
        if let Some(facts) = carried_ref.and_then(carried::WidgetFacts::read) {
            // -1 is a total that the author does not know.
            let total = |written: Option<i32>| written.unwrap_or(-2) as u32;
            let row = exact_scene::AccessSet {
                node,
                position: facts.position as u32,
                size: total(facts.size),
                rows: total(facts.rows),
                columns: total(facts.columns),
                row: facts.row as u32,
                column: facts.column as u32,
                multiselectable: facts.multiselectable.map_or(0, |on| 1 + u32::from(on)),
                ..Default::default()
            };
            insert(sides, row, facts.role_description.unwrap_or_default());
        }
        #[cfg(exact_shortcuts)]
        if let Some(keys) = carried::shortcut_prop(&row.properties) {
            insert(sides, exact_scene::Shortcut::new(node), keys);
        }
        #[cfg(any(exact_advisory, exact_native))]
        let advice = carried::advisory(kind, role, carried_ref).map_err(fault)?;
        #[cfg(exact_access_options)]
        let advice = carried::access_options(advice, carried_ref).map_err(fault)?;
        #[cfg(any(exact_advisory, exact_native))]
        if let Some(text) = advice {
            insert(sides, exact_scene::AdvisoryTitle::new(node), text);
        }
        #[cfg(all(
            any(exact_native, not(exact_core_no_std)),
            any(
                exact_scroll_zoom,
                exact_image_fade,
                not(any(target_os = "android", target_os = "ios", exact_no_scene_colours))
            )
        ))]
        if let Some(set) = carried_ref {
            carried::publish_optional(sides, node, kind, set).map_err(fault)?;
        }
        #[cfg(all(exact_native, exact_host_appkit))]
        if let Some(carried) = carried_ref {
            crate::carried::keyboard_hints(carried, node, role, sides).map_err(fault)?;
        }
        #[cfg(exact_native)]
        if let Some(carried) = carried_ref {
            let [menu_placement, key_shortcuts] =
                [PropId::MenuPlacement, PropId::AccessibilityKeyShortcuts].map(|id| {
                    crate::carried::column_text(carried, id)
                        .and_then(|s| s.try_string().ok())
                        .unwrap_or_default()
                });
            #[cfg(all(exact_list_selection, exact_host_appkit))]
            let takes_keys = self
                .plan
                .nodes
                .get(site.declaration as usize)
                .is_some_and(|n| exact_core_plan::lists::takes_menu_keys(&self.plan, &n));
            #[cfg(not(all(exact_list_selection, exact_host_appkit)))]
            let takes_keys = false;
            if !menu_placement.is_empty() || !key_shortcuts.is_empty() || takes_keys {
                let title = sides
                    .labels
                    .get(&u64::from(node))
                    .map(|(_, s)| s.as_str())
                    .filter(|s| !s.is_empty())
                    .or_else(|| fields.text.as_deref().filter(|s| !s.is_empty()))
                    .unwrap_or("");
                let disabled = (item.flags & exact_scene::flag::DISABLED) != 0;
                use exact_scene::state::{CHECKED, PRESSED, SELECTED};
                let checked = state.0 & (CHECKED | PRESSED | SELECTED) != 0;
                let flags =
                    u32::from(disabled) | (u32::from(checked) << 1) | (u32::from(takes_keys) << 2);
                let spec = format!(
                    "{}:{menu_placement}{}:{key_shortcuts}{}:{title}",
                    menu_placement.len(),
                    key_shortcuts.len(),
                    title.len(),
                );
                insert(sides, exact_scene::MenuCommand::new(node, flags), spec);
                if !key_shortcuts.trim().is_empty() {
                    insert(sides, exact_scene::Shortcut::new(node), key_shortcuts);
                }
            }
        }
        if let Some((level, size, weight)) = fields.heading {
            side(sides, exact_scene::Heading::new(node, level, size, weight));
        }
        let is_markdown =
            !cfg!(exact_no_markdown) && kind == Kind::Text && carried::markdown_in(carried_ref);
        if let Some(mut text) = fields.text {
            let record = Text::new(node);
            #[cfg(exact_native)]
            let record = crate::submit::text_record(self, site, record);
            if kind == Kind::Text {
                let transform = computed_style.as_deref().map_or(0, |s| s.text_transform());
                // The Markdown reader transforms the words it shows, never the source.
                if transform != 0 && !is_markdown {
                    text =
                        exact_core::style_ir::apply_text_transform(&text, transform).into_owned();
                }
                #[cfg(not(any(exact_core_no_std, exact_no_markdown)))]
                if is_markdown {
                    #[cfg(not(exact_inline_atoms))]
                    let pieces = carried::markdown_pieces(&text, transform);
                    #[cfg(exact_inline_atoms)]
                    let (pieces, pills) = self.atoms.read(
                        &self.plan,
                        &row.properties,
                        &text,
                        transform,
                        #[cfg(exact_atom_press)]
                        self.hears_atoms(site),
                    );
                    #[cfg(exact_inline_atoms)]
                    if let Some(name) = pills.spoken.clone().filter(|_| !labelled) {
                        insert(sides, exact_scene::Label::new(node), name);
                    }
                    #[cfg(exact_native)]
                    if record.selectable != 0 {
                        carried::publish_markdown_links(sides, node, &row.properties, &pieces);
                    }
                    #[cfg(exact_markdown_labels)]
                    let displayed = carried::markdown::publish(
                        pieces,
                        core,
                        row.id,
                        node,
                        sides,
                        #[cfg(exact_inline_atoms)]
                        pills,
                    )?;
                    #[cfg(not(exact_markdown_labels))]
                    let displayed = pieces.into_iter().map(|piece| piece.text).collect();
                    text = displayed;
                }
                #[cfg(exact_typography)]
                if let Some(row) = extended {
                    let hyphens = crate::viewport::paragraph_hyphens(row.typography.hyphens);
                    text = hyphens.shown(text.into()).into_owned();
                }
            }
            insert(sides, record, text);
        }
        #[cfg(exact_tier2_text)]
        if kind == Kind::Text {
            if let Some(wire) = core.glyph_lines(row.id) {
                insert(sides, exact_scene::GlyphLines::new(node, 0), wire);
            }
        }
        #[cfg(any(
            exact_text_language,
            not(any(target_os = "android", target_os = "ios", exact_no_scene_colours))
        ))]
        {
            // UIKit and AppKit keep the text of an editor in the system's language.
            let typeset = fields.typography.is_some()
                && (kind != Kind::Field || cfg!(not(any(target_os = "ios", exact_host_appkit))));
            // A screen reader also reads the name, and on Android the description, of an element
            // that shows no text of its own.
            let named = cfg!(any(
                target_os = "ios",
                exact_host_appkit,
                exact_android_canvas
            )) && labelled
                || cfg!(exact_android_canvas)
                    && carried_ref.is_some_and(|set| {
                        carried::column_text(set, PropId::AccessibilityHint).is_some()
                    });
            if let Some(row) = extended.filter(|_| typeset || named || picker) {
                let language = exact_schema::Language::from_bytes(row.typography.language.bytes());
                if !language.tag().is_empty() {
                    let row = exact_scene::TextLanguage::new(node);
                    insert(sides, row, language.tag().into());
                }
            }
        }
        #[cfg(any(
            exact_text_size_limit,
            not(any(target_os = "android", target_os = "ios", exact_no_scene_colours))
        ))]
        if kind.drawn_by_role() || kind == Kind::NativeView {
            let limit = row.layout.map_or(0, |l| l.text_limit());
            if limit != 0 {
                side(sides, exact_scene::TextSizeLimit::new(node, limit.into()));
            }
        }
        if let Some(text) = fields.typography {
            // Android draws text and sets up its editors with the size layout measured.
            // Native headings keep their own size, even with an app-defined root.
            let resolved = cfg!(exact_android_canvas)
                || (SELECT & exact_core_plan::ROOT_FONT != 0 && self.root_font);
            #[cfg(exact_host_appkit)]
            let resolved = resolved
                && (core.body_font().app_selected()
                    || match kind {
                        Kind::Field | Kind::Select => computed_style
                            .as_deref()
                            .is_none_or(|style| style.button_configuration()[1] == 0),
                        Kind::Text => row
                            .layout
                            .and_then(|layout| layout.parent)
                            .and_then(|parent| core.computed_style(parent))
                            .is_none_or(|style| style.button_configuration()[1] == 0),
                        _ => true,
                    });
            let size = text.font.or_else(|| {
                row.layout
                    .filter(|_| resolved && fields.heading.is_none())
                    .map(|layout| layout.text.size(layout.font_size))
            });
            if let Some(font) = size {
                side(sides, Font::new(node, font));
            }
            if let Some([l, d]) = text.color {
                side(sides, TextColour::new(node, l, d));
            }
            #[cfg(any(
                exact_text_line_ink,
                not(any(target_os = "android", target_os = "ios", exact_no_scene_colours))
            ))]
            if kind == Kind::Text {
                let [underline, through] =
                    (computed_style.as_deref()).map_or([None; 2], |s| s.line_inks());
                let lines = u32::from(underline.is_some()) | u32::from(through.is_some()) << 1;
                if lines != 0 {
                    let [underline_light, underline_dark] = underline.unwrap_or_default();
                    let [through_light, through_dark] = through.unwrap_or_default();
                    side(
                        sides,
                        exact_scene::TextLineInk {
                            node,
                            lines,
                            underline_light,
                            underline_dark,
                            through_light,
                            through_dark,
                        },
                    );
                }
            }
            if text.weight != 0 || text.alignment != 0 || is_markdown || cfg!(exact_typography) {
                let style = TextStyle {
                    node,
                    alignment: text.alignment,
                    weight: text.weight,
                    own_weight: text.own_weight,
                    ..Default::default()
                };
                #[cfg(exact_typography)]
                let style = {
                    let t = extended.map_or_else(Default::default, |r| r.typography);
                    let ws = exact_schema::WhiteSpace::from_wire(t.whitespace)
                        .ok_or("publish a valid white-space operand")?;
                    TextStyle {
                        direction: text.direction,
                        clamp: t.clamp,
                        hyphens: crate::viewport::paragraph_hyphens(t.hyphens) as u32,
                        trim: t.text_box_trim().into(),
                        edge: t.text_box_edge().into(),
                        overflow: t.overflow.into(),
                        spacing: f32::from_bits(t.spacing),
                        decoration: extended.map_or(0, |r| r.decoration.into()),
                        slant: text.face.slant.into(),
                        numeric: {
                            let bits = u32::from(text.face.numeric);
                            #[cfg(exact_numerals)]
                            let bits = bits | (u32::from(t.content_transition()) << 6);
                            bits
                        },
                        family: text.face.family.into(),
                        whitespace: crate::viewport::text_white_space(
                            site.node_type == NodeType::TextInput as u8,
                            is_markdown,
                            ws,
                        ) as u32,
                        baseline: text.baseline,
                        line_height_set: text.has_line_height.into(),
                        line_height: text.line_height,
                        ..style
                    }
                };
                side(sides, style);
            }
        }
        finish(item, host.children)
    }
}

#[path = "publication_helpers.rs"]
pub(crate) mod helpers;
#[cfg(any(
    exact_hover_look,
    not(any(target_os = "android", target_os = "ios", exact_no_scene_colours))
))]
#[path = "publication/hover.rs"]
mod hover;
use helpers::fault;
pub(super) use helpers::{is_split_placeholder, navigates, Keyed, Projection, Staged};
#[cfg(not(any(
    exact_core_no_std,
    target_os = "android",
    target_os = "ios",
    exact_no_scene_colours
)))]
pub use hover::HeldLooks;

#[cfg(test)]
#[path = "publication_tests.rs"]
mod tests;
