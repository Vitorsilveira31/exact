//! The controls of a page's `header` that the native bar takes.

use super::bars::{bar_disabled, bottom_toolbar, is_header, search_fields};
use super::{appearance_none, has_prop, literal_string, may_return_word, names_role, node_styles};
use exact_apple_stamp::popovers::last_prop;
use exact_core_plan::{handles, literal_text, literal_value, BindingKey, ComponentCache, Mounts};
use exact_plan::{EventKind, NodesId, NodesRow, Plan, Value};
use exact_schema::{NodeType, PropId, StyleId};
use std::collections::BTreeSet;
use std::iter::successors;

/// The headers that a page can show as its bar, by the rule of `exact_schema::bars::header_shape`.
pub(super) fn bars(plan: &Plan, mounts: &Mounts) -> BTreeSet<NodesId> {
    // The first non-metadata child supplies the bar. A conditional child can
    // disappear, so only an earlier fixed sibling rules out a header.
    let mut first = vec![u32::MAX; plan.nodes.len()];
    for node in plan.nodes.iter() {
        if let Some(parent) = node.parent {
            if !NodeType::from_wire(node.node_type).is_some_and(NodeType::is_metadata) {
                let slot = &mut first[parent.0 as usize];
                *slot = (*slot).min(node.order);
            }
        }
    }
    let page = |route: &NodesRow| {
        has_prop(plan, route, PropId::NavigationKey) && !bar_disabled(plan, route)
    };
    let mut bars = BTreeSet::new();
    mounts.visit_child_sites(|id, parent, order| {
        let header = plan.node(id);
        if order <= first[parent.0 as usize]
            && is_header(plan, &header)
            && !appearance_none(plan, &header)
            && page(&plan.node(parent))
        {
            bars.insert(id);
        }
    });
    bars
}

/// The pages that show a header as their bar in every state.
pub(super) fn always(plan: &Plan, mounts: &Mounts) -> BTreeSet<NodesId> {
    let fixed = |id: &NodesId| {
        let header = plan.node(*id);
        // A conditional sibling before the header would take its place.
        (header.parent).is_some_and(|page| plan.node(page).arm == header.arm)
            && header.order == 0
            && !has_prop(plan, &header, PropId::Popover)
            && !node_styles(plan, &header)
                .any(|b| b.is_style(StyleId::Display) && may_return_word(plan, &b, "none"))
    };
    (bars(plan, mounts).iter().filter(|id| fixed(id)))
        .filter_map(|&id| plan.node(id).parent)
        .collect()
}

/// Whether this is the page that Contract adds for an unknown address. It repeats the only title
/// of its header in its text.
pub(super) fn added_page(plan: &Plan, page: NodesId) -> bool {
    let within = |node: &NodesRow| node.parent.and_then(|id| plan.node(id).parent) == Some(page);
    let in_header = |node: &NodesRow| {
        node.parent
            .is_some_and(|id| is_header(plan, &plan.node(id)))
    };
    let mut marked = false;
    plan.nodes.iter().filter(within).all(|node| {
        marked |= literal_text(plan, &node, PropId::TestId) == Some("not-found-title");
        !in_header(&node) || literal_text(plan, &node, PropId::Text) == Some("Not Found")
    }) && marked
}

/// Whether UIKit presents a page with a header or a bottom toolbar, which its bars show.
pub(crate) fn presented(plan: &Plan) -> bool {
    if plan.router.is_none() {
        return false;
    }
    // Contract gives each navigation root a `navigationBack`, empty when the author wrote none.
    let root = |node: &NodesRow| has_prop(plan, node, PropId::NavigationBack);
    let mut cache = ComponentCache::default();
    let mounts = Mounts::new(plan, &mut cache);
    let mut toolbar = false;
    mounts.visit_child_sites(|id, parent, _| {
        let page = plan.node(parent);
        toolbar |= bottom_toolbar(plan, &plan.node(id))
            && has_prop(plan, &page, PropId::NavigationKey)
            && !root(&page);
    });
    let header = |id| {
        (plan.node(id).parent).is_none_or(|page| !root(&plan.node(page)) && !added_page(plan, page))
    };
    plan.nodes.iter().any(|node| root(&node))
        && (toolbar || bars(plan, &mounts).into_iter().any(header))
}

/// What the bar of a page can hold besides text.
#[derive(Default)]
pub struct Controls {
    /// A button or a link.
    pub action: bool,
    /// A search field.
    pub search: bool,
    /// A tab list.
    pub segments: bool,
    /// A decorative bundled image beside the heading.
    pub wordmark: bool,
}

/// The controls that the engine can take out of a page with its header, by the rule of
/// `exact_schema::bars::header_shape`. A control counts when the plan cannot decide, because a
/// missed one would be visible nowhere.
pub fn controls(plan: &Plan) -> Controls {
    use PropId::{Popover, SemanticTag};
    let mut cache = ComponentCache::default();
    let mounts = Mounts::new(plan, &mut cache);
    let never = |node: &NodesRow| {
        let mut styles = node_styles(plan, node)
            .filter(|b| b.is_style(StyleId::Display))
            .peekable();
        styles.peek().is_some() && styles.all(|b| literal_string(plan, b.expr) == Some("none"))
    };
    let mut bars = bars(plan, &mounts);
    bars.retain(|&id| !never(&plan.node(id)));
    if plan.router.is_none() || bars.is_empty() {
        return Controls::default();
    }
    let is = |node: &NodesRow, prop, word| {
        last_prop(plan, node, prop).is_some_and(|b| literal_string(plan, b.expr) == Some(word))
    };
    // A popover, a dialog, a tablist and a box that is never displayed keep their controls.
    let keeps = |id| {
        let node = plan.node(id);
        has_prop(plan, &node, Popover)
            || is(&node, SemanticTag, "dialog")
            || is(&node, PropId::AccessibilityRole, "tablist")
            || never(&node)
    };
    // The bars that a node reaches without a keeper in between.
    let held = |node: &NodesRow| {
        let end = |id, _, _| keeps(id) || bars.contains(&id);
        let mut ids = mounts.ancestors_until(node.parent, node.arm, None, end);
        ids.retain(|id| bars.contains(id));
        ids
    };
    // A heading that is always there makes the first pressable around it the title.
    let shown = |node: &NodesRow| {
        !node_styles(plan, node).any(|b| {
            b.is_style(StyleId::Display)
                && literal_string(plan, b.expr).is_none_or(|value| value == "none")
        })
    };
    let around = |node: &NodesRow| {
        successors(node.parent, |&id| {
            let node = plan.node(id);
            node.parent.filter(|_| shown(&node) && !keeps(id))
        })
    };
    let titles: BTreeSet<_> = (plan.nodes.iter())
        .filter(|node| {
            node.node_type == NodeType::Text as u8
                && is(node, PropId::AccessibilityRole, "heading")
                && shown(node)
        })
        .flat_map(|node| around(&node))
        .collect();
    let mut groups = BTreeSet::new();
    let mut pairs = BTreeSet::new();
    mounts.visit_child_sites(|id, parent, _| {
        if bars.contains(&parent) {
            groups.insert(id);
        }
        let node = plan.node(id);
        if node.node_type == NodeType::Text as u8
            && is(&node, PropId::AccessibilityRole, "heading")
            && !last_prop(plan, &node, PropId::AccessibilityHeadingLevel)
                .is_some_and(|b| literal_value(plan, &b) == Some(Value::Number(1.0)))
            && !never(&node)
        {
            pairs.insert(parent);
        }
    });
    let mut wordmark = false;
    mounts.visit_child_sites(|id, parent, _| {
        let node = plan.node(id);
        wordmark |= groups.contains(&parent)
            && pairs.contains(&parent)
            && node.node_type == NodeType::Image as u8
            && last_prop(plan, &node, PropId::ImageSource).is_some_and(|b| {
                literal_string(plan, b.expr).is_none_or(|src| src.starts_with("assets/"))
            })
            && last_prop(plan, &node, PropId::AccessibilityLabel)
                .is_some_and(|b| literal_string(plan, b.expr).is_none_or(str::is_empty))
            && !never(&node)
            && !held(&node).is_empty();
    });
    let mut tapped = BTreeSet::new();
    let mut nodes = (0..).map(NodesId).zip(plan.nodes.iter());
    Controls {
        wordmark,
        action: nodes.any(|(id, node)| {
            if keeps(id) {
                return false;
            }
            let held = held(&node);
            if titles.contains(&id) && handles(plan, &node, EventKind::Press) {
                // A loop or a component can put more than one title in a bar.
                let own = around(&node).any(|id| held.contains(&id));
                return !held.is_empty() && !own || held.into_iter().any(|bar| !tapped.insert(bar));
            }
            !held.is_empty() && bar_action(plan, &node, titles.contains(&id))
        }),
        search: search_fields(plan).any(|node| !never(&node) && !held(&node).is_empty()),
        segments: plan.nodes.iter().any(|node| {
            last_prop(plan, &node, PropId::AccessibilityRole)
                .is_some_and(|b| names_role(plan, b.expr, &["tablist"]))
                && !never(&node)
                && !held(&node).is_empty()
        }),
    }
}

/// Whether a bar can show a node as a button. `title` is a node that always holds a heading and
/// is not the title itself.
fn bar_action(plan: &Plan, node: &NodesRow, title: bool) -> bool {
    use PropId::{AccessibilityRole, Commandfor, Disabled, Href, Popovertarget};
    let prop = |prop| last_prop(plan, node, prop);
    let named = |key| prop(key).is_some_and(|b| literal_string(plan, b.expr) != Some(""));
    let role = |name| prop(AccessibilityRole).is_some_and(|b| names_role(plan, b.expr, &[name]));
    let off = |b| literal_value(plan, &b) == Some(Value::Bool(false));
    let opens = named(Commandfor) || named(Popovertarget);
    if title || opens {
        return opens;
    }
    handles(plan, node, EventKind::Press)
        || named(Href)
        || role("link")
        || role("button") && prop(Disabled).is_some_and(|b| !off(b))
}
