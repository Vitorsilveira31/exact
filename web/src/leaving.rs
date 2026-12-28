//! Keeps the elements that leave in the document until the whole patch is written.
//!
//! A turn that is refused while it writes must leave a draft, the focus, a scroll position and an
//! open popover as they were, and a browser discards them when it takes the element out. So the
//! walk steps over an element that leaves, and the outermost patch removes them all at its end. A
//! turn that moves to another address removes them once the browser has taken the address.
use crate::control_emission::{pick, RowHooks};
use crate::events::Template;
use crate::plan::Plan;
use exact_kernel_style::{NodeType, PropId};
use exact_plan::ArmsId;
use std::collections::BTreeSet;

/// The arms whose region can change its rows. A page of one route never draws the other arms of the
/// route's match, and never leaves its own.
fn changing_arms(plan: &Plan) -> BTreeSet<ArmsId> {
    let changes = |id: u32, region: &exact_plan::RegionsRow| {
        plan.route_arm(id).is_none()
            && crate::bindings::constant_condition(plan, region).is_none()
            && crate::active::inputs_change(plan, vec![region.subject, region.key])
    };
    (0..)
        .zip(plan.regions.iter())
        .filter(|(id, region)| changes(*id, region))
        .flat_map(|(_, region)| region.arms.iter())
        .collect()
}

/// Which elements that can leave hold state that no row describes.
#[derive(Clone, Copy, Default)]
pub(crate) struct Held {
    pub any: bool,
    /// One is in a row of a windowed list, which patches its slots on its own.
    pub rows: bool,
    /// A step after the walk reads the elements of the page.
    pub steps: bool,
    /// The hold can last through the whole commit of a route.
    pub routed: bool,
}

pub(crate) fn held(plan: &Plan, media: bool) -> Held {
    use NodeType::*;
    let changing = changing_arms(plan);
    let mut held = Held {
        steps: media || crate::head::enabled(plan) || crate::routes::split::selected(plan),
        routed: plan.router.is_some(),
        ..Held::default()
    };
    for (site, node) in plan.view_nodes() {
        let holds = crate::regions::emitted_node(plan, &node)
            && crate::projection::props::idref::arms(plan, site)
                .iter()
                .any(|arm| changing.contains(arm))
            && (matches!(
                NodeType::from_wire(node.node_type),
                Some(TextInput | Video | WebView | NativeView)
            ) || crate::projection::props::has_prop(plan, site, PropId::Popover)
                || crate::projection::props::dialog(plan, &node)
                || crate::projection::nodes::plan_element(plan, &node)
                    .is_ok_and(|(tag, _)| tag == "select")
                || crate::route_scroll::is_scroller(plan, site, &node));
        held.any |= holds;
        held.rows |= holds && crate::list_window::contains_node(plan, &node);
    }
    held
}

/// During a patch, `gone` maps each element that leaves to its parent. A patch that throws forgets
/// them, and drops the row identities above each, so that the next patch compares those rows again.
const HOLD: &str = "let gone;const stay=n=>{while(gone.has(n))n=n.nextElementSibling;return n;}/*steps*/;\
function dropGone(){for(const [node,parent]of gone??[])/*remove*/gone?.clear();}\
function holdGone(run){const held=gone;gone=new Map();try{run();dropGone();}\
catch(error){for(let [node,parent]of gone){node._row=null;/*restore*/for(;parent;parent=parent.parentNode)parent._rows=parent._row=null;}/*rows*/throw error;}\
finally{gone=held;}}\
function patch(...args){/*join*/holdGone(()=>patchHeld(...args));}function patchHeld(";

/// Whether an element is in one that leaves.
const STEPS: &str = ",isLeaving=n=>[...gone?.keys()??[]].some(node=>node.contains?.(n))";

/// A windowed list patches its slots inside the patch of the page, and drops none before its end.
/// The list shows its last rows again in the next frame, when the state of the turn is undone too.
const HOLD_ROWS: &str = "function patchSlots(parent,rows){(gone?patchHeld:patch)(parent,rows);}";
const UNDO_ROWS: &str = "for(const [state,row]of gone.lists??[]){state.refused=row;state.queue();}";

/// A list region is a range of nodes and has a map of its own. `gone` maps such a node to its
/// owner and key; the nodes inside a range that leaves map to nothing.
const HOLD_RANGE: &str = "function viewportLeave(parent,node,key){if(!node.nodeType)viewportNodes(node,n=>gone.set(n));gone.set(node,[parent.unit||parent,key]);}";

/// A loop with one selected row draws its rows from its own script, inside the patch of the page.
/// It remembers its nodes only when none leaves, so it compares every row after a refusal.
pub(crate) fn selection(source: &mut String) -> Result<(), String> {
    source.patch("patch(parent,rows,true)", "patchHeld(parent,rows,true)")?;
    source.patch("={nodes:", "=gone.size?undefined:{nodes:")
}

/// Turns the complete patcher into one that steps over the elements that leave. Runs after every
/// other rewrite of the walk, whose anchors it changes.
pub(crate) fn wire(
    dom: &mut String,
    hooks: &RowHooks,
    lists: bool,
    held: Held,
) -> Result<(), String> {
    // With exits, the function that owns the live children has another name.
    let entry = if dom.contains("function patchContent(") {
        "patchContent("
    } else {
        "patch("
    };
    for (from, to) in [
        (
            "cursor=parent.firstElementChild;",
            "cursor=stay(parent.firstElementChild);",
        ),
        (
            "cursor=parent.firstElementChild,focus;",
            "cursor=stay(parent.firstElementChild),focus;",
        ),
        (
            "cursor=node.nextElementSibling",
            "cursor=stay(node.nextElementSibling)",
        ),
        (
            "cursor=cursor.nextElementSibling",
            "cursor=stay(cursor.nextElementSibling)",
        ),
        (
            "cursor=sheet.nextElementSibling",
            "cursor=stay(sheet.nextElementSibling)",
        ),
        (
            "node===cursor?.nextElementSibling",
            "node===stay(cursor?.nextElementSibling)",
        ),
        ("patch(node,row.children", "patchHeld(node,row.children"),
    ] {
        *dom = dom.replace(from, to);
    }
    let retire = hooks.remove_now();
    let mut hold = HOLD.replace("function patch(", &format!("function {entry}"));
    if lists {
        *dom = dom
            .replace("patch(unit,row.children", "patchHeld(unit,row.children")
            .replace("patch(edge,added", "patchHeld(edge,added");
        dom.patch(
            "node!==parent.end&&!node._viewportEdge&&!node.dataset?.k",
            "node!==parent.end&&(gone.has(node)||!node._viewportEdge&&!node.dataset?.k)",
        )?;
        // A range that adopts markup walks over its neighbours to find its two ends.
        for next in ["first.previousSibling", "last.nextSibling"] {
            let owned = format!("slots.has({next}?.dataset?.k)");
            *dom = dom.replace(&owned, &format!("({owned}||gone.has({next}))"));
        }
        if dom.contains("const edge={") {
            dom.after("const edge={", "unit,")?;
        }
        hold.patch(
            "/*restore*/",
            "if(!parent)continue;const [owner,key]=parent;owner._rows=null;owner._slots?.set(key,node);parent=owner.physical||owner;",
        )?;
        hold.insert_str(0, HOLD_RANGE);
        hold.patch("/*remove*/", &format!("if(parent){retire}"))?;
    } else {
        hold.patch("/*restore*/", "")?;
        hold.patch("/*remove*/", &retire)?;
    }
    // With exits, the copies take their places after the walk, so the elements leave before that.
    let join = held.routed && !hooks.exits;
    hold.patch(
        "/*join*/",
        pick(join, "if(args[0]===r&&gone)return patchHeld(...args);"),
    )?;
    hold.patch("/*steps*/", pick(held.steps, STEPS))?;
    hold.patch("/*rows*/", pick(held.rows, UNDO_ROWS))?;
    if held.rows {
        hold.insert_str(0, HOLD_ROWS);
        let leave = if lists {
            "viewportLeave(slot.parentElement,slot,slot._k??slot.dataset.k)"
        } else {
            "gone.set(slot,slot.parentElement)"
        };
        hold.insert_str(0, &format!("function windowLeave(slot){{{leave};}}"));
    }
    dom.patch(&format!("function {entry}"), &hold)
}

#[cfg(test)]
#[path = "leaving_tests.rs"]
mod tests;
