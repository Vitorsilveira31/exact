//! What an `image` shows until its picture is ready: `placeholder` and `fadeDuration`.

use crate::{plan::Plan, projection::props::has_prop, scroll_start::BoxScript};
use exact_kernel_style::PropId;

pub(crate) const STAND_IN: &str = "data-exact-image-placeholder";
pub(crate) const FADE: &str = "data-exact-image-fade";

pub(crate) const SCRIPT: BoxScript = BoxScript {
    // The start that both attributes share.
    attribute: "data-exact-image-",
    source: include_str!("image-fade.js"),
    holds: |plan: &Plan, site, _| {
        has_prop(plan, site, PropId::ImagePlaceholder) || has_prop(plan, site, PropId::FadeDuration)
    },
    added: "const images=new MutationObserver(find);images.observe(root,{childList:true,subtree:true,attributeFilter:['src','data-exact-image-placeholder','data-exact-image-fade']});",
    ended: "images.disconnect();near.disconnect();",
};

#[cfg(test)]
mod tests;
