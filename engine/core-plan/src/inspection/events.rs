//! The timers, module events, sequences, routes and swipe haptics of a plan.
use super::*;

pub(super) fn inspect<const SELECT: u32>(
    p: &Plan,
    links: Links,
    host: AdmissionHost,
    record: &mut impl FnMut(&str, usize),
) {
    if SELECT & TIMERS == 0 || links.property_mask & TIMERS == 0 {
        record("timers.unlinked", p.timers.len());
    }
    for timer in &p.timers {
        let key = match (timer.frame, timer.change) {
            (true, _) => "completion.timers.frame",
            (_, true) => "completion.timers.change",
            _ => "completion.timers.interval_ms",
        };
        record(key, 1);
    }
    for event in &p.module_events {
        if !matches!(
            host,
            AdmissionHost::UIKit | AdmissionHost::AppKit | AdmissionHost::Portable
        ) || p.str(event.raised) != "activation"
            || p.action(event.action).params.len > 1
        {
            record("completion.module_events", 1);
        }
    }
    if !theme::contextual(links) {
        let ended = p.sequences.iter().filter(|r| r.ended.is_some()).count();
        record("completion.sequences.ended", ended);
    }
    if let Some(router) = p.router {
        record("routes.unlinked", usize::from(links.routes.is_none()));
        let writes = p.writes.iter().filter(|r| r.slot == router).count();
        record("routes.navigation-effect", writes);
    }
    for r in &p.routes {
        let pattern = p.str(r.pattern);
        record("routes.pattern.root", usize::from(pattern == "/"));
        for seg in pattern.split('/').filter(|s| !s.is_empty()) {
            let key = match seg.starts_with(':') {
                true => "routes.pattern.parameter",
                false => "routes.pattern.literal",
            };
            record(key, 1);
        }
    }
}

/// The haptics that swipe rows ask for.
#[cfg(not(any(exact_core_product, exact_core_no_std)))]
pub(super) fn swipe_haptics(
    p: &Plan,
    a: &mut Admission,
    site: &mut impl FnMut(AdmissionSite, &str),
) {
    use presentation::{swipe_cue, SWIPE_HAPTIC};
    presentation::gesture_option_sites(p, swipe_cue, |at| {
        if let Some(at) = at {
            site(at, SWIPE_HAPTIC);
        }
        a.count_str(SWIPE_HAPTIC, 1, true);
    });
}
