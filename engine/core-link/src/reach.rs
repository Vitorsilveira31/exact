use crate::DYNAMIC;
use exact_core_plan::AdmissionHost;
use exact_plan::{Opcode, Plan, Stdlib};

/// The code a product links beyond the needs of its own plan.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Reach {
    /// None: the product holds the steps of its plan's expressions.
    #[default]
    Plan,
    /// The plan's evaluator and a check of the kinds a signed update needs.
    Updates,
    /// The whole evaluator. A signed update can then use an expression that the
    /// build's plan lacks. Everything else stays selected by the plan.
    Expressions,
    /// The whole evaluator and the style parser, for a plan edited in development.
    Development,
}

impl Reach {
    /// The instructions and library functions that [`Reach::Expressions`] links for `plan`,
    /// sorted. An instruction that reads an optional table is left out when the product's
    /// decoder refuses that table.
    pub fn instructions(plan: &Plan) -> Vec<String> {
        let paged = !plan.resource_pages.is_empty();
        let components = plan.uses_components_format();
        let linked = |&op: &Opcode| {
            exact_core_eval::supported_opcode(op)
                && (paged || !op.requires_pages())
                && (components || op != Opcode::CallActionProp)
        };
        let mut names: Vec<_> = Opcode::ALL
            .iter()
            .copied()
            .filter(linked)
            .filter(|&op| op != Opcode::Call)
            .map(|op| instruction(op, None))
            .chain(
                Stdlib::ALL
                    .iter()
                    .copied()
                    .filter(|&f| exact_core_eval::calls::supports(f))
                    .map(|f| instruction(Opcode::Call, Some(f))),
            )
            .collect();
        names.sort_unstable();
        names
    }
}

/// The [`exact_core_plan::kinds()`] of `plan`: what a UIKit product links for its own plan even
/// with [`Reach::Expressions`].
pub fn kinds(plan: &Plan) -> Result<Vec<String>, String> {
    let admission = DYNAMIC.admit_on(AdmissionHost::UIKit, plan, |_, _| {})?;
    Ok(exact_core_plan::kinds(plan, &admission.used))
}

/// The name that admission and a build's record give to one instruction.
pub fn instruction(op: Opcode, call: Option<Stdlib>) -> String {
    match call {
        Some(f) => format!("stdlib.{}", f.name()),
        None => format!("opcode.{op:?}"),
    }
}
