//! Values supplied by the browser in addition to a handler's authored arguments.
use super::Graph;
use crate::{
    events::{self, Carried, Disposition},
    mode::ancestry,
    plan::Plan,
    projection::props,
};
use exact_kernel_style::{NodeType, PropId};
use exact_plan::{EventKind, HandlersRow, NodesId, NodesRow};
use std::{borrow::Cow, collections::BTreeMap};

type Parameter = (usize, usize);

fn parameter(plan: &exact_plan::Plan, handler: &HandlersRow, offset: usize) -> Option<Parameter> {
    let action = handler.action.0 as usize;
    let parameter = handler.args.len as usize + offset;
    (parameter < plan.actions[action].params.len as usize).then_some((action, parameter))
}

/// Whether an event hands over what a field holds.
fn carries_text(event: EventKind) -> bool {
    use Carried::*;
    let Disposition::Lowered(row) = events::disposition(event) else {
        return false;
    };
    matches!(
        row.carried,
        Text | Composition | Control | Key | Selection | Paste(_)
    )
}

pub(super) fn has_credential_events(plan: &exact_plan::Plan) -> bool {
    let mut handlers = plan.handlers.iter();
    handlers.any(|h| carries_text(h.event) && parameter(plan, &h, 0).is_some())
}

fn receivers<'p>(
    plan: &'p Plan<'_>,
    target: NodesId,
    takes: impl Fn(EventKind) -> bool + Copy + 'p,
) -> impl Iterator<Item = (NodesId, Cow<'p, HandlersRow>)> + 'p {
    ancestry(plan, Some(target)).flat_map(move |site| {
        plan.node(site)
            .handlers
            .iter()
            .map(move |id| (site, plan.handler(id)))
            .filter(move |(_, handler)| takes(handler.event))
    })
}

pub(super) fn control(node: &NodesRow) -> bool {
    matches!(
        NodeType::from_wire(node.node_type),
        Some(NodeType::TextInput | NodeType::Control)
    )
}

pub(super) fn seeds(plan: &Plan, fields: Vec<usize>) -> Vec<(usize, Vec<Parameter>)> {
    use EventKind::*;
    let mut seeds = Vec::new();
    for site in fields {
        let target = NodesId(site as u32);
        let parameters: Vec<_> = receivers(plan, target, carries_text)
            // The second record can carry the key or the full field value.
            .flat_map(|(_, handler)| {
                let detail = (events::keyboard(handler.event)
                    || matches!(
                        handler.event,
                        Input | Change | Compositionstart | Compositionend
                    ))
                .then(|| parameter(plan, &handler, 1))
                .flatten();
                parameter(plan, &handler, 0).into_iter().chain(detail)
            })
            .collect();
        if !parameters.is_empty() {
            seeds.push((site, parameters));
        }
    }
    seeds
}

fn shown_properties(carried: Carried, kind: Option<&str>) -> &'static [PropId] {
    use PropId::*;
    match (carried, kind) {
        (Carried::Checked, _) | (Carried::Control, Some("checkbox" | "switch")) => &[Checked],
        (Carried::Number, _) | (_, Some("range")) => &[Value, Min, Max, Step],
        (Carried::Text | Carried::Composition | Carried::Control, _) => &[Value],
        _ => &[],
    }
}

fn shown(
    graph: &mut Graph,
    plan: &Plan,
    target: NodesId,
    node: &NodesRow,
    options: &[NodesId],
) -> Result<(), String> {
    let kind = props::direct(plan, target.0 as usize, PropId::Type);
    for event in [
        EventKind::Input,
        EventKind::Change,
        EventKind::Compositionstart,
        EventKind::Compositionend,
    ] {
        let Disposition::Lowered(row) = events::disposition(event) else {
            continue;
        };
        for (site, handler) in receivers(plan, target, move |kind| kind == event) {
            let Some(primary) = parameter(plan, &handler, 0) else {
                continue;
            };
            let row = if site == target && node.node_type == NodeType::Control as u8 {
                events::on_control(row, kind.unwrap_or_default())
            } else {
                row
            };
            if let Some(detail) = parameter(plan, &handler, 1) {
                let start = graph.actions[primary.0].params;
                graph.edge(start + primary.1, start + detail.1);
                for property in [PropId::Value, PropId::Checked] {
                    connect(graph, plan, target, property, detail)?;
                }
            }
            for &property in shown_properties(row.carried, kind) {
                connect(graph, plan, target, property, primary)?;
            }
            for &option in options {
                if !connect(graph, plan, option, PropId::Value, primary)? {
                    connect(graph, plan, option, PropId::Text, primary)?;
                }
            }
        }
    }
    Ok(())
}

/// Leads what a property shows to a parameter. Tells whether the node has the property.
fn connect(
    graph: &mut Graph,
    plan: &Plan,
    site: NodesId,
    property: PropId,
    (action, parameter): Parameter,
) -> Result<bool, String> {
    let Some(binding) = props::binding(plan, site.0 as usize, property) else {
        return Ok(false);
    };
    let scope = graph.scope(plan.node(site).arm);
    let value = graph.code(plan, binding.expr, 0, scope, None)?;
    graph.edge(value, graph.actions[action].params + parameter);
    Ok(true)
}

pub(super) fn attach(graph: &mut Graph, plan: &Plan) -> Result<(), String> {
    let mut options = BTreeMap::<NodesId, Vec<NodesId>>::new();
    let mut navigation = Vec::new();
    for (site, node) in plan.nodes.iter().enumerate() {
        let site = NodesId(site as u32);
        if props::direct(plan, site.0 as usize, PropId::SemanticTag) == Some("option") {
            if let Some(select) = ancestry(plan, Some(site))
                .skip(1)
                .find(|&site| props::direct(plan, site.0 as usize, PropId::Type) == Some("select"))
            {
                options.entry(select).or_default().push(site);
            }
        }
        for handler in node.handlers.iter().map(|id| plan.handler(id)) {
            let Disposition::Lowered(row) = events::disposition(handler.event) else {
                continue;
            };
            match row.carried {
                Carried::Location => navigation.extend(parameter(plan, &handler, 0)),
                Carried::Selection => {
                    if let Some(p) = parameter(plan, &handler, 0) {
                        let properties: &[PropId] = if events::source_selection(plan, &node) {
                            &[PropId::Dataset]
                        } else {
                            &[PropId::Text, PropId::Value]
                        };
                        for &property in properties {
                            connect(graph, plan, site, property, p)?;
                        }
                    }
                }
                Carried::Scroll => scroll_key(graph, plan, site, &node, &handler)?,
                Carried::Fixed(_)
                | Carried::Focus
                | Carried::None
                | Carried::Text
                | Carried::Composition
                | Carried::Control
                | Carried::Checked
                | Carried::Files
                | Carried::Choices
                | Carried::Number
                | Carried::Key
                | Carried::ImageError
                | Carried::Drag(_)
                | Carried::Paste(_) => {}
            }
        }
    }
    for (site, node) in plan.nodes.iter().enumerate() {
        let target = NodesId(site as u32);
        if control(&node) {
            shown(
                graph,
                plan,
                target,
                &node,
                options.get(&target).map_or(&[][..], Vec::as_slice),
            )?;
        }
        if !navigation.is_empty() && props::has_prop(plan, site, PropId::Href) {
            let mut owners = receivers(plan, target, |kind| kind == EventKind::Navigate);
            // An unowned link uses the first live navigation handler.
            let parameters = owners.next().map_or(navigation.clone(), |(_, owner)| {
                parameter(plan, &owner, 0).into_iter().collect()
            });
            for parameter in parameters {
                connect(graph, plan, target, PropId::Href, parameter)?;
            }
        }
    }
    Ok(())
}

fn scroll_key(
    graph: &mut Graph,
    plan: &Plan,
    site: NodesId,
    node: &NodesRow,
    handler: &HandlersRow,
) -> Result<(), String> {
    let Some((action, parameter)) = parameter(plan, handler, 2) else {
        return Ok(());
    };
    if crate::list_window::pitch(plan, site).is_some_and(|window| window.scroll) {
        // Window admission selects a single keyed repetition owned by this list.
        let (_, region) = plan
            .regions_at(Some(site), node.arm)
            .next()
            .ok_or("a windowed scroll record needs its keyed list")?;
        let scope = graph.scope(region.arms.iter().next());
        let key = graph.code(plan, region.key, 0, scope, None)?;
        graph.edge(key, graph.actions[action].params + parameter);
    }
    Ok(())
}
