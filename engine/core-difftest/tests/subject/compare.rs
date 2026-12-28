//! Equality needs every line the reference prints, its refusal reasons included.
//! A reason the core does not state in the reference's terms, an event it cannot
//! take or a launch fact it cannot receive leaves the case unverified, never equal.
use super::observe::{Gap, Observation};
use exact_plan::Plan;
use std::{collections::BTreeSet, fmt};

#[derive(Debug, PartialEq)]
pub enum Disposition {
    Equal,
    Differ(String),
    Unverified(String),
    Refused(String),
}

impl fmt::Display for Disposition {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::Equal => write!(f, "equal"),
            Self::Differ(why) => write!(f, "differs\t{why}"),
            Self::Unverified(why) => write!(f, "unverified\t{why}"),
            Self::Refused(key) => write!(f, "refused\t{key}"),
        }
    }
}

impl Disposition {
    pub fn column(&self) -> usize {
        match self {
            Self::Equal => 0,
            Self::Differ(_) => 1,
            Self::Unverified(_) => 2,
            Self::Refused(_) => 3,
        }
    }
}

/// The reference's lines for the first `steps` steps.
fn prefix(reference: &[String], steps: usize) -> Vec<&str> {
    let mut seen = 0;
    reference
        .iter()
        .flat_map(|s| s.lines())
        .take_while(|line| {
            seen += usize::from(line.starts_with("== "));
            seen <= steps
        })
        .collect()
}

/// The reference's lines without the state that the plan keeps for each use of a component
/// it compiles once. The reference lists that state as `slot name#use`, the core only shows
/// it through the views.
pub fn stated(plan: &Plan, reference: &[String]) -> Vec<String> {
    let root = plan.slots.iter().filter(|slot| slot.owner.is_none());
    let root: BTreeSet<_> = root.map(|slot| plan.str(slot.name)).collect();
    let shared = |line: &str| {
        let slot = line.strip_prefix("slot ");
        let name = slot.and_then(|slot| slot.split(' ').next());
        name.is_some_and(|name| name.contains('#') && !root.contains(name))
    };
    let lines = reference.iter().flat_map(|part| part.lines());
    lines
        .filter(|line| plan.component_defs.is_empty() || !shared(line))
        .map(str::to_string)
        .collect()
}

/// Whether both lines say that the same action ran. In a component compiled once, `bump#2` of
/// the reference is `Counter::bump`. An action passed as a prop has the name of the prop there,
/// and the state after the step tells which action it was.
fn same_handler(core: &str, reference: &str) -> bool {
    let ran = |line: &str| {
        let (name, outcome) = line.strip_prefix("ran handler ")?.split_once(' ')?;
        Some((name.to_string(), outcome.to_string()))
    };
    let (Some((core, a)), Some((reference, b))) = (ran(core), ran(reference)) else {
        return false;
    };
    let base = reference.split('#').next();
    a == b
        && core
            .split_once("::")
            .is_some_and(|(_, own)| own.starts_with("action::") || Some(own) == base)
}

/// The first unequal line, and the first reason the core did not state in the
/// reference's terms.
pub fn walk(subject: &[String], reference: &[&str]) -> (Option<String>, Option<String>) {
    let mut unstated = None;
    let mut actual = subject.iter().map(String::as_str);
    let mut expected = reference.iter().copied();
    for line in 1.. {
        let (a, b) = (actual.next(), expected.next());
        match (a, b) {
            (None, None) => break,
            (Some(cause), Some(reason)) if cause.starts_with("#! ") && reason.starts_with("# ") => {
                unstated.get_or_insert_with(|| {
                    format!(
                        "refusal-reason: core `{}`, reference `{}`",
                        &cause[3..],
                        &reason[2..]
                    )
                });
            }
            (a, b) if a == b => {}
            (Some(a), Some(b)) if same_handler(a, b) => {}
            (a, b) => {
                return (
                    Some(format!("line {line}: core {a:?}, reference {b:?}")),
                    unstated,
                )
            }
        }
    }
    (None, unstated)
}

/// Equal needs every compared line, the reference's reasons included, and the
/// case's authored expectations to hold against the core.
pub fn compare(
    observation: &Observation,
    reference: &[String],
    expectations: impl FnOnce() -> Result<(), String>,
) -> Disposition {
    let steps = observation.gap.as_ref().map_or(usize::MAX, |(n, _)| *n);
    let reference = prefix(reference, steps);
    let (difference, unstated) = walk(&observation.lines, &reference);
    if let Some(difference) = difference {
        return Disposition::Differ(difference);
    }
    if let Some((_, Gap::Publication(e))) = &observation.gap {
        if !e.contains("unambiguous") {
            return Disposition::Differ(format!("publication: {e}"));
        }
    }
    if let Some((_, gap)) = &observation.gap {
        return Disposition::Unverified(match gap {
            Gap::Delivery(event) => {
                format!("delivery: the session has no entry point for `{event}`")
            }
            Gap::Launch => "launch: the hostless boot takes no wall time, place or share".into(),
            Gap::Publication(e) => format!("publication: {e}"),
        });
    }
    if let Some(unstated) = unstated {
        return Disposition::Unverified(unstated);
    }
    match expectations() {
        Ok(()) => Disposition::Equal,
        Err(e) => Disposition::Differ(format!(
            "authored expectation: {}",
            e.lines().next().unwrap_or("")
        )),
    }
}

#[test]
fn a_component_compiled_once_is_compared_in_the_references_names() {
    let differs = |core: &str, reference: &str| walk(&[core.into()], &[reference]).0.is_some();
    let ran = |core: &str, reference: &str| {
        differs(
            &format!("ran handler {core}"),
            &format!("ran handler {reference}"),
        )
    };
    assert!(!ran("Counter::bump ok", "bump#2 ok"));
    assert!(!ran("Stepper::action::onStep ok", "record ok"));
    assert!(ran("Counter::bump ok", "save#2 ok"));
    assert!(ran("Counter::bump ok", "bump#2 refused"));
    assert!(ran("Stepper::action::onStep ok", "record refused"));
    assert!(ran("bump ok", "save ok"));

    let lines = ["slot n#1 n0", "slot total n0"].map(str::to_string);
    let shared = include_str!("../../../../semantics/corpus/components/own-state.contract");
    let shared = contract::compile(shared).unwrap();
    assert!(!shared.component_defs.is_empty());
    assert_eq!(stated(&shared, &lines), lines[1..]);
    // Without such a component a slot that the core lacks is a difference.
    let plain = contract::compile(super::CHANGE).unwrap();
    assert_eq!(stated(&plain, &lines), lines);
}
