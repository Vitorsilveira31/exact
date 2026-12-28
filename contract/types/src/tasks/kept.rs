//! What the state initializers of a component read when its calls stay unexpanded
//! (`Expanded::unexpanded`): the props whose arguments each call must supply at its start.

use contract_syntax::inline::Owner;
use contract_syntax::{Component, Expr, Node, Span};
use std::collections::{BTreeMap, BTreeSet};

/// The names that a local binding reads, from the innermost binding outwards.
type Lets<'a> = Vec<(&'a str, BTreeSet<&'a str>)>;

/// A state that starts from a prop.
#[derive(Clone)]
pub(super) struct Start<'a> {
    pub state: &'a str,
    pub component: &'a str,
    /// The call in a kept body that passes the prop on, if the state is not the callee's own.
    pub call: Option<Span>,
}

#[derive(Default)]
struct Summary<'a> {
    /// The first state that each prop starts.
    starts: BTreeMap<&'a str, Start<'a>>,
    /// Whether the body mounts its `children` outside every region.
    fills: bool,
}

pub(super) struct Kept<'a> {
    components: BTreeMap<&'a str, &'a Component>,
    known: BTreeMap<&'a str, Summary<'a>>,
}

/// A call that stays in the expansion.
pub(super) struct Call<'n> {
    pub name: &'n str,
    pub args: &'n [contract_syntax::Attr],
    pub span: Span,
    /// The region arm around it, or `None` in a fill that its receiver mounts in a region.
    pub owner: Option<Owner>,
}

impl<'a> Kept<'a> {
    /// `unexpanded` holds no component that calls itself, directly or through another.
    pub fn new(components: &'a [Component], unexpanded: &BTreeSet<String>) -> Self {
        let kept = components.iter().filter(|c| unexpanded.contains(&c.name));
        Self {
            components: kept.map(|c| (c.name.as_str(), c)).collect(),
            known: BTreeMap::new(),
        }
    }

    /// The states that start with a call of `name`, by the prop they read.
    pub fn starts(&mut self, name: &str) -> BTreeMap<&'a str, Start<'a>> {
        let summary = self.summary(name);
        summary.map(|s| s.starts.clone()).unwrap_or_default()
    }

    fn summary(&mut self, name: &str) -> Option<&Summary<'a>> {
        let &c = self.components.get(name)?;
        if !self.known.contains_key(name) {
            let made = self.summarize(c);
            self.known.insert(&c.name, made);
        }
        self.known.get(name)
    }

    fn summarize(&mut self, c: &'a Component) -> Summary<'a> {
        let source = |n: &str| c.props.iter().any(|p| p.name == n);
        let derive = |n: &str| c.derives.iter().find(|d| d.name == n).map(|d| &d.expr);
        let mut made = Summary::default();
        for state in &c.states {
            for prop in reads(&state.expr, &Vec::new(), &source, &derive) {
                made.starts.entry(prop).or_insert(Start {
                    state: &state.name,
                    component: &c.name,
                    call: None,
                });
            }
        }
        let start = Some(Owner::Instance);
        let mut found = Vec::new();
        made.fills = self.walk(
            &c.view,
            start,
            &mut Vec::new(),
            &source,
            &derive,
            &mut |call, lets, kept| {
                if call.owner != start {
                    return;
                }
                for (prop, nested) in kept.starts(call.name) {
                    let Some(arg) = call.args.iter().find(|a| a.name == prop) else {
                        continue;
                    };
                    let call = nested.call.or(Some(call.span));
                    for outer in reads(&arg.value, lets, &source, &derive) {
                        found.push((
                            outer,
                            Start {
                                call,
                                ..nested.clone()
                            },
                        ));
                    }
                }
            },
        );
        for (prop, nested) in found {
            made.starts.entry(prop).or_insert(nested);
        }
        made
    }

    /// Visit each kept call under `nodes` with the view's `let`s around it. Returns whether
    /// `children` stands under `nodes` in the region arm `owner`.
    pub fn walk<'n>(
        &mut self,
        nodes: &'n [Node],
        owner: Option<Owner>,
        lets: &mut Lets<'n>,
        source: &impl Fn(&str) -> bool,
        named: &impl Fn(&str) -> Option<&'n Expr>,
        visit: &mut impl FnMut(Call<'n>, &Lets<'n>, &mut Self),
    ) -> bool {
        let mut fills = false;
        for node in nodes {
            let mut inner = owner;
            match node {
                Node::Children { .. } | Node::Slot { .. } => fills = true,
                Node::Let { name, value, .. } => {
                    let value = reads(value, lets, source, named);
                    lets.push((name, value));
                }
                Node::Use {
                    name, args, span, ..
                } => {
                    let call = Call {
                        name,
                        args,
                        span: *span,
                        owner,
                    };
                    visit(call, lets, self);
                    if !self.summary(name).is_some_and(|s| s.fills) {
                        inner = None;
                    }
                }
                _ => {}
            }
            for (arm, list) in node.child_lists().enumerate() {
                let inner = match node {
                    Node::When { tag, .. }
                    | Node::Each { tag, .. }
                    | Node::Match { tag, .. }
                    | Node::MatchArms { tag, .. } => Some(Owner::Arm {
                        tag: *tag,
                        arm: arm as u8,
                    }),
                    _ => inner,
                };
                let found = self.walk(list, inner, lets, source, named, visit);
                fills |= found && inner == owner;
            }
            if matches!(node, Node::Let { .. }) {
                lets.pop();
            }
        }
        fills
    }
}

/// The names of `source` that `e` reads, itself or through `lets` and the expressions of
/// `named`, which are read outside every `let`.
pub(super) fn reads<'a>(
    e: &'a Expr,
    lets: &Lets<'a>,
    source: &impl Fn(&str) -> bool,
    named: &impl Fn(&str) -> Option<&'a Expr>,
) -> BTreeSet<&'a str> {
    fn free<'a>(e: &'a Expr, bound: &mut Vec<&'a str>, out: &mut Vec<&'a str>) {
        if let Expr::Ident(name, _) = e {
            if !bound.contains(&name.as_str()) {
                out.push(name);
            }
        }
        for (operand, binds) in e.scoped_operands() {
            let outer = bound.len();
            bound.extend(binds.iter());
            free(operand, bound, out);
            bound.truncate(outer);
        }
    }
    let mut found = BTreeSet::new();
    let mut names = Vec::new();
    free(e, &mut Vec::new(), &mut names);
    names.retain(|name| {
        let bound = lets.iter().rev().find(|(n, _)| n == name);
        found.extend(bound.into_iter().flat_map(|(_, reads)| reads));
        bound.is_none()
    });
    let mut seen = BTreeSet::new();
    while let Some(name) = names.pop() {
        if source(name) {
            found.insert(name);
        } else if seen.insert(name) {
            if let Some(e) = named(name) {
                free(e, &mut Vec::new(), &mut names);
            }
        }
    }
    found
}
