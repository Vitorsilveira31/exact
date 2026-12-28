//! A `scroll` that zooms its child: `-exact-max-zoom`.

use crate::{
    plan::Plan,
    projection::props::has_prop,
    scroll_start::{BoxScript, ENDED},
};
use exact_kernel_style::PropId;

pub(crate) const ATTRIBUTE: &str = "data-exact-max-zoom";

pub(crate) const SCRIPT: BoxScript = BoxScript {
    attribute: ATTRIBUTE,
    source: include_str!("scroll-zoom.js"),
    holds: |plan: &Plan, site, _| has_prop(plan, site, PropId::MaxZoom),
    added: "const boxes=new MutationObserver(find);boxes.observe(root,{childList:true,subtree:true,attributeFilter:['src','data-exact-max-zoom']});watch=node=>boxes.observe(node,{attributeFilter:['style']});",
    ended: ENDED,
};

#[cfg(test)]
mod tests;
