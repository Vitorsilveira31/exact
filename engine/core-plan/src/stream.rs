//! Resolve an ordered response against the plan that issues it (LLP 1016.000 D5).
use exact_plan::{ActionsId, SlotsId, TypeKind};

#[derive(Clone)]
pub struct Profile {
    plan: crate::PlanRef,
    source: String,
    gate: SlotsId,
    opened: ActionsId,
    record: ActionsId,
}

impl Profile {
    pub fn matches(&self, plan: &crate::PlanRef, source: &str) -> bool {
        self.source == source && self.owns(plan)
    }

    pub fn owns(&self, plan: &crate::PlanRef) -> bool {
        crate::PlanRef::ptr_eq(&self.plan, plan)
    }

    pub fn gate(&self) -> SlotsId {
        self.gate
    }

    pub fn opened(&self) -> ActionsId {
        self.opened
    }

    pub fn record(&self) -> ActionsId {
        self.record
    }

    pub fn bind(
        plan: &crate::PlanRef,
        source: &str,
        gate: &str,
        flag: &str,
        on_open: &str,
        on_record: &str,
    ) -> Result<Self, String> {
        let fetch = plan
            .fetch_named(source)
            .filter(|row| plan.str(row.method) == "POST" && plan.str(row.body) == "json")
            .ok_or_else(|| format!("{source} needs a declared JSON POST"))?;
        let signature = &plan.sources[fetch.source.0 as usize];
        let ty = signature.ty;
        if !plan
            .fetch_parts(fetch.params)
            .zip(signature.params.iter())
            .any(|((name, _), id)| {
                name == flag && plan.type_(plan.source_param(id).ty).kind == TypeKind::Bool
            })
        {
            return Err(format!(
                "{source} needs a boolean body parameter named {flag}"
            ));
        }
        let field = plan
            .slots
            .iter()
            .position(|s| {
                s.owner.is_none()
                    && plan.str(s.name) == gate
                    && plan.type_(s.ty).kind == TypeKind::Bool
            })
            .ok_or_else(|| format!("{gate} must be a root boolean state"))?;
        let callback = |name: &str, record: bool| -> Result<ActionsId, String> {
            let mut actions = plan
                .actions
                .iter()
                .enumerate()
                .filter(|(_, a)| plan.str(a.name) == name);
            let Some((index, row)) = actions.next() else {
                return Err(format!("missing stream action {name}"));
            };
            if actions.next().is_some()
                || row.params.len != u32::from(record)
                || row.params.iter().any(|id| plan.param(id).ty != ty)
            {
                return Err(format!("check the stream action signature for {name}"));
            }
            Ok(ActionsId(index as u32))
        };
        Ok(Self {
            plan: plan.clone(),
            source: source.into(),
            gate: SlotsId(field as u32),
            opened: callback(on_open, false)?,
            record: callback(on_record, true)?,
        })
    }
}
