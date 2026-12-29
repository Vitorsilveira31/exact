//! What an expansion makes of a condition whose value is constant.

use super::*;

/// Which arms of a constant condition to expand.
#[derive(Clone, Copy)]
pub(super) enum Expansion {
    Full,
    /// [`Self::Full`] with one body of each component it retains ([`Expanded::unexpanded`]).
    Checked,
    Typed,
    /// Without an arm that a call's argument excludes. Unless `owning`, a taken arm can also
    /// replace its condition ([`Ctx::folds`]).
    Pruned {
        owning: bool,
    },
}

impl Expansion {
    pub(super) fn owning(self) -> bool {
        !matches!(self, Self::Pruned { owning: false })
    }

    pub(super) fn prunes(self) -> bool {
        matches!(self, Self::Pruned { .. })
    }
}

/// Whether `cond` always holds or never does, including through a negation or a parameter type.
pub fn settled(cond: &Expr) -> Option<bool> {
    use crate::ast::BinOp::{Eq, Ne};
    match untyped(cond) {
        Expr::Bool(b, _) => Some(*b),
        Expr::Unary(crate::ast::UnOp::Not, e, _) => settled(e).map(|b| !b),
        Expr::Binary(op @ (Eq | Ne), l, r, _) => {
            let same = match (untyped(l), untyped(r)) {
                (Expr::Str(a, _), Expr::Str(b, _)) => a == b,
                (Expr::Bool(a, _), Expr::Bool(b, _)) => a == b,
                _ => return None,
            };
            Some(same == (*op == Eq))
        }
        _ => None,
    }
}

fn untyped(mut e: &Expr) -> &Expr {
    while let Expr::Typed(inner, _, _) = e {
        e = inner;
    }
    e
}

/// The components for which `own` holds, and those that use one of them.
fn reaching(file: &File, own: impl Fn(&Component) -> bool) -> BTreeSet<&str> {
    let mut names = BTreeSet::new();
    loop {
        let before = names.len();
        for c in &file.components {
            if own(c) || uses(&c.view, &names) {
                names.insert(c.name.as_str());
            }
        }
        if names.len() == before {
            return names;
        }
    }
}

fn uses(nodes: &[Node], names: &BTreeSet<&str>) -> bool {
    Node::walk(nodes)
        .any(|node| matches!(node, Node::Use { name, .. } if names.contains(name.as_str())))
}

/// What decides whether an arm can stand in the place of its condition.
pub(super) struct Reach<'a> {
    /// Components with state or a derived value, which the arm would own.
    owning: BTreeSet<&'a str>,
    /// Components that ask, send or run a timer. In a file with a request, also those with a state
    /// that starts from another value, because only in an arm may that value come from a request.
    busy: BTreeSet<&'a str>,
}

impl<'a> Reach<'a> {
    fn new(file: &'a File) -> Self {
        let asks = |c: &Component| !(c.resources.is_empty() && c.mutations.is_empty());
        let requests = file.components.iter().any(asks);
        let starts = |s: &Binding| s.expr.walk().any(|e| matches!(e, Expr::Ident(..)));
        Self {
            owning: reaching(file, |c| !(c.states.is_empty() && c.derives.is_empty())),
            busy: reaching(file, |c| {
                asks(c) || !c.tasks.is_empty() || requests && c.states.iter().any(starts)
            }),
        }
    }
}

impl Ctx<'_> {
    /// Whether an arm of a constant condition here takes its place, so that what the arm declares
    /// belongs to the owner around it. An arm that declares nothing stays, and so does the region
    /// that a row, a route's arm, the shell around tabs, a component's root, a request, a timer or
    /// a caller's children need.
    fn folds(&self, arms: [&[Node]; 2]) -> bool {
        if !self.in_element || self.tabs {
            return false;
        }
        let reach = self.reach.get_or_init(|| Reach::new(self.file));
        let fills = |node: &Node| matches!(node, Node::Children { .. } | Node::Slot { .. });
        arms.iter().any(|arm| uses(arm, &reach.owning))
            && !(arms.iter()).any(|arm| uses(arm, &reach.busy) || Node::walk(arm).any(fills))
    }
}

/// An `if` that is ready to inline.
struct Opened<'a> {
    tag: u32,
    cond: Expr,
    then: &'a [Node],
    otherwise: &'a [Node],
    /// The route visit around an arm that has one of its own.
    prev_route: Option<Option<RouteVisit>>,
}

/// Inline an `if`. The stack holds this frame under every view site in its
/// arms, so the work before and after the arms is in functions of its own.
#[inline(never)]
pub(super) fn inline_when(
    cond: &Expr,
    then: &[Node],
    otherwise: &[Node],
    span: crate::Span,
    subst: &mut Subst<'_, Expr>,
    ctx: &mut Ctx<'_>,
    out: &mut Vec<Node>,
) -> Result<(), SyntaxError> {
    let provides = ctx.provides.len();
    let opened = match open_when(cond, then, otherwise, subst, ctx) {
        Ok(opened) => opened,
        Err(arm) => {
            out.extend(inline_nodes(arm, subst, ctx)?);
            return Ok(());
        }
    };
    let tag = opened.tag;
    let gate = shown(&opened.cond, None);
    let then = ctx.in_arm(tag, 0, gate, |ctx| inline_nodes(opened.then, subst, ctx));
    if let Some(prev) = opened.prev_route {
        ctx.route_entry = prev;
        ctx.provides.truncate(provides);
    }
    let gate = shown(&opened.cond, Some(span));
    let otherwise = ctx.in_arm(tag, 1, gate, |ctx| {
        inline_nodes(opened.otherwise, subst, ctx)
    });
    push_when(tag, opened.cond, then?, otherwise?, span, out);
    Ok(())
}

/// Decides what an `if` expands to: both arms, or one arm (`Err`) in its place.
#[inline(never)]
fn open_when<'a>(
    written: &Expr,
    then: &'a [Node],
    otherwise: &'a [Node],
    subst: &mut Subst<'_, Expr>,
    ctx: &mut Ctx<'_>,
) -> Result<Opened<'a>, &'a [Node]> {
    let cond = subst_expr(written, subst);
    // Later tags stay those of the full expansion, which names their call sites.
    let tag = ctx.tag();
    let prunes = ctx.mode.prunes();
    let selected = settled(&cond);
    if let Some(selected) = selected.filter(|_| ctx.folds([then, otherwise])) {
        if !ctx.mode.owning() {
            return Err(if selected { then } else { otherwise });
        }
        ctx.folded_arms |= !prunes;
    }
    let prev_route = routes::route_arm_match(written).map(|(route, entry)| {
        ctx.route_entry.replace(RouteVisit {
            route,
            entry,
            parent_instance: ctx.instance,
            depth: ctx.gates.len() + 1 + usize::from(routes::asks_guards(then)),
        })
    });
    if let Some(visit) =
        (ctx.route_entry.as_ref()).filter(|_| prev_route.is_some() && ctx.visit_visible.is_some())
    {
        ctx.provides
            .push(Provided::visit_visible(visit, written.span()));
    }
    // Only substitution can trigger another expansion. A constant written in
    // the view keeps both arms, and an empty excluded arm saves no work.
    let decided = selected.filter(|&taken| {
        let excluded = if taken { otherwise } else { then };
        !excluded.is_empty() && settled(written).is_none()
    });
    ctx.decided_arms |= !prunes && decided.is_some();
    let (then, otherwise): (&[Node], &[Node]) = match decided.filter(|_| prunes) {
        Some(true) => (then, &[]),
        Some(false) => (&[], otherwise),
        None => (then, otherwise),
    };
    Ok(Opened {
        tag,
        cond,
        then,
        otherwise,
        prev_route,
    })
}

/// The gate of the arm that `cond` shows, or with a span, of the arm that it hides.
#[inline(never)]
fn shown(cond: &Expr, hidden: Option<crate::Span>) -> Gate {
    let cond = cond.clone();
    Gate::Shown(match hidden {
        Some(span) => Expr::Unary(crate::ast::UnOp::Not, Box::new(cond), span),
        None => cond,
    })
}

#[inline(never)]
fn push_when(
    tag: u32,
    cond: Expr,
    then: Vec<Node>,
    otherwise: Vec<Node>,
    span: crate::Span,
    out: &mut Vec<Node>,
) {
    out.push(Node::When {
        tag,
        cond,
        then,
        otherwise,
        span,
    });
}
