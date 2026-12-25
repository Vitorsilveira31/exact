//! A sideways `scroll` that opens at its trailing edge: `scroll-start="end"`.

use crate::{
    control_emission::pick,
    plan::Plan,
    projection::{props::direct, Page},
};
use exact_kernel_style::{NodeType, PropId};
use exact_plan::NodesRow;

pub(crate) const ATTRIBUTE: &str = "data-exact-scroll-start";
/// A document with a session can add a box, or content to one.
const ADDED: &str =
    "const boxes=new MutationObserver(find);boxes.observe(root,{childList:true,subtree:true});";
/// A page can keep the elements of an embedded module that it has ended.
const ENDED: &str = "routeEmbedAc.signal.addEventListener('abort',()=>{sizes.disconnect();boxes.disconnect();},{once:true});";

/// The window of a virtualized list reads the word itself.
pub(crate) fn opens_at_end(plan: &Plan, site: usize, node: &NodesRow) -> bool {
    node.node_type == NodeType::ScrollView as u8
        && direct(plan, site, PropId::ScrollStart) == Some("end")
}

pub(crate) fn selected(plan: &Plan) -> bool {
    let mut nodes = plan.view_nodes();
    nodes.any(|(site, node)| opens_at_end(plan, site, &node))
}

fn script(root: &str, live: bool, more: &str) -> String {
    let source = include_str!("scroll-start.js")
        .replace("/*root*/null", root)
        .replace("/*added*/", &(pick(live, ADDED).to_owned() + more));
    crate::events::compact_script(&source)
}

pub(crate) fn embedded() -> String {
    script("r", true, ENDED)
}

/// Places the boxes of a document before the browser shows them, in each document that has one
/// or can come to have one. An embedded module installs the script itself.
pub(crate) fn publish(plan: &Plan, page: &mut Page, census: &crate::census::Census) {
    let live = !page.activation.is_empty();
    let shared = plan.facts.tx_split || census.shared_region_url;
    let later = || {
        plan.view_nodes().any(|(site, node)| {
            opens_at_end(plan, site, &node) && (shared || crate::regions::emitted_node(plan, &node))
        })
    };
    if census.embed.is_some() || !page.html.contains(ATTRIBUTE) && !(live && later()) {
        return;
    }
    let root = crate::embed_build::script_root(census.fragment.as_deref());
    // The session adopts the page's boxes by their places, so it may not find a script there.
    let leave = pick(live && !page.adopts, "document.currentScript?.remove();");
    page.run_fixed(&(script(&root, live, "") + leave));
}

#[cfg(test)]
mod tests;
