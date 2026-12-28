//! `orientationlock`, which a browser grants to a page in full screen (LLP 1172.008.001 D3).

use crate::{plan::Plan, projection::props::has_prop, scroll_start::BoxScript};
use exact_kernel_style::PropId;

pub(crate) const ATTRIBUTE: &str = "data-exact-orientationlock";

pub(crate) const SCRIPT: BoxScript = BoxScript {
    attribute: ATTRIBUTE,
    source: include_str!("orientation-lock.js"),
    holds: |plan: &Plan, site, _| has_prop(plan, site, PropId::Orientationlock),
    // The page can change under full screen whether or not a session changes it.
    added: "",
    ended: "document.removeEventListener('fullscreenchange',turn);removeEventListener('resize',settle);changes.disconnect();ask('');",
};

#[cfg(test)]
mod tests;
