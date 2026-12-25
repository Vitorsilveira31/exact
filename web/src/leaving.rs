//! Keeps the elements that leave in the document until the whole patch is written.
//!
//! A turn that is refused while it writes must leave a draft, the focus, a scroll position and an
//! open popover as they were, and a browser discards them when it takes the element out. So the
//! walk steps over an element that leaves, and the outermost patch removes them all at its end.
use crate::control_emission::RowHooks;
use crate::events::Template;
use crate::plan::Plan;
use exact_kernel_style::{NodeType, PropId};
use exact_plan::{ArmsId, NodesId};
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

/// Whether an element that can leave holds state that no row describes.
pub(crate) fn holds_state(plan: &Plan) -> bool {
    use NodeType::*;
    let changing = changing_arms(plan);
    // A windowed list patches its slots on its own and drops their elements at once, so only a
    // region around the list can hold what is in one.
    let leaves = |site: NodesId, node: &exact_plan::NodesRow| {
        let list = crate::mode::ancestry(plan, crate::mode::parent(plan, node))
            .filter(|id| crate::list_window::pitch(plan, *id).is_some())
            .last();
        crate::regions::emitted_node(plan, node)
            && crate::projection::props::idref::arms(plan, list.unwrap_or(site).0 as usize)
                .iter()
                .any(|arm| changing.contains(arm))
    };
    plan.view_nodes().any(|(site, node)| {
        leaves(NodesId(site as u32), &node)
            && (matches!(
                NodeType::from_wire(node.node_type),
                Some(TextInput | Video | WebView | NativeView)
            ) || crate::projection::props::has_prop(plan, site, PropId::Popover)
                || crate::projection::props::dialog(plan, &node)
                || crate::route_scroll::is_scroller(plan, site, &node))
    })
}

/// `gone` maps each element that leaves to its parent. A patch that throws forgets them, and drops
/// the row identities above each, so that the next patch compares those rows again.
const HOLD: &str = "let gone=new Map();const stay=n=>{while(gone.has(n))n=n.nextElementSibling;return n;};\
function dropGone(){for(const [node,parent]of gone)/*remove*/gone=new Map();}\
function patch(...args){const held=gone;gone=new Map();try{patchHeld(...args);dropGone();}\
catch(error){for(let [node,parent]of gone){/*restore*/for(;parent;parent=parent.parentNode)parent._rows=parent._row=null;}throw error;}\
finally{gone=held;}}function patchHeld(";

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
pub(crate) fn wire(dom: &mut String, hooks: &RowHooks, lists: bool) -> Result<(), String> {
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
    if !hooks.after_patch.is_empty() {
        // What reads the finished page must not find them.
        dom.before(hooks.after_patch, "if(parent===r)dropGone();")?;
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
        for next in ["first.previousElementSibling", "last.nextElementSibling"] {
            let owned = format!("slots.has({next}?.dataset.k)");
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
    dom.patch(&format!("function {entry}"), &hold)
}

#[cfg(test)]
mod tests {
    #[test]
    fn only_a_page_with_state_in_an_element_that_leaves_holds_it() {
        let holds = |source: &str| {
            let html = crate::expr_tests::build(source).unwrap();
            html.contains("let gone=new Map()")
        };
        let build = |inside: &str, after: &str| {
            let source = format!(
                "component App:\n  state open = true\n  state draft = \"\"\n  action edit(v: string):\n    draft = v\n  action close:\n    open = false\n  view:\n    column:\n      button \"Close\" press=close\n      if open:\n        {inside}\n      text draft\n{after}"
            );
            holds(&source)
        };
        let field = "input value=draft input=edit aria-label=\"Draft\"";
        assert!(build(field, ""));
        assert!(build(
            "column height=40 overflow-y=\"scroll\":\n          text \"Long\"",
            &format!("      {field}\n")
        ));
        assert!(!build("text \"Open\"", ""));
        assert!(!build("text \"Open\"", &format!("      {field}\n")));
        assert!(build(
            "column popover=\"manual\":\n          text \"Tip\"",
            ""
        ));
        // These rows never change, and a windowed list drops its own at once.
        let fixed = format!("      for name in [\"a\", \"b\"] key=name:\n        {field}\n");
        assert!(!build("text \"Open\"", &fixed));
        let window = |after: &str| {
            holds(&format!(
                "component App:\n  state size = 90\n  state draft = \"\"\n  action edit(v: string):\n    draft = v\n  action close:\n    size = 2\n  view:\n    column:\n      button \"Close\" press=close\n      list virtualized=true estimated-item-height=40 display=\"block\" height=120 overflow-y=\"auto\":\n        for i in range(size) key=i:\n          column height=40:\n            {field}\n{after}"
            ))
        };
        assert!(!window(""));
        assert!(window(&format!("      if size > 2:\n        {field}\n")));
    }

    #[test]
    fn an_option_that_leaves_a_viewport_page_retires_first() {
        let source = include_str!("../tests/commit-windows/leaving-viewport/app.contract");
        let html = crate::expr_tests::build(source).unwrap();
        assert!(html.contains("localName==='select'){viewportRetire(node);node.remove();}else "));
    }
}
