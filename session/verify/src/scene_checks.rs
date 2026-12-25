//! Hostless pointer/input eligibility, focus structure, covered-route policy,
//! and static quiet-scroll app-authoring advisory (`LLP 1196` D5b).
//!
//! Explicitly scoped (`V13`): establishes **input eligibility and focus structure**
//! only — never opaque pixel coverage, blended contrast, or device typography
//! (the hostless measurer is monospace). Visual occlusion on web/painted hosts is
//! verified by the independent rendered-pixel or painted ID-pass oracle.

use contract_syntax::{Expanded, File, Node};
use exact_scene::{flag, Role, Snapshot};
use std::collections::{BTreeMap, BTreeSet};

/// Scroller live-offset lookup matching `Snapshot::hit`.
pub type Offset<'a> = &'a dyn Fn(u32) -> (f32, f32);

/// Explicit V13 receipt scope printed for hostless scene checks.
pub const HOSTLESS_SCENE_SCOPE: &str = "hostless input eligibility and focus structure only \
    (monospace measurer; visual pixel occlusion requires rendered-pixel or painted ID-pass oracle)";

#[derive(Clone, Debug, PartialEq)]
pub struct OccludedControl {
    pub node: u32,
    pub bounds: (f32, f32, f32, f32),
    pub hits_observed: Vec<Option<u32>>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ReachabilityReport {
    pub scope: &'static str,
    pub checked_controls: usize,
    pub occluded: Vec<OccludedControl>,
}

impl ReachabilityReport {
    pub fn passed(&self) -> bool {
        self.occluded.is_empty()
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct FocusReport {
    pub scope: &'static str,
    pub violations: Vec<String>,
}

impl FocusReport {
    pub fn passed(&self) -> bool {
        self.violations.is_empty()
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct RouteCoverReport {
    pub scope: &'static str,
    pub violations: Vec<String>,
}

impl RouteCoverReport {
    pub fn passed(&self) -> bool {
        self.violations.is_empty()
    }
}

/// Static app-authoring quiet-scroll advisory (`LLP 1172.005` E2, `LLP 1196` D5b).
/// Distinct from `engine/cost` M2 implementation cost laws.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct QuietScrollAdvisory {
    pub tag: String,
    pub test_id: Option<String>,
    pub has_scroll_reader: bool,
    pub advisory: String,
}

fn is_descendant_or_self(snapshot: &Snapshot, candidate: u32, ancestor: u32) -> bool {
    let mut cur = Some(candidate);
    let mut guard = 0usize;
    while let Some(id) = cur {
        if id == ancestor {
            return true;
        }
        guard += 1;
        if guard > 4096 {
            break;
        }
        cur = snapshot.parent(id);
    }
    false
}

/// Where `node` stands after each scroller around it moved to show it, and how far each moved.
/// `align` puts the node at the start (0) or the end (1) of a scroller, as far as the content goes.
fn scrolled(snapshot: &Snapshot, node: u32, align: f32) -> ((f32, f32), BTreeMap<u32, (f32, f32)>) {
    let mut offsets = BTreeMap::new();
    let Some((mut x, mut y, w, h)) = snapshot.window_frame(node) else {
        return ((0., 0.), offsets);
    };
    let mut at = node;
    while let Some(id) = snapshot.parent(at) {
        at = id;
        let (Some(item), Some(port)) = (snapshot.item(id), snapshot.window_frame(id)) else {
            break;
        };
        if item.node.flags & flag::SCROLLS == 0 {
            continue;
        }
        let end = item
            .children
            .iter()
            .filter_map(|child| snapshot.window_frame(*child))
            .fold((x + w, y + h), |end, (x, y, w, h)| (end.0.max(x + w), end.1.max(y + h)));
        let travel = |at: f32, size: f32, start: f32, length: f32, end: f32| {
            (at - start - (length - size) * align).clamp(0., (end - start - length).max(0.))
        };
        let moved = (travel(x, w, port.0, port.2, end.0), travel(y, h, port.1, port.3, end.1));
        (x, y) = (x - moved.0, y - moved.1);
        offsets.insert(id, moved);
    }
    ((x, y), offsets)
}

/// Check pointer/input reachability for all visible, enabled interactive controls using
/// `Snapshot::hit` at 5 sampled interior points (not center-only), where it stands and scrolled into view.
pub fn check_pointer_reachability(snapshot: &Snapshot, offset: Offset) -> ReachabilityReport {
    let mut checked_controls = 0usize;
    let mut occluded = Vec::new();
    const SAMPLES: [(f32, f32); 5] =
        [(0.5, 0.5), (0.25, 0.25), (0.75, 0.25), (0.25, 0.75), (0.75, 0.75)];

    for id in snapshot.paint_order() {
        let Some(item) = snapshot.item(id) else {
            continue;
        };
        let disabled = (item.node.flags & flag::DISABLED) != 0;
        if disabled
            || !snapshot.takes_input(id)
            || snapshot.inert(id)
            || snapshot.navigation_covered(id)
        {
            continue;
        }
        let Some((x, y, w, h)) = snapshot.window_frame(id) else {
            continue;
        };
        if w <= 0.0 || h <= 0.0 {
            continue;
        }
        checked_controls += 1;
        // A person can scroll a control into view, and further, out from under a floating bar.
        let mut hits = Vec::with_capacity(SAMPLES.len());
        let any_reachable = [None, Some(1.), Some(0.5), Some(0.)].into_iter().any(|align| {
            let moved = align.map(|align| scrolled(snapshot, id, align));
            let (x, y) = moved.as_ref().map_or((x, y), |(at, _)| *at);
            let offset = |id| {
                let moved = moved.as_ref().and_then(|(_, offsets)| offsets.get(&id));
                moved.copied().unwrap_or_else(|| offset(id))
            };
            SAMPLES.iter().any(|(fx, fy)| {
                let hit = snapshot.hit(x + w * fx, y + h * fy, &offset);
                if align.is_none() {
                    hits.push(hit);
                }
                hit.is_some_and(|h_id| is_descendant_or_self(snapshot, h_id, id))
            })
        });
        if !any_reachable {
            occluded.push(OccludedControl { node: id, bounds: (x, y, w, h), hits_observed: hits });
        }
    }

    ReachabilityReport { scope: HOSTLESS_SCENE_SCOPE, checked_controls, occluded }
}

/// Verify modal focus trapping and Back focus restoration against a live, non-inert node.
pub fn check_modal_focus_and_back(
    snapshot: &Snapshot,
    active_focus: Option<u32>,
    restored_after_back: Option<u32>,
) -> FocusReport {
    let mut violations = Vec::new();
    let active_modals: Vec<u32> = snapshot
        .paint_order()
        .into_iter()
        .filter(|&id| {
            matches!(snapshot.role(id), Some(Role::Dialog | Role::Alertdialog))
                && !snapshot.inert(id)
        })
        .collect();
    if let Some(&top_modal) = active_modals.last() {
        if let Some(foc) = active_focus {
            if !is_descendant_or_self(snapshot, foc, top_modal) {
                violations.push(format!(
                    "modal focus escape: focused node {foc} lies outside active modal {top_modal}"
                ));
            }
            if snapshot.inert(foc) {
                violations.push(format!("focused node {foc} inside modal is inert"));
            }
        }
    }
    if let Some(restored) = restored_after_back {
        match snapshot.item(restored) {
            None => violations
                .push(format!("Back focus restoration targeted missing/unmounted node {restored}")),
            Some(_) if snapshot.inert(restored) => {
                violations.push(format!("Back focus restoration targeted inert node {restored}"))
            }
            Some(_) => {}
        }
    }
    FocusReport { scope: HOSTLESS_SCENE_SCOPE, violations }
}

/// Verify covered routes against navigation presentation policy: opaque full-screen
/// destinations must keep covered routes beneath them non-interactive, while sheets/overlays
/// may legitimately leave covered content visible beneath.
pub fn check_covered_routes(
    snapshot: &Snapshot,
    opaque_fullscreen_urls: &BTreeSet<String>,
) -> RouteCoverReport {
    let mut violations = Vec::new();
    let entries = snapshot.entries();
    if entries.len() >= 2 {
        let (_, top_url) = entries.last().unwrap();
        if opaque_fullscreen_urls.contains(top_url) {
            for (entry, url) in &entries[..entries.len() - 1] {
                if !snapshot.navigation_covered(entry.node) && !snapshot.inert(entry.node) {
                    violations.push(format!(
                        "covered route `{url}` (node {}) remains interactive under opaque full-screen route `{top_url}`",
                        entry.node
                    ));
                }
            }
        }
    }
    RouteCoverReport { scope: HOSTLESS_SCENE_SCOPE, violations }
}

/// Static reader-set inspection exposing an app-authoring quiet-scroll advisory
/// (`LLP 1172.005` E2, `LLP 1196` D5b).
pub fn check_quiet_scroll_advisory(_file: &File, expanded: &Expanded) -> Vec<QuietScrollAdvisory> {
    let mut out = Vec::new();
    for node in Node::walk(&expanded.root.view) {
        let Node::Element { tag, attrs, .. } = node else {
            continue;
        };
        let is_scroller = matches!(tag.as_str(), "scroll" | "list")
            || attrs.iter().any(|a| {
                matches!(a.name.as_str(), "overflow" | "overflow-y" | "overflow-x")
                    && matches!(
                        &a.value,
                        contract_syntax::Expr::Str(s, _) if s == "auto" || s == "scroll"
                    )
            });
        if !is_scroller {
            continue;
        }
        let test_id = attrs.iter().find_map(|a| {
            if a.name == "testId" {
                if let contract_syntax::Expr::Str(s, _) = &a.value {
                    return Some(s.clone());
                }
            }
            None
        });
        let has_scroll_reader = attrs.iter().any(|a| {
            matches!(
                a.name.as_str(),
                "scroll" | "onScroll" | "scrollOffset" | "scroll-timeline" | "scroll-end"
            )
        });
        let advisory = if has_scroll_reader {
            "app-authoring advisory: scroll container attaches a scroll reader (non-quiet scroll path)".into()
        } else {
            "app-authoring advisory: scroll container has zero engine scroll readers (quiet-scroll eligible; distinct from engine/cost M2 laws)".into()
        };
        out.push(QuietScrollAdvisory { tag: tag.clone(), test_id, has_scroll_reader, advisory });
    }
    out
}
