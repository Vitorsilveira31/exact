//! Keyframes whose `transform` plays as the individual properties
//! (LLP 1055.000 D5).
//!
//! A keyframes rule whose lists are `translate()`, `rotate()` and `scale()`,
//! each at most once and in that order, moves a box as the rows of those names
//! do, and every host with keyframes plays the rows. The two differ when something else also
//! moves the box: an animated `transform` replaces the box's own `transform`
//! and composes with its rows, and an animated row does the opposite. So a
//! rule becomes rows only when each element that plays it has no other
//! transform. That is known once every element is lowered, and [`finish`]
//! writes these rules into the plan then.
//!
//! [`finish`]: Lowerer::finish_transform_motion

use crate::box_transform::ROWS;
use crate::Lowerer;
use contract_syntax::{state::state_of, Attr, File, Node, Span};
use exact_kernel_style::svg::{transform::TransformFn, TransformList};
use exact_motion::{Animations, Keyframes, Property, Value};
use std::collections::BTreeSet;

/// The properties of [`ROWS`].
const PROPERTIES: [Property; 3] = [Property::Translate, Property::Rotate, Property::Scale];

/// The keyframes that set `transform`.
#[derive(Default)]
pub struct TransformMotion {
    names: BTreeSet<String>,
    rules: Vec<Rule>,
    /// The rules that one element plays at the same time.
    together: BTreeSet<BTreeSet<String>>,
}

/// A rule that can play as rows.
struct Rule {
    name: String,
    list: Keyframes,
    rows: Keyframes,
    lists: Vec<(String, Span)>,
    /// Something else moves an element that plays it, so it stays a list.
    stays: bool,
}

impl TransformMotion {
    /// Whether the keyframes `name` set `transform`.
    pub(crate) fn lists(&self, name: &str) -> bool {
        self.names.contains(name)
    }
}

impl Lowerer<'_> {
    /// Add the keyframes `name`, which set `transform` to `lists`, if to any.
    pub(crate) fn declare_rule(
        &mut self,
        name: &str,
        rule: Keyframes,
        lists: Vec<(String, Span)>,
        file: &File,
    ) {
        if !lists.is_empty() {
            self.transform_motion.names.insert(name.into());
        }
        match rows(&rule) {
            Some(rows) => self.transform_motion.rules.push(Rule {
                name: name.into(),
                list: rule,
                rows,
                lists,
                stays: moves_others(file),
            }),
            None => {
                self.b.keyframes(name, &rule.css());
                self.note_lists(&lists);
            }
        }
    }

    /// Whether the element's `animation` or `-exact-exit-animation` names
    /// keyframes that set `transform`. Records what else moves the element.
    pub(crate) fn animates_transform(&mut self, attrs: &[Attr]) -> bool {
        let motion = &self.transform_motion;
        if motion.names.is_empty() {
            return false;
        }
        let moves = |name: &str| {
            let sets_row =
                |properties: &Vec<Property>| properties.iter().any(|p| PROPERTIES.contains(p));
            motion.names.contains(name) || self.keyframes.get(name).is_some_and(sets_row)
        };
        let mut computed = false;
        let mut plays = |row: &str| {
            let mut played = Vec::new();
            for a in attrs.iter().filter(|a| a.name == row) {
                computed |= crate::shorthands::literals(&a.value).is_none();
                crate::svg::each_literal(&a.value, &mut |text, _| {
                    let list = Animations::parse(text).unwrap_or_default();
                    let names = list.0.into_iter().map(|a| a.name).filter(|n| moves(n));
                    played.push(names.collect::<BTreeSet<_>>());
                    Ok(())
                })
                .expect("the visit refuses nothing");
            }
            played
        };
        let mut played = plays("animation");
        let exits: BTreeSet<_> = plays("-exact-exit-animation")
            .into_iter()
            .flatten()
            .collect();
        // An exit can start while any of the element's animations holds its last value.
        played.push(BTreeSet::new());
        for names in &mut played {
            names.extend(exits.iter().cloned());
        }
        let animates = played.iter().flatten().any(|n| motion.names.contains(n));
        let own = attrs.iter().any(|a| {
            let name = state_of(&a.name).map_or(a.name.as_str(), |(_, row)| row);
            name == "transform" || name == "gesture" || ROWS.contains(&name)
        });
        let motion = &mut self.transform_motion;
        for rule in &mut motion.rules {
            // A computed value can name any rule.
            rule.stays |= computed || own && played.iter().any(|names| names.contains(&rule.name));
        }
        motion
            .together
            .extend(played.into_iter().filter(|names| names.len() > 1));
        animates
    }

    /// Write the rules that can play as rows into the plan, each as its rows
    /// or as its list.
    pub(crate) fn finish_transform_motion(&mut self) {
        let motion = std::mem::take(&mut self.transform_motion);
        let mut rules = motion.rules;
        // An animation replaces the value of another one only where both set
        // the same property.
        loop {
            let mut changed = false;
            for names in &motion.together {
                let playing = || rules.iter().filter(|r| names.contains(&r.name));
                let set = |r: &Rule| {
                    r.rows
                        .properties()
                        .into_iter()
                        .filter(|p| PROPERTIES.contains(p))
                        .collect::<Vec<_>>()
                };
                let first = playing().next().map(set);
                let alike = playing().count() == names.len()
                    && playing().all(|r| !r.stays && Some(set(r)) == first);
                for rule in rules
                    .iter_mut()
                    .filter(|r| !alike && names.contains(&r.name))
                {
                    changed |= !rule.stays;
                    rule.stays = true;
                }
            }
            if !changed {
                break;
            }
        }
        for rule in rules {
            if rule.stays {
                self.b.keyframes(&rule.name, &rule.list.css());
                self.note_lists(&rule.lists);
                continue;
            }
            self.b.keyframes(&rule.name, &rule.rows.css());
            let pair = |(text, _): &&(String, Span)| {
                let list = TransformList::parse(text).unwrap_or_default();
                (list.0.iter()).any(|f| matches!(f, TransformFn::Scale(x, y) if x != y))
            };
            if let (Some(sites), Some((_, span))) = (&mut self.sites, rule.lists.iter().find(pair))
            {
                sites.scale_pair.get_or_insert(*span);
            }
        }
    }
}

/// Whether the app moves an element from another one: a drag handle, a row that
/// a drag reorders, or a child that a state part scales. Such an element is
/// known by its `id` or its key, which can be computed.
fn moves_others(file: &File) -> bool {
    let moves = |a: &Attr| {
        matches!(
            a.name.as_str(),
            "transformDragFor" | "reorderFor" | "reorderdrop"
        ) || contract_syntax::state::child_of(&a.name).is_some() && a.name.ends_with(" scale")
    };
    let views = file.components.iter().flat_map(|c| Node::walk(&c.view));
    let elements = views.filter_map(|node| match node {
        Node::Element { attrs, .. } => Some(attrs),
        _ => None,
    });
    let styles = file.styles.iter().map(|s| &s.attrs);
    elements.chain(styles).flatten().any(moves)
}

/// The rule with each `transform` as its rows, or `None` when its lists are not
/// the rows in their order or a keyframe also sets one of the rows.
fn rows(rule: &Keyframes) -> Option<Keyframes> {
    let sample = rule.transforms().find(|list| !list.0.is_empty())?;
    let order: Vec<_> = sample.0.iter().map(row).collect::<Option<_>>()?;
    let index = |p| PROPERTIES.iter().position(|q| *q == p);
    let ordered = order.windows(2).all(|w| index(w[0].0) < index(w[1].0));
    if !ordered || rule.properties().iter().any(|p| PROPERTIES.contains(p)) {
        return None;
    }
    let mut frames = rule.0.to_vec();
    for frame in &mut frames {
        let Some(list) = frame.transform.take() else {
            continue;
        };
        // `none` is each function at its neutral value.
        let list = if list.0.is_empty() {
            list.between(sample, 0.)
        } else {
            list
        };
        frame.values.extend(list.0.iter().filter_map(row));
    }
    Some(Keyframes(frames.into()))
}

/// The row that a function is, with its value.
fn row(function: &TransformFn) -> Option<(Property, Value)> {
    // The number as written, without the digits that widening an `f32` adds.
    let wide = |n: f32| {
        let text = exact_num::Shortest32(n).to_string();
        text.parse().expect("a printed number")
    };
    let value = |x, y| Value::four(wide(x), wide(y), 0., 0.);
    Some(match *function {
        TransformFn::Translate(x, y) => (Property::Translate, value(x, y)),
        TransformFn::Rotate(angle, 0., 0.) => (Property::Rotate, value(angle, 0.)),
        TransformFn::Scale(x, y) => (Property::Scale, value(x, y)),
        _ => return None,
    })
}
