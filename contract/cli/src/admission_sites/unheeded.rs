use super::*;

/// What `target` accepts and does nothing with, and rows its window cannot reach.
pub fn unheeded_uses(plan: &Plan, target: &str) -> Vec<(AdmissionSite, String)> {
    use exact_core_plan::{presentation, BindingKey as _, Declaration};
    let native = matches!(target, "android" | "ios" | "macos");
    let rows = native.then(|| crate::page_growth::unscrolled_rows(plan));
    let mut uses = Vec::from_iter(rows.flatten());
    if matches!(target, "ios" | "macos") {
        for (index, node) in plan.nodes.iter().enumerate() {
            let shared = |id: &BindingsId| plan.binding(*id).is_prop(PropId::SharedElement);
            let Some(id) = node.bindings.iter().find(shared) else {
                continue;
            };
            if node.node_type == NodeType::Text as u8
                && exact_core_plan::node_bindings(plan, &node).any(|b| {
                    b.is_style(StyleId::LayoutTransition)
                        && b.direct_text(plan).is_none_or(|text| {
                            exact_motion::Transitions::parse(text).is_ok_and(|rows| {
                                rows.matching(exact_motion::Property::Layout)
                                    .and_then(|row| row.native())
                                    .is_some_and(|t| t.duration + t.delay > 0.)
                            })
                        })
                })
            {
                continue;
            }
            let message = if target == "ios" {
                let page = |parent| {
                    exact_core_plan::node_bindings(plan, &plan.node(parent))
                        .any(|b| b.is_prop(PropId::NavigationKey))
                };
                if plan.router.is_some()
                    && exact_core_plan::ancestor_nodes(plan, node.parent, node.arm)
                        .into_iter()
                        .any(page)
                {
                    continue;
                }
                "On one iOS screen, this `sharedElement` appears in its new place at once. It can move between screens of a stack."
            } else {
                "macOS shows this `sharedElement` in its new place at once."
            };
            let site = AdmissionSite::NodeBinding(NodesId(index as u32), id);
            let instead = if node.node_type == NodeType::Text as u8 {
                " To move a label on one screen, give both texts the same name and an `-exact-layout-transition`."
            } else if node.node_type == NodeType::Image as u8 {
                " To grow a picture on one screen, keep one `image` mounted with `-exact-layout-transition` and change its `width` and `height`."
            } else {
                ""
            };
            uses.push((site, format!("{message}{instead}")));
        }
    }
    if matches!(target, "ios" | "macos") {
        uses.extend(dead_links(plan, target));
    }
    let reader = match target {
        "ios" => "iOS",
        "macos" => "macOS",
        "android" => "Android",
        "linux" => "Linux",
        _ => return uses,
    };
    let silent = |prop, tree_item: bool| match target {
        "macos" if prop == PropId::AccessibilityPosInSet => !tree_item,
        "macos" => !matches!(
            prop,
            PropId::AccessibilityRowCount
                | PropId::AccessibilityColCount
                | PropId::AccessibilityRowIndex
        ),
        // Android has no field for it.
        "android" => prop == PropId::AccessibilityReadOnly,
        // Neither GTK nor AccessKit passes these numbers to AT-SPI.
        "linux" => matches!(
            prop,
            PropId::AccessibilityRowCount
                | PropId::AccessibilityColCount
                | PropId::AccessibilityRowIndex
                | PropId::AccessibilityColIndex
        ),
        _ => true,
    };
    for (index, node) in plan.nodes.iter().enumerate() {
        for id in node.bindings.iter() {
            let binding = plan.binding(id);
            let Some(prop) = PropId::from_wire(binding.id).filter(|&prop| binding.is_prop(prop))
            else {
                continue;
            };
            let Some(attr) = prop.widget_aria() else {
                continue;
            };
            let tree_item = target == "macos"
                && prop == PropId::AccessibilityPosInSet
                && node.bindings.iter().any(|id| {
                    let role = plan.binding(id);
                    if !role.is_prop(PropId::AccessibilityRole) {
                        return false;
                    }
                    let mut item = false;
                    exact_core_plan::closed_string_words(plan, &role, |raw| {
                        item |= contract_lower::applied_role(raw) == Some("treeitem");
                    });
                    item
                });
            if silent(prop, tree_item) {
                let site = AdmissionSite::NodeBinding(NodesId(index as u32), id);
                uses.push((site, format!("{reader} does not tell its screen reader about `{}`. What people need to know there belongs in the `aria-label` of the element.", attr.name)));
            }
        }
    }
    if target != "android" {
        return uses;
    }
    let photos: BTreeSet<_> = (0..plan.nodes.len() as u32)
        .filter_map(|id| presentation::drag(plan, NodesId(id), true))
        .map(|(target, _)| target)
        .collect();
    let heard = heard_keys(plan);
    for (index, node) in plan.nodes.iter().enumerate() {
        for id in node.handlers.iter() {
            let sends = match plan.handler(id).event {
                EventKind::Key | EventKind::Keycapture | EventKind::Keyup
                    if heard.contains(&id) =>
                {
                    continue
                }
                // TalkBack sends it the arrow keys.
                EventKind::Key if exact_core_plan::is_own_spinbutton(plan, &node) => continue,
                EventKind::Key => "sends `keydown` only to a text field and to a `canvas` or `view` with `tabindex`, and to what is around it",
                EventKind::Keycapture => "sends `keycapture` only around a text field, or a `canvas` or `view` with `tabindex` and `keydown` or `keyup`",
                EventKind::Keyup => "sends `keyup` only to a text field and to a `canvas` or `view` with `tabindex`, and to what is around it",
                _ => continue,
            };
            let site = AdmissionSite::Handler(NodesId(index as u32), id);
            uses.push((site, format!("Android {sends}, so this action never runs, even with a hardware keyboard. Offer the same action as a button, or as `submit` on a field.")));
        }
        for id in node.bindings.iter() {
            let binding = plan.binding(id);
            let style = [StyleId::Animation, StyleId::ExitAnimation]
                .into_iter()
                .find(|&style| binding.is_style(style));
            let Some(style) = style else { continue };
            let exit = style == StyleId::ExitAnimation;
            let (mut plays, mut paints) = (false, false);
            let known = exact_core_plan::binding_closed_values(plan, &binding, |value| {
                let list = exact_core_plan::parse_keyframe_animation(plan, exit, &value)?;
                if let Declaration::KeyframeAnims(list) = list {
                    plays = true;
                    let mut stops = list.entries().iter().flat_map(|a| a.stops.iter());
                    paints |= stops.any(|stop| stop.background.is_some());
                }
                Some(())
            });
            let owner = NodesId(index as u32);
            let message = if !plays && known.is_some() {
                continue;
            } else if !exit
                && (presentation::may_have_gesture(plan, &node) || photos.contains(&owner))
            {
                "Android does not play `animation` on a box that a `gesture` or `transformDragFor` moves. Put the animation on a box around it or inside it."
            } else if exit && paints {
                "Android does not play the `background-color` of an exit animation. The view keeps its background."
            } else {
                continue;
            };
            uses.push((AdmissionSite::NodeBinding(owner, id), message.into()));
        }
    }
    uses
}

/// The key handlers on the way to and from each field, canvas or box that takes keys.
fn heard_keys(plan: &Plan) -> BTreeSet<HandlersId> {
    use EventKind::{Key, Keycapture, Keyup};
    let mut index = exact_core_plan::ComponentCache::default();
    let mounts = exact_core_plan::Mounts::new(plan, &mut index);
    let bubbling = exact_core_plan::bubbling_keys(plan);
    let mut heard = BTreeSet::new();
    let surfaces = exact_core_plan::key_surfaces(plan, &[Key, Keyup]);
    for target in surfaces.chain(exact_core_plan::text_fields(plan)) {
        let around = mounts.ancestors(&target);
        let handlers: Vec<_> = (target.handlers.iter())
            .chain(around.iter().flat_map(|&id| plan.node(id).handlers.iter()))
            .map(|id| (id, plan.handler(id)))
            .collect();
        let captures = handlers.iter().filter(|(_, h)| h.event == Keycapture);
        let captures: Vec<_> = captures.map(|(id, _)| *id).collect();
        let own = [Key, Keyup]
            .into_iter()
            .any(|event| exact_core_plan::handles(plan, &target, event));
        if !own && captures.is_empty() {
            continue;
        }
        heard.extend(captures);
        for event in [Key, Keyup] {
            for (id, handler) in handlers.iter().filter(|(_, h)| h.event == event) {
                heard.insert(*id);
                if !bubbling.contains(&handler.action) {
                    break;
                }
            }
        }
    }
    heard
}

/// The Markdown texts that show a web link of their own code as plain words. A link that arrives
/// in state or in a reply cannot be known here, unless the text asks for links.
fn dead_links(plan: &Plan, target: &str) -> Vec<(AdmissionSite, String)> {
    use exact_core_plan::BindingKey as _;
    let holds = |binding: &exact_plan::BindingsRow, part: &str| {
        exact_plan::bytecode::instructions(plan.code(binding.expr)).any(|op| {
            op.is_ok_and(|op| {
                op.op == Opcode::Str && plan.str(StrId(op.args[0] as u32)).contains(part)
            })
        })
    };
    let reader = if target == "ios" { "iOS" } else { "macOS" };
    let mut uses = Vec::new();
    for (index, node) in plan.nodes.iter().enumerate() {
        let find = |test: &dyn Fn(&exact_plan::BindingsRow) -> bool| {
            node.bindings.iter().find(|&id| test(&plan.binding(id)))
        };
        let markdown =
            |b: &exact_plan::BindingsRow| b.is_prop(PropId::Markup) && holds(b, "markdown");
        if node.node_type != NodeType::Text as u8 || find(&markdown).is_none() {
            continue;
        }
        let asks =
            find(&|b| b.is_prop(PropId::Dataset) && holds(b, "markdown-links") && holds(b, "true"));
        let selects = find(&|b| exact_core_plan::selection_binding(plan, b)).is_some();
        let written =
            find(&|b| b.is_prop(PropId::Text) && (holds(b, "](http://") || holds(b, "](https://")));
        let id = match (asks, written) {
            (Some(_), _) if selects => continue,
            (Some(id), _) | (None, Some(id)) => id,
            _ => continue,
        };
        uses.push((
            AdmissionSite::NodeBinding(NodesId(index as u32), id),
            format!("{reader} shows a link in this Markdown as plain words that cannot be pressed. To make it a link, write `user-select=\"text\" data-markdown-links=\"true\"` on the `text` and add \"markdown-links\" to `data` in app.json."),
        ));
    }
    uses
}
