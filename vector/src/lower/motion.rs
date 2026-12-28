//! Which bound values of a drawing move, and how: the `transition` lists of
//! its elements, resolved to one timing for each value of a layer.

use super::*;
use exact_motion::{NativeTiming, Property, TransitionProperty, Transitions};

/// How a changed fill and stroke move, or `None` for a change without motion.
pub(super) type PaintMotion = [Option<NativeTiming>; 2];

/// Whether an element of a drawing has a `transition`, so that an outline without area keeps its place.
pub(super) fn may_move(plan: &Plan, site: u32) -> bool {
    declared(plan, site).is_some_and(|code| match value(plan, code) {
        // The engine asks this while the app runs, without the parser. Both spell an empty list.
        Value::Str(list) => {
            !list.trim().is_empty() && !list.trim().eq_ignore_ascii_case("none") && !moves_dashes_alone(list)
        }
        _ => true,
    })
}

/// Whether each entry of a list names the offset of the dashes.
fn moves_dashes_alone(list: &str) -> bool {
    let mut depth = 0;
    let mut entries = list.split(|c: char| {
        depth += i32::from(c == '(') - i32::from(c == ')');
        c == ',' && depth == 0
    });
    entries.all(|entry| entry.split_whitespace().any(|word| word.eq_ignore_ascii_case("stroke-dashoffset")))
}

fn declared(plan: &Plan, site: u32) -> Option<exact_plan::Code> {
    let bindings = plan.node(NodesId(site)).bindings.iter().map(|id| plan.binding(id));
    bindings.filter(|b| b.kind == BindingKind::Style && b.id == StyleId::Transition as u16).last().map(|b| b.expr)
}

/// Whether a list that the expression can choose names such a value.
fn may_name(plan: &Plan, code: exact_plan::Code, such: impl Fn(TransitionProperty) -> bool) -> bool {
    use exact_plan::{bytecode::instructions_of, Operand};
    instructions_of(plan.read_code_at(code).0).flatten().any(|i| {
        i.op.operands().iter().zip(i.args).any(|(field, arg)| {
            matches!(field, Operand::Str)
                && Transitions::parse(plan.str(exact_plan::StrId(arg as u32)))
                    .is_ok_and(|list| list.0.iter().any(|t| such(t.property)))
        })
    })
}

fn is_paint_property(p: TransitionProperty) -> bool {
    matches!(p, TransitionProperty::Property(Property::Fill | Property::Stroke))
}

/// The values of a drawing that UIKit moves. A `rect` shares its `height` with boxes.
fn is_known(p: TransitionProperty) -> bool {
    matches!(p, TransitionProperty::Property(p) if p.is_svg() || p == Property::Height)
}

/// A value that a shape has and the `svg` around it does not.
fn is_part_value(p: TransitionProperty) -> bool {
    matches!(p, TransitionProperty::Property(p) if p.is_svg()) && !is_paint_property(p)
}

pub(super) fn timing(list: &Transitions, property: Property) -> Option<NativeTiming> {
    list.matching(property).filter(|t| t.starts())?.native()
}

impl<'a, const META: bool> Lowering<'a, META> {
    /// The list of one element. The box of an `svg` plays the rest of its own list.
    pub(super) fn transitions(&mut self, site: u32, ty: NodeType, definition: bool) -> Transitions {
        let plan = self.plan;
        let Some(code) = declared(plan, site) else { return Transitions::NONE };
        let (root, tag) = (ty == NodeType::Svg, ty.svg_tag().unwrap_or("svg"));
        let (uikit, android) = (self.catalogue == Catalogue::Uikit, self.catalogue == Catalogue::Android);
        let plays = (uikit || android && !root) && !definition;
        let remove =
            if uikit { "Remove it. The shapes of a definition do not move" } else { "Remove it, or target iOS" };
        let list = match value(plan, code) {
            Value::Str(text) => Transitions::parse(text).ok(),
            _ => None,
        };
        let Some(list) = list else {
            let apple = matches!(self.catalogue, Catalogue::Uikit | Catalogue::Appkit);
            let such = |p| apple && is_part_value(p) || self.catalogue != Catalogue::Android && is_paint_property(p);
            if !root || may_name(plan, code, such) {
                let what = format!("a computed transition on <{tag}>");
                self.refuse_transition(site, what, if plays { "Write one literal list" } else { remove });
            }
            return Transitions::NONE;
        };
        let (mut names, mut easings) = (Vec::new(), Vec::new());
        for t in &list.0 {
            let ok = match (root, plays) {
                (true, true) => !is_part_value(t.property),
                (true, false) => {
                    self.catalogue != Catalogue::Appkit || !is_paint_property(t.property) && !is_part_value(t.property)
                }
                (false, true) if android => {
                    matches!(t.property, TransitionProperty::Property(Property::StrokeDashoffset))
                }
                (false, true) => is_known(t.property),
                (false, false) => false,
            };
            if !ok {
                names.push(t.property.css_name());
            } else if plays
                && (!root || is_paint_property(t.property))
                && !t.native().is_some_and(|t| uikit || t.curve != 5)
            {
                easings.push(t.property.css_name());
            }
        }
        let (what, names, fix) = if names.is_empty() {
            (
                "the easing in the transition",
                easings,
                if uikit {
                    "Use a keyword such as ease-out, cubic-bezier() or -exact-spring()"
                } else {
                    "Use a keyword such as ease-out, or cubic-bezier()"
                },
            )
        } else if plays && root {
            ("a transition", names, "Write it on the shape that changes")
        } else if plays && uikit {
            let fix = "Name each property that changes. Bind `fill` or `stroke` itself, not `color`";
            ("a transition", names, fix)
        } else {
            ("a transition", names, remove)
        };
        if names.is_empty() {
            // Only UIKit moves a paint of the `svg` itself.
            return if plays { list } else { Transitions::NONE };
        }
        self.refuse_transition(site, format!("{what} of {} on <{tag}>", names.join(", ")), fix);
        Transitions::NONE
    }

    pub(super) fn refuse_transition(&mut self, site: u32, what: String, fix: &str) {
        self.refuse_binding(site, BindingKind::Style, StyleId::Transition as u16, what, fix);
    }

    /// A changed paint moves as the nearest element says, from the shape up to
    /// the element that sets it. Each element that names an inherited paint
    /// starts a transition of its own, in CSS too.
    pub(super) fn paint_motion(b: &Bindings, list: &Transitions, inherited: PaintMotion) -> PaintMotion {
        let paints = [(StyleId::Fill, Property::Fill), (StyleId::Stroke, Property::Stroke)];
        std::array::from_fn(|i| {
            let (style, property) = paints[i];
            let sets = b.styles.iter().any(|&(id, _)| id == style as u16);
            timing(list, property).or(inherited[i].filter(|_| !sets))
        })
    }

    /// UIKit moves an outline as one path, so its bound values share one timing.
    pub(super) fn outline_motion(
        &mut self,
        site: u32,
        ty: NodeType,
        b: &Bindings,
        radius: bool,
        list: &Transitions,
    ) -> Option<NativeTiming> {
        let mut bound: Vec<_> = radius.then_some(Some(Property::R)).into_iter().collect();
        for &(id, v) in b.props.iter().filter(|p| p.1 == Value::Bound) {
            if let Some(p) = PropId::from_wire(id).filter(|&p| path_attribute(ty, p) && v == Value::Bound) {
                bound.push((p == PropId::D).then_some(Property::D));
            }
        }
        for &(id, _) in b.styles.iter().filter(|s| s.1 == Value::Bound) {
            if let Some(s) = StyleId::from_bit(id.into()).filter(|&s| live_length(ty, s)) {
                bound.push(Property::from_author_name(&attribute_name(s)));
            }
        }
        // Of the bound values that can stand beside a moving one, only `width` has no name in a list.
        let width = bound.contains(&None);
        let mut timings = bound.into_iter().map(|p| timing(list, p?)).collect::<Vec<_>>().into_iter();
        let first = timings.next()?;
        if timings.any(|t| t != first) {
            let tag = ty.svg_tag().unwrap_or("?");
            let (what, fix) = if width {
                (
                    format!("a bound width on <{tag}> beside geometry that moves"),
                    "A transition cannot move `width`. Write it as a literal, or remove the transition",
                )
            } else {
                (
                    format!("bound geometry on <{tag}> that moves at different times"),
                    "Give each bound geometry property of the shape the same duration, easing and delay",
                )
            };
            self.refuse_transition(site, what, fix);
        }
        first
    }

    pub(super) fn moves(&mut self, node: u16, what: Moving, timing: Option<NativeTiming>) {
        self.scratch.motions.extend(timing.map(|timing| Motion { node, what, timing }));
    }

    /// A paint moves only when its own binding changes it.
    pub(super) fn moves_paint(&mut self, node: u16, shape: &Shape, [fill, stroke]: PaintMotion) {
        let rows = &self.scratch.record.rows;
        let bound = |p, what| matches!(p, Paint::Row(i) if rows[usize::from(i)].what == what);
        let (fills, strokes) = (bound(shape.fill, Dynamic::Fill), bound(shape.stroke, Dynamic::Stroke));
        self.moves(node, Moving::Fill, fill.filter(|_| fills));
        self.moves(node, Moving::Stroke, stroke.filter(|_| strokes));
    }
}
