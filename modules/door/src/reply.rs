//! Resolve admitted calls and return the waiters their completion wakes.
use super::{
    validate_json_value_with_index, DoorError, DoorTraceEvent, ModuleDoor, PROTOCOL_VIOLATION,
};
use crate::lease::{HostCoordinatorRegistry, LeaseId, WaiterId};
use exact_module_schema::{
    effective_resources, evaluate_response_predicate, ModuleSchema, ResourceKey, ResponsePredicate,
};
use serde_json::Value as Json;
use std::collections::{BTreeMap, BTreeSet, HashMap, VecDeque};
use std::sync::Arc;

/// Outcome of calling an operation through `ModuleDoor` without discarding queued admissions.
#[derive(Clone, Debug, PartialEq)]
pub enum DoorCallOutcome {
    /// The call ran. The second field holds the calls its release woke that other hosts
    /// queued on the same door; each goes to its own host's `drain_woken`.
    Settled(Json, Woken),
    Queued {
        request_id: u64,
        waiter: WaiterId,
    },
}

/// Calls the door granted a lease to, by request ID, in wake order.
pub type Woken = Vec<(u64, LeaseId)>;

pub(super) struct PrecomputedOp {
    pub(super) op_idx: usize,
    pub(super) slice_idx: Option<usize>,
    pub(super) resources: Arc<[Arc<ResourceKey>]>,
    pub(super) allowed_reentrant_ops: Arc<BTreeSet<String>>,
}

pub(super) struct SchemaIndex {
    pub(super) ops: HashMap<String, PrecomputedOp>,
    pub(super) enums: HashMap<String, usize>,
    pub(super) shapes: HashMap<String, usize>,
}

impl SchemaIndex {
    pub(super) fn build(schema: &ModuleSchema) -> Self {
        let slice_map: HashMap<&str, usize> = schema
            .slices
            .iter()
            .enumerate()
            .map(|(i, s)| (s.name.as_str(), i))
            .collect();
        let mut ops = HashMap::with_capacity(schema.operations.len());
        for (op_idx, op) in schema.operations.iter().enumerate() {
            let eff = effective_resources(schema, op);
            let resources = eff.into_iter().map(Arc::new).collect();
            let allowed_reentrant_ops = Arc::new(
                op.callbacks
                    .iter()
                    .flat_map(|cb| cb.allowed_reentrant_ops.iter().cloned())
                    .collect(),
            );
            ops.insert(
                op.name.clone(),
                PrecomputedOp {
                    op_idx,
                    slice_idx: slice_map.get(op.slice.as_str()).copied(),
                    resources,
                    allowed_reentrant_ops,
                },
            );
        }
        let enums = schema
            .enums
            .iter()
            .enumerate()
            .map(|(i, e)| (e.name.clone(), i))
            .collect();
        let shapes = schema
            .shapes
            .iter()
            .enumerate()
            .map(|(i, s)| (s.name.clone(), i))
            .collect();
        Self { ops, enums, shapes }
    }
}

/// Inclusive runs of resolved requests. A refusal or cancellation leaves a gap,
/// so the next run must compact even if that gap never closes.
#[derive(Default)]
pub(super) struct CompactIdSet {
    runs: BTreeMap<u64, u64>,
}

impl CompactIdSet {
    fn contains(&self, id: u64) -> bool {
        self.runs
            .range(..=id)
            .next_back()
            .is_some_and(|(_, &end)| id <= end)
    }

    pub(super) fn insert(&mut self, id: u64) {
        let end = id
            .checked_add(1)
            .and_then(|next| self.runs.remove(&next))
            .unwrap_or(id);
        if let Some((_, previous)) = self.runs.range_mut(..=id).next_back() {
            if previous.saturating_add(1) >= id {
                *previous = (*previous).max(end);
                return;
            }
        }
        self.runs.insert(id, end);
    }
}

impl ModuleDoor {
    /// Registers optional relational `response_predicates` for `(package_id, operation)` (`LLP 1196` D4).
    pub fn register_response_predicates(
        &mut self,
        package_id: impl Into<String>,
        predicates: Vec<ResponsePredicate>,
    ) {
        let pkg_map = self
            .response_predicates
            .entry(package_id.into())
            .or_default();
        for pred in predicates {
            pkg_map
                .entry(pred.operation.clone())
                .or_default()
                .push(pred);
        }
    }

    /// Delivers a reply through the door, enforcing all `admission` relational `response_predicates`
    /// fail-closed with `protocol.violation` before committing completion (`LLP 1196` D4).
    /// Callers that can wake waiters must use `deliver_reply_waking`.
    pub fn deliver_reply(
        &mut self,
        coordinators: &mut HostCoordinatorRegistry,
        request_id: u64,
        reply: &Result<Json, String>,
    ) -> Result<Woken, DoorError> {
        let (result, woken) = self.deliver_reply_waking(coordinators, request_id, reply);
        result.map(|()| woken)
    }

    /// `deliver_reply`, returning the calls woken by the released lease whether the reply
    /// was accepted or refused by a response predicate, so a host runs them either way.
    pub fn deliver_reply_waking(
        &mut self,
        coordinators: &mut HostCoordinatorRegistry,
        request_id: u64,
        reply: &Result<Json, String>,
    ) -> (Result<(), DoorError>, Woken) {
        self.resolve_call(coordinators, request_id, reply.is_ok(), reply.as_ref().ok())
    }

    /// Keep grants separate from the result. Even a refused reply can wake a waiter.
    pub fn settle_operation(
        &mut self,
        coords: &mut HostCoordinatorRegistry,
        id: u64,
        outcome: Result<Json, DoorError>,
    ) -> (Result<Json, DoorError>, Woken) {
        let (accepted, next) =
            self.resolve_call(coords, id, outcome.is_ok(), outcome.as_ref().ok());
        (accepted.and(outcome), next)
    }

    /// Run grants in wake order, including successors of refused replies.
    /// A host returns `None` for another host's call. Check the lease before
    /// taking the queued operation, since an old grant may still be in flight.
    pub fn drain_woken<H>(
        &mut self,
        coords: &mut HostCoordinatorRegistry,
        woken: Woken,
        host: &mut H,
        mut run: impl FnMut(&mut H, u64) -> Option<Result<Json, DoorError>>,
        resumed: impl Fn(&mut H) -> &mut Vec<(u64, Result<Json, DoorError>)>,
    ) -> Woken {
        let mut pending = VecDeque::from(woken);
        let mut elsewhere = Vec::new();
        while let Some((id, lease)) = pending.pop_front() {
            if !self.holds_grant(id, lease) {
                continue;
            }
            let Some(outcome) = run(host, id) else {
                elsewhere.push((id, lease));
                continue;
            };
            let (result, next) = self.settle_operation(coords, id, outcome);
            pending.extend(next);
            resumed(host).push((id, result));
        }
        elsewhere
    }

    /// Completes a pending call once, releasing its lease and waking queued contenders (E2, E9, E12).
    pub fn complete_call(
        &mut self,
        coordinators: &mut HostCoordinatorRegistry,
        request_id: u64,
        mutated: bool,
    ) -> Result<Woken, DoorError> {
        let (result, woken) = self.resolve_call(coordinators, request_id, mutated, None);
        result.map(|()| woken)
    }

    fn resolve_call(
        &mut self,
        coordinators: &mut HostCoordinatorRegistry,
        request_id: u64,
        mutated: bool,
        value: Option<&Json>,
    ) -> (Result<(), DoorError>, Woken) {
        if self.resolved_calls.contains(request_id) {
            return (
                Err(DoorError::DuplicateResolution { request_id }),
                Vec::new(),
            );
        }
        if self.leases.is_cancelled(request_id) {
            self.pending_calls.remove(&request_id);
            return (Err(DoorError::Cancelled { request_id }), Vec::new());
        }
        let Some(call) = self.pending_calls.get(&request_id) else {
            return (
                Err(DoorError::DuplicateResolution { request_id }),
                Vec::new(),
            );
        };
        let Some(lease) = call.lease else {
            return (Err(DoorError::LeasePending { request_id }), Vec::new());
        };
        let mut result = Ok(());
        if let Some(value) = value {
            let schema = &self.schemas[&call.package_id];
            let index = &self.schema_indices[&call.package_id];
            let op_idx = index
                .ops
                .get(&call.operation)
                .expect("admitted operation")
                .op_idx;
            let op = &schema.operations[op_idx];
            if let Err(error) =
                validate_json_value_with_index(schema, Some(index), "result", &op.result, value)
            {
                return (Err(error), Vec::new());
            }
            if let Some(pred) = self
                .response_predicates
                .get(&call.package_id)
                .and_then(|ops| ops.get(&call.operation))
                .and_then(|preds| {
                    preds.iter().find(|pred| {
                        pred.admission && !evaluate_response_predicate(pred, &call.args, value)
                    })
                })
            {
                let reason = format!(
                    "{PROTOCOL_VIOLATION}: response predicate `{}` failed for `{}.{}`",
                    pred.name, call.package_id, call.operation
                );
                result = Err(DoorError::ProtocolViolation {
                    code: PROTOCOL_VIOLATION.into(),
                    package_id: call.package_id.clone(),
                    operation: call.operation.clone(),
                    predicate: pred.name.clone(),
                    reason,
                });
            }
        }
        let call = self
            .pending_calls
            .remove(&request_id)
            .expect("pending call");
        self.resolved_calls.insert(request_id);
        let woken = self.release_lease(coordinators, lease, mutated && result.is_ok());
        self.trace.push(match &result {
            Err(DoorError::ProtocolViolation { reason, .. }) => DoorTraceEvent::CallRefused {
                request_id,
                package_id: call.package_id,
                operation: call.operation,
                error: reason.clone(),
            },
            _ => DoorTraceEvent::CallCompleted {
                request_id,
                package_id: call.package_id,
                operation: call.operation,
            },
        });
        (result, woken)
    }
}

#[test]
fn resolved_ids_compact_runs_across_gaps_and_late_replies() {
    let mut ids = CompactIdSet::default();
    for id in [2, 3, 5, 6, 4, 6] {
        ids.insert(id);
    }
    assert!(!ids.contains(1));
    assert!((2..=6).all(|id| ids.contains(id)));
    assert!(!ids.contains(7));
    assert_eq!(ids.runs.len(), 1);
}
