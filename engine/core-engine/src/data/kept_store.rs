//! The stored answers of `keep` resources (LLP 1240.004 D2).
use super::*;
use crate::state::KeptStore;

/// Deletes what a reply withdraws. A refused live read, and a body that does not decode or that
/// the screen already shows, change nothing there, so this comes before all of them.
pub(super) fn hear<const DATA: bool, const SELECT: u32>(
    plan: &exact_plan::Plan,
    store: &mut Option<Box<KeptStore>>,
    session: &mut Session<DATA, SELECT>,
    target: WorkTarget,
    reply: Option<&Reply>,
) {
    let (
        WorkTarget::Resource(i),
        Some(Reply::Response {
            status, headers, ..
        }),
    ) = (target, reply)
    else {
        return;
    };
    if !kept::kept_declared(plan, i) {
        return;
    }
    let refused = matches!(status, 401 | 403);
    let answered = (200..=299).contains(status);
    // A held live read can be told with a status alone that its answer is the same.
    #[cfg(exact_live_reads)]
    let answered = answered
        || session.hearing(target, None, matches!(status, 304 | 412))
            == Some(exact_core_plan::Hearing::Unchanged);
    let account = matches!(store, Some(s) if s.image.account_key.is_some());
    if refused && !account {
        // A refused request can close the `when` of another, which then never hears for itself
        // that the person is out. The answers of an account end with the account. The stored
        // image can hold some that this window never had.
        let store = store.get_or_insert_with(Default::default);
        store.dirty = true;
        store.image.entries.clear();
        store.sizes.clear();
        (0..plan.resources.len()).for_each(|i| session.drop_seed(i));
    } else if refused || answered && kept::forbids_keep(headers) {
        scrub(plan, store, session, i);
    }
}

/// Deletes the stored answer of resource `i`, also for a gate that opens later in this launch.
pub(super) fn scrub<const DATA: bool, const SELECT: u32>(
    plan: &exact_plan::Plan,
    store: &mut Option<Box<KeptStore>>,
    session: &mut Session<DATA, SELECT>,
    i: usize,
) {
    if let Some(store) = store {
        store.sizes.remove(&i);
        store.dirty |= store.image.remove_resource(plan, i);
    }
    session.drop_seed(i);
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    pub(super) fn attach_validators(
        &mut self,
        cap: &Capability,
        headers: &mut Vec<(String, String)>,
    ) {
        let (Some(session), Some(store)) = (&self.session, &mut self.kept) else {
            return;
        };
        let Some(WorkTarget::Resource(i)) = session.work_target(cap.record) else {
            return;
        };
        let sent = |name: &str| headers.iter().any(|(k, _)| k.eq_ignore_ascii_case(name));
        if session.is_resource_current(i) || sent("if-none-match") || sent("if-modified-since") {
            return;
        }
        let Some(entry) = session
            .resource_asked(i)
            .and_then(|args| store.image.match_entry(&self.plan, i, args))
        else {
            return;
        };
        let before = headers.len();
        let known = [&entry.etag, &entry.last_modified];
        let named = ["If-None-Match", "If-Modified-Since"]
            .into_iter()
            .zip(known);
        headers.extend(named.filter_map(|(name, value)| Some((name.into(), value.clone()?))));
        if headers.len() != before {
            store.conditional.insert(cap.info.ticket, (i, entry.key));
        }
    }
}
