//! What the text of a gesture asks for: cues, cancelled presses and the axes of a drag.
#[cfg(not(exact_core_product))]
use super::{gesture_spec, may_have_gesture, node_bindings, BindingKey, GESTURE};
#[cfg(not(exact_core_product))]
use exact_motion::Property;
#[cfg(not(exact_core_product))]
use exact_plan::{BindingsRow, NodesId, NodesRow, Opcode, Plan, StrId};
#[cfg(not(exact_core_product))]
use exact_schema::PropId;

/// The admission key of `haptic` in a gesture.
pub const SWIPE_HAPTIC: &str = "prop.gesture.haptic";

/// What follows each `option=` in `text`, a gesture or a piece of one.
fn option_values<'a>(text: &'a str, option: &'a str) -> impl Iterator<Item = &'a str> {
    text.split(option)
        .skip(1)
        .filter_map(|rest| rest.trim_start().strip_prefix('='))
        .map(str::trim_start)
}

/// Whether `text` is a gesture, or a piece of one, with `cancel-press=`.
pub fn cancels_presses(text: &str) -> bool {
    option_values(text, "cancel-press").next().is_some()
}

/// Whether `text` is a gesture, or a piece of one, with `haptic=`.
pub fn swipe_haptic(text: &str) -> bool {
    option_values(text, "haptic").next().is_some()
}

/// Whether such a text can ask for a cue. `haptic=none` cannot.
#[cfg(not(exact_core_product))]
pub(crate) fn swipe_cue(text: &str) -> bool {
    option_values(text, "haptic").any(|value| {
        !value
            .strip_prefix("none")
            .map(str::trim_start)
            .is_some_and(|rest| {
                // A piece can end here. What follows it can only end the word.
                rest.is_empty() || rest.starts_with([',', ')'])
            })
    })
}

/// The code of a computed dataset after its gesture key.
#[cfg(not(exact_core_product))]
fn gesture_code<'a>(
    p: &'a Plan,
    b: &BindingsRow,
) -> impl Iterator<Item = exact_plan::bytecode::Instruction> + 'a {
    exact_plan::bytecode::instructions_of(p.read_code_at(b.expr).0)
        .flatten()
        .skip_while(|i| i.op != Opcode::Str || p.str(StrId(i.args[0] as u32)) != GESTURE)
        .skip(1)
}

/// The gesture in a computed dataset. One string, before the next key or the end of the record,
/// is the whole gesture.
#[cfg(not(exact_core_product))]
fn whole_gesture<'a>(p: &'a Plan, b: &BindingsRow) -> Option<&'a str> {
    let mut code = gesture_code(p, b);
    let first = code.next().filter(|i| i.op == Opcode::Str)?;
    code.next()
        .is_some_and(|i| matches!(i.op, Opcode::Str | Opcode::NativeProps))
        .then(|| p.str(StrId(first.args[0] as u32)))
}

/// Whether the gesture of an element can move it along the x axis, or else the y axis. A gesture
/// that reads a value can.
#[cfg(not(exact_core_product))]
pub fn may_drag_along(p: &Plan, node: &NodesRow, x: bool) -> bool {
    use exact_motion::gesture::{GestureClause, GestureProgram, InputChannel};
    may_have_gesture(p, node)
        && known_gesture(p, node).is_none_or(|dsl| {
            dsl.clauses.iter().any(|clause| match clause {
                GestureClause::Program(GestureProgram::Single(program)) => {
                    program.property == Property::Translate
                        && match program.channel {
                            InputChannel::PanX => x,
                            InputChannel::PanY => !x,
                            _ => true,
                        }
                }
                GestureClause::Program(GestureProgram::TransformPair(_)) => true,
                GestureClause::Recognizer { .. } => false,
            })
        })
}

#[cfg(not(exact_core_product))]
fn known_gesture(p: &Plan, node: &NodesRow) -> Option<exact_motion::gesture::GestureDsl> {
    let spec = node_bindings(p, node)
        .filter(|b| b.is_prop(PropId::Dataset))
        .find_map(|b| match crate::native_tables::literal_string(p, b.expr) {
            Some(json) => gesture_spec(json),
            None => whole_gesture(p, &b).map(str::to_owned),
        });
    exact_motion::gesture::parse_gesture_dsl(&spec?).ok()
}

/// The clauses AppKit tracks with the primary button, in order of swipe, pan and long press.
pub fn appkit_clauses(spec: &str) -> (bool, bool, bool) {
    exact_motion::gesture::parse_gesture_dsl(spec)
        .map(classify_pointer)
        .unwrap_or_default()
}

/// AppKit moves a box only for a swipe. A standalone pan reports its travel.
#[cfg(not(exact_core_product))]
pub fn may_swipe(plan: &Plan, node: &NodesRow) -> bool {
    may_have_gesture(plan, node)
        && known_gesture(plan, node).is_none_or(|dsl| classify_pointer(dsl).0)
}

/// A computed gesture may gain a pan after launch.
#[cfg(not(exact_core_product))]
pub fn may_recognize_pan(plan: &Plan, node: &NodesRow) -> bool {
    super::has_gesture(plan, node)
        && known_gesture(plan, node).is_none_or(|dsl| classify_pointer(dsl).1)
}

fn classify_pointer(dsl: exact_motion::gesture::GestureDsl) -> (bool, bool, bool) {
    use exact_motion::gesture::{GestureClause, GestureProgram, GestureSpec, ReleaseRule};
    let mut swipe = false;
    let mut pan = false;
    let mut hold = false;
    for clause in dsl.clauses {
        match clause {
            GestureClause::Program(GestureProgram::Single(p)) => {
                swipe |= matches!(p.release, ReleaseRule::CommitThreshold { .. });
            }
            GestureClause::Recognizer {
                spec: GestureSpec::Pan { .. },
                ..
            } => pan = true,
            GestureClause::Recognizer {
                spec: GestureSpec::LongPress { .. },
                ..
            } => hold = true,
            _ => {}
        }
    }
    (swipe, pan, hold)
}

/// A computed gesture may acquire a cue after launch.
#[cfg(not(exact_core_product))]
pub fn gesture_cues(plan: &Plan) -> bool {
    use exact_motion::gesture::{CrossingDirection, GestureClause, GestureProgram, GestureSpec};
    plan.nodes.iter().any(|node| {
        may_have_gesture(plan, &node)
            && known_gesture(plan, &node).is_none_or(|dsl| {
                dsl.clauses.iter().any(|clause| match clause {
                    GestureClause::Program(GestureProgram::Single(program)) => program
                        .haptics
                        .iter()
                        .any(|cue| cue.direction != CrossingDirection::Never),
                    GestureClause::Recognizer {
                        spec: GestureSpec::LongPress { .. },
                        ..
                    } => true,
                    _ => false,
                })
            })
    })
}

/// A fixed gesture needs no code to change its cues, even in a computed dataset.
#[cfg(not(exact_core_product))]
pub fn changes_swipe_cues(plan: &Plan) -> bool {
    use exact_motion::gesture::{
        parse_gesture_dsl, CrossingDirection, GestureClause, GestureProgram, ReleaseRule,
    };
    plan.bindings.iter().any(|b| {
        if !b.is_prop(PropId::Dataset)
            || crate::native_tables::literal_string(plan, b.expr).is_some()
            || whole_gesture(plan, &b).is_some()
        {
            return false;
        }
        // Keys are unconditional. The next key follows the join of the gesture's arms.
        let mut join = 0;
        let mut first: Option<Vec<_>> = None;
        for i in gesture_code(plan, &b) {
            if matches!(
                i.op,
                Opcode::Jump | Opcode::JumpIfFalse | Opcode::JumpIfNone
            ) {
                join = join.max(i.args[0] as usize);
            }
            if i.op != Opcode::Str {
                continue;
            }
            if join != 0 && i.pc >= join {
                break;
            }
            let text = plan.str(StrId(i.args[0] as u32));
            // An interpolation can supply the value immediately after haptic=.
            if option_values(text, "haptic").any(str::is_empty) {
                return true;
            }
            let Ok(dsl) = parse_gesture_dsl(text) else {
                continue;
            };
            let cues: Vec<_> = dsl
                .clauses
                .iter()
                .filter_map(|clause| {
                    let GestureClause::Program(GestureProgram::Single(p)) = clause else {
                        return None;
                    };
                    if !matches!(p.release, ReleaseRule::CommitThreshold { .. }) {
                        return None;
                    }
                    // Both sides of one swipe share a policy. Outward depends on its side.
                    Some(match p.haptics.first()?.direction {
                        CrossingDirection::Falling => CrossingDirection::Rising,
                        direction => direction,
                    })
                })
                .collect();
            if cues.is_empty() {
                continue;
            }
            if first
                .as_ref()
                .is_some_and(|old| old.len() == cues.len() && *old != cues)
            {
                return true;
            }
            first = Some(cues);
        }
        false
    })
}

/// Only explicit cues play on a trackpad.
#[cfg(not(exact_core_product))]
pub fn trackpad_swipe_cues(plan: &Plan) -> bool {
    let mut found = false;
    gesture_option_sites(plan, swipe_cue, |_| found = true);
    found
}

/// Report the site of each gesture whose text `has` an option, or `None` when a gesture that
/// reads a value can take the option from text elsewhere in the plan.
#[cfg(not(exact_core_product))]
pub(crate) fn gesture_option_sites(
    p: &Plan,
    has: fn(&str) -> bool,
    mut report: impl FnMut(Option<crate::AdmissionSite>),
) {
    if !p.strings.iter().any(has) {
        return;
    }
    let (mut named, mut reads) = (false, false);
    for (i, node) in p.nodes.iter().enumerate() {
        if !may_have_gesture(p, &node) {
            continue;
        }
        let held = node.bindings.iter().find(|&id| {
            let b = p.binding(id);
            if !b.is_prop(PropId::Dataset) {
                return false;
            }
            if let Some(json) = crate::native_tables::literal_string(p, b.expr) {
                return gesture_spec(json).is_some_and(|spec| has(&spec));
            }
            if let Some(spec) = whole_gesture(p, &b) {
                return has(spec);
            }
            reads = true;
            gesture_code(p, &b).any(|i| i.op == Opcode::Str && has(p.str(StrId(i.args[0] as u32))))
        });
        if let Some(id) = held {
            named = true;
            report(Some(crate::AdmissionSite::NodeBinding(
                NodesId(i as u32),
                id,
            )));
        }
    }
    if reads && !named {
        report(None);
    }
}
