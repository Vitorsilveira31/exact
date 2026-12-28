//! Admission and selective site-retention fixpoint for compiled-once components
//! (`LLP 1191` S4a, `LLP 1243.002` D4).

use crate::components::{
    component_inputs, component_reads, reads_outer, reads_own_resource, router_read, ContextKey,
    SiteContexts,
};
use crate::components_frames::{action_prop_params, is_scroller, Signatures, SVG_INNER_TAGS};
use crate::components_inputs::{expanded_style_refusals, shared_inputs, text_menu_needs_caller};
use contract_syntax::{is_scroll_document, Attr, Component, Expr, Node, Span};
use contract_types::Checked;
use std::collections::{BTreeMap, BTreeSet, HashSet};

/// Keep uses inline when lowering depends on an ancestor or a label needs the title text.
/// Note: `button` and `list` are checked per-element below (bare `button` with
/// `appearance="none"` and non-cell `list` with `listStyle="none"` do not taint
/// pure-display bodies; `LLP 1243.002` D4). A `canvas` or a bare `button` changes only the
/// look of a button ([`Lowerer::drawn_apart`](crate::Lowerer::drawn_apart)).
const BAD_TAGS: &[&str] = &[
    "dl", "g", "label", "ol", "option", "p", "select", "svg", "table", "text", "time", "tr", "ul",
];
/// The element tags a compiled body may hold. Their lowering reads `parent_tag` only for
/// a paragraph, `select`, table or SVG parent, which [`PLAIN`] and [`BAD_TAGS`] exclude.
/// Self-contained `<svg>` subtrees manage `svg_depth` internally and are admitted when
/// rooted at `svg` (`LLP 1243.002` D4).
const BODY_TAGS: &[&str] = &[
    "view", "column", "row", "text", "image", "hr", "progress", "svg", "g", "path", "circle",
    "rect", "line", "polyline", "polygon",
];
/// A use can share a body under these parents. Section containers lower to
/// a `view` whose semantic tag leaves child lowering unchanged.
const PLAIN: &[&str] = &[
    "view", "column", "row", "button", "link", "main", "header", "section", "nav", "article",
    "aside", "dialog", "footer", "fieldset", "legend",
];
/// What a body's root may be: its own lowering then reads `parent_tag` only to ask
/// whether it is a paragraph, which no use under a [`PLAIN`] container is in.
const ROOTS: &[&str] = &["view", "column", "row", "text", "svg", "progress"];
/// Attributes whose lowering reads an ancestor, a sibling or the document root.
const PLACED_ATTRS: &[&str] = &[
    "-exact-menu-keys",
    "-exact-menu-remove",
    "aria-actions",
    "aria-details",
    "contextTarget",
    "delete",
    "historyswipe",
    "listStyle",
    "navigate",
    "popover",
    crate::grouped::REQUIRES,
    "role",
    "surface",
    "swipeLeading",
    "swipeTrailing",
    "wrap-flow",
];
/// Nested unsettled derive reads a compiled body may add: the VM nests 64
/// (`runner/src/vm.rs`), and a caller's argument may already be
/// [`crate::sharing::MAX_SHARED_DEPTH`] deep.
const DERIVE_DEPTH: usize = 64 - crate::sharing::MAX_SHARED_DEPTH - 1;

/// Whether an attribute's lowering reads its place, or binds an event.
fn placed(a: &Attr) -> bool {
    PLACED_ATTRS.contains(&a.name.as_str())
        || a.name.starts_with("navigation")
        || contract_analyze::is_handler(&a.name, &a.value)
}

/// Whether a declaration's own view can be lowered once, away from its uses. `classes`:
/// whether a `class` may appear, which holds when no style brings a [`placed`] row.
fn display_only(c: &Component, classes: bool) -> bool {
    let Some(root_tag) = c.view.first().and_then(|root| {
        (c.view.len() == 1)
            .then(|| match root {
                Node::Element { tag, .. } if ROOTS.contains(&tag.as_str()) => Some(tag.as_str()),
                _ => None,
            })
            .flatten()
    }) else {
        return false;
    };
    let in_svg = root_tag == "svg";
    Node::walk(&c.view).all(|n| match n {
        Node::Element { tag, attrs, .. } => {
            BODY_TAGS.contains(&tag.as_str())
                && (in_svg || !SVG_INNER_TAGS.contains(&tag.as_str()))
                && (!in_svg || tag == "svg" || SVG_INNER_TAGS.contains(&tag.as_str()))
                && attrs.iter().all(|a| {
                    a.name != "a11y-merge"
                        && !placed(a)
                        && (classes || a.name != "class")
                        && !a.value.walk().any(|e| {
                            matches!(e, Expr::Ident(id, _) if id == contract_syntax::EXACT_RM_RESOURCE)
                        })
                })
        }
        // Build-time SVG vector baking (`exact-vector`) requires constant geometry and branch
        // selection; keep `<svg>` components with conditional children inlined so literal call
        // arguments fold before vector lowering.
        Node::When { .. } | Node::Match { .. } | Node::Each { .. } if in_svg => false,
        Node::Use { .. }
        | Node::Children { .. }
        | Node::WithStyle { .. }
        | Node::MatchArms { .. }
        | Node::Empty(_)
        | Node::Section { .. }
        | Node::Slot { .. }
        | Node::Hole(_) => false,
        _ => true,
    })
}

#[cfg(test)]
#[derive(Default, Debug, PartialEq, Eq)]
pub(crate) struct AdmissionWork {
    pub(crate) walks: usize,
    pub(crate) nodes: usize,
    /// Folds of the design admission made.
    pub(crate) foldings: usize,
    /// Expanded style values admission checked.
    pub(crate) style_checks: usize,
    /// Prior values in the buckets searched by admission.
    pub(crate) style_probes: usize,
}

/// The deepest chain of unsettled derive reads a use of `c` starts, a prop read one more.
fn derive_depth(c: &Component) -> usize {
    if c.derives.is_empty() {
        return 1;
    }
    let index: BTreeMap<_, _> = (c.derives.iter().enumerate())
        .map(|(i, d)| (d.name.as_str(), i))
        .collect();
    let props: BTreeSet<_> = component_inputs(c).map(|p| p.name.as_str()).collect();
    let mut depth = vec![0usize; c.derives.len()];
    for i in component_reads(c, true).1 {
        let (mut most, mut operands) = (0, vec![&c.derives[i].expr]);
        while let Some(e) = operands.pop() {
            if let Expr::Ident(n, _) | Expr::Call(n, _, _) = e {
                match index.get(n.as_str()) {
                    Some(&d) if d != i => most = most.max(depth[d]),
                    _ if props.contains(n.as_str()) => most = most.max(1),
                    _ => {}
                }
            }
            operands.extend(e.operands());
        }
        depth[i] = most + 1;
    }
    depth.into_iter().max().unwrap_or(0).max(1)
}

/// Whether an element's `class=` or own attributes set `name` to literal `value`.
fn attr_is_literal(
    attrs: &[Attr],
    styles: &BTreeMap<&str, &[Attr]>,
    name: &str,
    expected: &str,
) -> bool {
    if let Some(a) = attrs.iter().rev().find(|a| a.name == name) {
        return matches!(&a.value, Expr::Str(s, _) if s == expected);
    }
    let Some(Expr::Ident(class_name, _)) =
        attrs.iter().find(|a| a.name == "class").map(|a| &a.value)
    else {
        return false;
    };
    styles
        .get(class_name.as_str())
        .and_then(|rows| rows.iter().rev().find(|a| a.name == name))
        .is_some_and(|a| matches!(&a.value, Expr::Str(s, _) if s == expected))
}

/// Whether a call's children hold the page's own scroll. The boxes around that scroller decide
/// whether the window can scroll it, so the call stays inline and the plan has them all.
fn holds_page(children: &[Node]) -> bool {
    Node::walk(children).any(|n| {
        let Node::Element {
            tag,
            positional,
            attrs,
            ..
        } = n
        else {
            return false;
        };
        positional.iter().any(|word| is_scroll_document(tag, word))
            || attrs
                .iter()
                .any(|a| a.name == "document" && !matches!(a.value, Expr::Bool(false, _)))
    })
}

type UseContexts<'a> = BTreeMap<&'a str, Vec<(Span, Option<ContextKey>, Option<&'static str>)>>;

/// Each retained use site's context in an expanded view: `Some(ContextKey)` when its
/// nearest element is a [`PLAIN`] container with no tainting ancestor and the
/// caller supplies suitable SVG tints and action bindings.
fn use_contexts<'a>(
    (caller, types): (&'a Component, &contract_types::ComponentTypes),
    task_frames: &BTreeMap<String, Span>,
    styles: &BTreeMap<&str, &[Attr]>,
    svg_tint_props: &BTreeMap<String, BTreeSet<String>>,
    untyped_actions: &BTreeMap<&str, Signatures<'_>>,
    boxed: &dyn Fn(&str) -> bool,
    around: &Around<'_>,
    strict: bool,
) -> UseContexts<'a> {
    let mut out = UseContexts::new();
    // A press may supply a MouseEvent even with no explicit arguments.
    // Check each binding after expansion resolves injects and captures.
    let actions = std::cell::OnceCell::new();
    let fully_bound = |name: &str, args: &[Attr]| {
        let Some(props) = untyped_actions.get(name) else {
            return true;
        };
        let index = actions.get_or_init(|| {
            crate::root_names::first(caller.actions.iter().map(|a| a.name.as_str()))
        });
        let takes = |target: &str| {
            if let Some(&i) = index.get(target) {
                return Some(caller.actions[i].params.len());
            }
            // A shared body can pass on an action that it was given.
            let mut inputs = component_inputs(caller).zip(&types.props);
            let (_, ty) = inputs.find(|(p, _)| p.name == target)?;
            let found = untyped_actions.get(caller.name.as_str());
            let found = found.and_then(|found| found.get(target)).map(Vec::as_slice);
            Some(found.or(action_prop_params(ty))?.len())
        };
        props.iter().all(|(prop, params)| {
            args.iter()
                .find(|a| a.name == *prop)
                .and_then(|a| crate::components_frames::split_action_arg(&a.value))
                .is_some_and(|(target, bound)| takes(target) == Some(bound.len() + params.len()))
        })
    };
    let start = Place::default();
    let mut stack: Vec<_> = caller.view.iter().rev().map(|n| (n, start)).collect();
    while let Some((n, mut at)) = stack.pop() {
        match n {
            Node::Use {
                name,
                args,
                children,
                span,
            } => {
                let tint_ok =
                    crate::components_svg_tint::use_tint_proved(name, args, svg_tint_props);
                let reads_place = at.dialog && around.reads_dialog(name, children)
                    || at.scroller && around.scrollers.contains(name.as_str());
                let (context, bad_kind) = if !fully_bound(name, args) {
                    (None, Some("unproved_action"))
                } else if !tint_ok {
                    (None, Some("unproved_tint"))
                } else if holds_page(children) {
                    (None, Some("page_scroll"))
                } else if at.plain
                    && !at.bad
                    && !reads_place
                    && !(at.boxed && boxed(name))
                    && (!at.cell || task_frames.contains_key(name))
                {
                    (
                        Some(ContextKey {
                            popover_child: at.popover,
                            a11y_merged: at.merged,
                            style: 0,
                        }),
                        None,
                    )
                } else {
                    (None, Some("tainted"))
                };
                out.entry(name.as_str())
                    .or_default()
                    .push((*span, context, bad_kind));
            }
            Node::WithStyle { .. } => at.bad |= strict,
            Node::Element { tag, attrs, .. } => {
                let bad_button =
                    tag == "button" && !attr_is_literal(attrs, styles, "appearance", "none");
                let styled_list =
                    tag == "list" && !attr_is_literal(attrs, styles, "listStyle", "none");
                let virtual_cell = styled_list && crate::collection::is_virtual_list(tag, attrs);
                let merges = attrs.iter().filter(|a| a.name == "a11y-merge");
                let bad_a11y_merge = merges.clone().any(|a| !matches!(a.value, Expr::Bool(..)));
                let dialog = tag == "dialog";
                at.plain = PLAIN.contains(&tag.as_str()) && !bad_button;
                at.popover = contract_syntax::inline::is_popover(attrs);
                at.merged |= merges
                    .clone()
                    .any(|a| matches!(a.value, Expr::Bool(true, _)));
                at.bad |= BAD_TAGS.contains(&tag.as_str())
                    || bad_button
                    || (styled_list && !virtual_cell)
                    || bad_a11y_merge
                    || attrs.iter().any(|a| {
                        a.name == "role"
                            && match &a.value {
                                Expr::Str(role, _) => role == "alertdialog",
                                _ => dialog,
                            }
                    });
                at.cell |= virtual_cell;
                at.boxed |= crate::buttons::boxes_buttons(n);
                at.dialog |= dialog;
                at.scroller |= !around.scrollers.is_empty() && places_scroller(n, styles);
            }
            _ => {}
        }
        // This also visits the calls in the children of a call.
        for kids in n.child_lists().into_iter().rev() {
            stack.extend(kids.iter().rev().map(|c| (c, at)));
        }
    }
    out
}

/// What the elements around a node say about a call there.
#[derive(Clone, Copy, Default)]
struct Place {
    /// The nearest element is a [`PLAIN`] container.
    plain: bool,
    /// The nearest element is a popover.
    popover: bool,
    /// Inside `a11y-merge`.
    merged: bool,
    /// Inside an element that every shared body would have to know.
    bad: bool,
    /// Inside a virtualized list with the platform's rows.
    cell: bool,
    /// Where a button is a box.
    boxed: bool,
    dialog: bool,
    /// Where an element around it changes how a scroller lowers.
    scroller: bool,
}

/// The components that read more of their place than the others, also through a component that
/// they call.
struct Around<'a> {
    /// Those with an `id` that an element elsewhere may name, or that name one. The web finds
    /// the element for a constant reference in the reference's own tree.
    tied: BTreeSet<&'a str>,
    /// Those with a `list` or a `scroll`.
    scrollers: BTreeSet<&'a str>,
}

/// Supply the same bare callback signatures to preview stubs and compiled components.
pub fn preview_types(checked: Checked<'_>) -> contract_types::Types {
    let file = checked.file;
    let types = checked.types;
    let signatures = crate::components_frames::bare_signatures(
        file,
        &types,
        &Around::new(&file.components).tied,
    );
    let known = signatures
        .into_iter()
        .filter_map(|(name, props)| Some((name, props?)))
        .collect();
    crate::components_frames::with_signatures(file, &types, None, &known).unwrap_or(types)
}

impl<'a> Around<'a> {
    fn new(components: &'a [Component]) -> Self {
        let naming: BTreeSet<_> = (components.iter())
            .filter(|c| names_elsewhere(c))
            .map(|c| c.name.as_str())
            .collect();
        let ids = |c: &Component| Node::walk(&c.view).any(|n| attrs_of(n).any(|a| a.name == "id"));
        let scrolls = |n: &Node| matches!(n, Node::Element { tag, .. } if is_scroller(tag));
        Self {
            tied: holding(components, |c| {
                naming.contains(c.name.as_str()) || !naming.is_empty() && ids(c)
            }),
            scrollers: holding(components, |c| Node::walk(&c.view).any(scrolls)),
        }
    }

    /// Whether the component `name`, or the `children` of its call, can name an element of the
    /// dialog around the call or have one that the dialog names.
    fn reads_dialog(&self, name: &str, children: &[Node]) -> bool {
        self.tied.contains(name)
            || Node::walk(children).any(|n| {
                attrs_of(n).any(|a| a.name == "id" || ID_REFS.contains(&a.name.as_str()))
                    || matches!(n, Node::Use { name, .. } if self.tied.contains(name.as_str()))
            })
    }
}

/// Attributes that name another element by its `id`.
const ID_REFS: &[&str] = &[
    "aria-activedescendant",
    "aria-controls",
    "aria-describedby",
    "aria-details",
    "aria-labelledby",
    "commandfor",
    "popovertarget",
];

fn attrs_of(n: &Node) -> impl Iterator<Item = &Attr> {
    let attrs = match n {
        Node::Element { attrs, .. } => &attrs[..],
        _ => &[],
    };
    attrs.iter()
}

/// Whether `c` names an `id` that it does not write itself in the same arm or in one around it.
fn names_elsewhere(c: &Component) -> bool {
    let mut arms = vec![(c.view.iter().collect::<Vec<_>>(), Vec::new())];
    while let Some((mut nodes, mut ids)) = arms.pop() {
        let (mut refs, mut inner) = (Vec::new(), Vec::new());
        while let Some(n) = nodes.pop() {
            for a in attrs_of(n) {
                if a.name == "id" {
                    ids.push(&a.value);
                } else if ID_REFS.contains(&a.name.as_str()) {
                    refs.push(&a.value);
                }
            }
            match n {
                Node::When { .. }
                | Node::Match { .. }
                | Node::MatchArms { .. }
                | Node::Each { .. } => inner.extend(n.child_lists()),
                _ => nodes.extend(n.child_lists().flatten()),
            }
        }
        let known = |id: &Expr| ids.iter().any(|at| contract_syntax::same::same(at, id));
        if !refs.into_iter().all(known) {
            return true;
        }
        arms.extend((inner.into_iter()).map(|arm| (arm.iter().collect(), ids.clone())));
    }
    false
}

/// The components that `holds` accepts, and those that call one.
fn holding(components: &[Component], holds: impl Fn(&Component) -> bool) -> BTreeSet<&str> {
    let names = components.iter().filter(|c| holds(c));
    let mut found: BTreeSet<_> = names.map(|c| c.name.as_str()).collect();
    loop {
        let before = found.len();
        for c in components {
            let calls =
                |n: &Node| matches!(n, Node::Use { name, .. } if found.contains(name.as_str()));
            if Node::walk(&c.view).any(calls) {
                found.insert(c.name.as_str());
            }
        }
        if found.len() == before {
            return found;
        }
    }
}

/// Whether a scroller inside `n` lowers by what `n` says: it covers the sides of a window, is the
/// scroller of its route, or decides with a grouped list the ground of its route.
fn places_scroller(n: &Node, styles: &BTreeMap<&str, &[Attr]>) -> bool {
    let Node::Element {
        attrs, children, ..
    } = n
    else {
        return false;
    };
    let places = |a: &Attr| {
        a.name.starts_with("-exact-safe-area")
            || matches!(a.name.as_str(), "navigationScroll" | "viewport-fit")
    };
    let grouped = |n: &Node| {
        matches!(n, Node::Element { tag, attrs, .. }
            if tag == "list" && !attr_is_literal(attrs, styles, "listStyle", "none")
                && attrs.iter().any(|a| matches!(a.name.as_str(), "listStyle" | "class")))
    };
    attrs.iter().any(|a| {
        places(a)
            || a.name == "navigationKey" && Node::walk(children).any(grouped)
            || a.name == "class"
                && (a.value.walk()).any(|e| {
                    matches!(e, Expr::Ident(style, _)
                        if styles.get(style.as_str()).is_some_and(|rows| rows.iter().any(places)))
                })
    })
}

#[derive(Debug, PartialEq)]
enum SiteStep<'a> {
    Ready,
    Filter,
    Inline {
        names: BTreeSet<&'a str>,
        nested: bool,
    },
}

fn site_step<'a>(
    contexts: &UseContexts<'a>,
    body_sites: Vec<(&str, Span, Option<ContextKey>, &'a str)>,
    allowed: Option<&SiteContexts>,
    sites: &SiteContexts,
) -> SiteStep<'a> {
    let covered = |name: &str, span, ctx: Option<ContextKey>| {
        ctx.is_some_and(|c| sites.get(&(name.to_owned(), span, c.popover_child)) == Some(&c))
    };
    // A nested call needs its caller's context. Reconsider the child after
    // expanding the parent, which may expose other shareable calls.
    let mut uncovered = BTreeSet::new();
    for (name, span, ctx, owner) in body_sites {
        if !covered(name, span, ctx) {
            uncovered.insert(owner);
        }
    }
    if !uncovered.is_empty() {
        return SiteStep::Inline {
            names: uncovered,
            nested: true,
        };
    }
    for (&name, list) in contexts {
        if list.iter().any(|&(span, ctx, _)| !covered(name, span, ctx)) {
            if uncovered.is_empty() && allowed != Some(sites) {
                return SiteStep::Filter;
            }
            uncovered.insert(name);
        }
    }
    if uncovered.is_empty() {
        SiteStep::Ready
    } else {
        SiteStep::Inline {
            names: uncovered,
            nested: false,
        }
    }
}

#[test]
fn a_stalled_site_filter_inlines_only_the_uncovered_component() {
    let ctx = ContextKey::default();
    let span = Span::point(1, 1);
    let other = Span::point(2, 1);
    let mut contexts = UseContexts::from([
        ("Card", vec![(span, Some(ctx), None)]),
        ("Label", vec![(other, Some(ctx), None)]),
    ]);
    let retained = SiteContexts::from([
        (("Card".into(), span, false), ctx),
        (("Label".into(), other, false), ctx),
    ]);
    assert_eq!(
        site_step(&contexts, vec![], None, &retained),
        SiteStep::Ready
    );
    // Model an expansion that left a tainted call in the tree even after filtering.
    contexts
        .get_mut("Card")
        .unwrap()
        .push((Span::point(3, 1), None, Some("tainted")));
    assert_eq!(
        site_step(&contexts, vec![], None, &retained),
        SiteStep::Filter
    );
    assert_eq!(
        site_step(&contexts, vec![], Some(&retained), &retained),
        SiteStep::Inline {
            names: ["Card"].into(),
            nested: false
        }
    );
}

pub(crate) struct Prepared {
    keep: BTreeSet<String>,
    filter: Option<SiteContexts>,
    // Retain at most the initial and final expansions of the same candidates.
    unfiltered: Option<Box<Selection>>,
    pub(crate) types: Option<contract_types::Types>,
    pub(crate) expanded: contract_syntax::Expanded,
    pub(crate) called: Vec<Component>,
    pub(crate) defs: BTreeMap<(String, ContextKey), ()>,
    pub(crate) site_contexts: SiteContexts,
    pub(crate) a11y_templates: BTreeMap<String, Option<Expr>>,
}

/// Select pure display components with two or more uses reachable from the entry,
/// retaining every `(component, ContextKey)` variant with `>= 2` uses (capped at 2
/// variants per component) while selectively inlining singleton or tainted uses.
/// `None` keeps the whole file on inline expansion.
#[cfg(test)]
pub(crate) fn prepare(
    checked: &Checked<'_>,
    capture_callers: bool,
    work: &mut AdmissionWork,
) -> Option<Prepared> {
    prepare_with_expanded_tier(
        checked.file,
        &checked.types,
        &checked.expanded,
        capture_callers,
        false,
        None,
        &mut BTreeSet::new(),
        &Default::default(),
        None,
        work,
    )
}

fn needs_expanded_ids(file: &contract_syntax::File, expanded: &contract_syntax::Expanded) -> bool {
    // Scan the expanded view only for commands with a literal target.
    let duplicates = std::cell::LazyCell::new(|| {
        let mut seen = HashSet::new();
        let mut repeated = HashSet::new();
        for node in Node::walk(&expanded.root.view) {
            let Node::Element { attrs, .. } = node else {
                continue;
            };
            for a in attrs {
                if let ("id", Expr::Str(id, _)) = (a.name.as_str(), &a.value) {
                    if !seen.insert(id) {
                        repeated.insert(id);
                    }
                }
            }
        }
        repeated
    });
    file.components.iter().flat_map(|c| &c.actions).any(|a| {
        contract_syntax::inline::any_command(&a.body, &|name, args| {
            matches!(name, "focus" | "selectText" | "scrollIntoView")
                && matches!(args.first(), Some(Expr::Str(id, _))
                    if !expanded.unexpanded.is_empty() || duplicates.contains(id))
        })
    })
}

/// The components in `apart` expand. When only that can give the page's types, admission adds those
/// that draw `children` at more than one place and returns `None`.
pub(crate) fn prepare_with_expanded_tier(
    file: &contract_syntax::File,
    types: &contract_types::Types,
    expanded: &contract_syntax::Expanded,
    capture_callers: bool,
    allow_frames: bool,
    mut census: Option<&mut crate::FramingCensus>,
    apart: &mut BTreeSet<String>,
    options: &crate::LowerOptions,
    mut previous: Option<Prepared>,
    #[cfg(test)] work: &mut AdmissionWork,
) -> Option<Prepared> {
    // Without the checks that `keep_keyed_calls` leaves out, a shared body can lose a style or
    // a native look of its caller.
    let strict = !allow_frames || !file.vnext().is_some_and(|v| v.keep_keyed_calls);
    let anchored = |c: &Component| {
        Node::walk(&c.view).any(|n| {
            matches!(n, Node::Element { attrs, .. } if attrs.iter().any(|a| a.name == "contextTarget"))
        })
    };
    if file.components.len() <= 1 || file.components.iter().any(anchored) {
        if let Some(cs) = census.as_deref_mut() {
            cs.reject_all_unset("has-context-target");
        }
        return None;
    }
    let mut use_counts = BTreeMap::<&str, usize>::new();
    for instance in expanded.instances.iter().skip(1) {
        *use_counts.entry(&instance.component).or_default() += 1;
    }
    let keyed = if allow_frames {
        let (counts, targets) = crate::components_frames::reachable_component_uses(file);
        for (name, count) in counts {
            let entry = use_counts.entry(name).or_default();
            *entry = (*entry).max(count);
        }
        targets
    } else {
        BTreeSet::new()
    };
    let single_use = |name: &str| {
        allow_frames
            && (keyed.contains(name)
                || expanded.task_frames.contains_key(name)
                || expanded.unexpanded.contains(name))
    };
    let keeps_task = |c: &Component| {
        let mut kept = expanded.framed_tasks.iter();
        kept.any(|task| c.tasks.iter().any(|t| t.span == task.span))
    };
    let mut inline_edits = HashSet::new();
    for (action, &instance) in expanded.root.actions.iter().zip(&expanded.action_instances) {
        if instance != 0 && contract_syntax::inline::calls::joins_record_edits(action) {
            inline_edits.insert(&expanded.instances[instance as usize].component);
        }
    }
    let keep_ids = needs_expanded_ids(file, expanded);
    // The classes that give a button the native look, or `None` when some class is placed.
    let native = file
        .styles
        .iter()
        .filter(|s| strict && s.attrs.iter().any(crate::components_frames::native_look));
    let native: BTreeSet<&str> = native.map(|s| s.name.as_str()).collect();
    let classes = (!file.styles.iter().any(|s| s.attrs.iter().any(placed))).then_some(&native);
    let style_map: BTreeMap<&str, &[Attr]> = file
        .styles
        .iter()
        .map(|s| (s.name.as_str(), s.attrs.as_slice()))
        .collect();
    // Folded once, and only when a candidate's font or style rows need the design.
    let folded = std::cell::OnceCell::new();
    #[cfg(test)]
    let foldings = std::cell::Cell::new(0);
    let folding = || {
        folded
            .get_or_init(|| {
                #[cfg(test)]
                foldings.set(foldings.get() + 1);
                crate::theme::lint_folding(file)
            })
            .as_ref()
    };
    let families = std::cell::OnceCell::new();
    let family_tokens = || {
        families.get_or_init(|| {
            folding()
                .into_iter()
                .flat_map(|folding| &folding.tokens)
                .filter(|token| token.kind == exact_forma::Kind::Family)
                .map(|token| {
                    let stacks = token.values.iter().map(|value| value.css()).collect();
                    (token.name.clone(), stacks)
                })
                .collect()
        })
    };
    let placed_vars = crate::var_tokens::placed(file);
    let repeats = crate::components_frames::draw_children_twice(&file.components);
    let expands = |name: &str| repeats.contains(name) && apart.contains(name);
    let page_roots = contract_types::page_roots(file, types);
    let mut keep = BTreeSet::new();
    let mut no_label_template = BTreeSet::new();
    let mut candidates = BTreeMap::new();
    let around = std::cell::LazyCell::new(|| Around::new(&file.components));
    let signatures = std::cell::LazyCell::new(|| {
        crate::components_frames::bare_signatures(file, types, &around.tied)
    });
    let mut untyped_actions = BTreeMap::new();
    let mut svg_tint_props: BTreeMap<String, BTreeSet<String>> = BTreeMap::new();
    for (ci, c) in file.components.iter().enumerate().skip(1) {
        let min_count = if single_use(&c.name) {
            1
        } else {
            crate::components_frames::min_uses(c, false)
        };
        let count = use_counts.get(c.name.as_str()).copied().unwrap_or(0);
        if count < min_count {
            if let Some(cs) = census.as_deref_mut() {
                cs.reject(
                    &c.name,
                    match count {
                        0 => "unused",
                        1 => "single-use",
                        _ => "insufficient-context-uses",
                    },
                );
            }
            continue;
        }
        let Some(ct) = types.components.get(ci) else {
            if let Some(cs) = census.as_deref_mut() {
                cs.reject(&c.name, "missing-types");
            }
            continue;
        };
        // Both tiers can read facts that expansion hoists to the root.
        let shareable = c
            .resources
            .iter()
            .all(contract_syntax::inline::reads_device)
            && c.mutations.is_empty()
            && c.sequences.is_empty()
            && c.tools.is_empty()
            && c.provides.is_empty()
            && c.exposes.is_empty()
            && c.params.list.is_empty()
            && c.anatomy.is_empty();
        let stateless = c.states.is_empty() && c.actions.is_empty();
        let typed = (ct.props.iter())
            .all(|t| !matches!(t, contract_types::Ty::Action(_)) && t.is_complete())
            && ct.derives.iter().all(contract_types::Ty::is_complete);
        let candidate = if apart.contains(&c.name) {
            Err("apart")
        } else if placed_vars.contains(c.name.as_str()) {
            Err("scoped-property")
        } else if page_roots.contains(c.name.as_str()) && !single_use(&c.name) {
            Err("page-root")
        } else if !allow_frames && (!shareable || !stateless) {
            Err("has-state-action-or-host-decls")
        } else if !shareable {
            Err("has-host-or-ambient-decls")
        } else if !c.tasks.is_empty() && !c.supports_frame_tasks(keeps_task(c)) {
            Err("task-needs-inline-owner")
        } else if stateless && typed && display_only(c, classes.is_some()) {
            Ok((false, Signatures::new()))
        } else if inline_edits.contains(&c.name) {
            Err("shared-record-edit")
        } else if allow_frames {
            crate::components_frames::framed_candidate(
                c,
                ct,
                &signatures,
                classes,
                &style_map,
                (keyed.contains(c.name.as_str()), strict),
                &around.tied,
            )
        } else if !typed {
            Err("incomplete-or-action-prop-types")
        } else {
            Err("non-display-view")
        };
        let admission = candidate.and_then(|(framed, untyped)| {
            if derive_depth(c) > DERIVE_DEPTH {
                return Err("derive-depth-exceeded");
            }
            // A negative size stops a shared page as it starts, and an expanded page ignores
            // it. Admission can refuse a constant one only if the prop is the number.
            let inputs = shared_inputs(
                c,
                ct,
                types,
                file,
                &family_tokens,
                (keep_ids, strict),
                &style_map,
            )
            .filter(|inputs| !inputs.number_within)
            .ok_or("literal-input")?;
            Ok((framed, untyped, inputs))
        });
        match admission {
            Ok((framed, untyped, mut inputs)) => {
                if !untyped.is_empty() {
                    untyped_actions.insert(c.name.as_str(), untyped);
                }
                keep.insert(c.name.clone());
                if framed || inputs.hidden_prop {
                    no_label_template.insert(c.name.as_str());
                }
                if !inputs.tint_props.is_empty() {
                    svg_tint_props.insert(
                        c.name.clone(),
                        inputs.tint_props.into_iter().map(str::to_owned).collect(),
                    );
                }
                candidates.append(&mut inputs.styles);
            }
            Err(reason) => {
                if let Some(cs) = census.as_deref_mut() {
                    cs.reject(&c.name, reason);
                }
            }
        }
    }
    // A shared body can hold a copy of a child that is not shared. The copy lowers without
    // the caller's values, so its inputs pass the same check.
    let mut copied = BTreeSet::new();
    let reads_router =
        |c: &Component| router_read(types, c).is_some_and(|name| reads_outer(c, name));
    if allow_frames && strict {
        let kept = file.components.iter().filter(|c| keep.contains(&c.name));
        let held: BTreeSet<&str> = kept
            .flat_map(crate::components_frames::direct_use_targets)
            .collect();
        for (c, ct) in file.components.iter().zip(&types.components).skip(1) {
            // Only the root owns the router, which a component that a route names can read.
            if !held.contains(c.name.as_str())
                || reads_router(c)
                || !crate::components_frames::copyable(c, classes)
            {
                continue;
            }
            if let Some(mut inputs) = shared_inputs(
                c,
                ct,
                types,
                file,
                &family_tokens,
                (keep_ids, strict),
                &style_map,
            ) {
                // The body's label would include text that the caller's value hides.
                if !inputs.hidden_prop {
                    copied.insert(c.name.as_str());
                    candidates.append(&mut inputs.styles);
                }
            }
        }
    }
    for refused in expanded_style_refusals(
        file,
        types,
        expanded,
        &candidates,
        folding,
        #[cfg(test)]
        work,
    ) {
        copied.remove(refused);
        if keep.remove(refused) {
            if let Some(cs) = census.as_deref_mut() {
                cs.drop_candidate(refused, "expanded-style-refusal");
            }
        }
    }
    if !strict {
        // A wheel veto depends on the caller's action, even through a wrapper.
        let wheel = |a: &Attr| a.name == "wheel";
        let wheel = |n: &Node| matches!(n, Node::Element { attrs, .. } if attrs.iter().any(wheel));
        let plain = file.components.iter().zip(&types.components);
        let plain = plain.filter(|(c, ct)| {
            !Node::walk(&c.view).any(wheel) && !text_menu_needs_caller(c, ct, &style_map)
        });
        copied = plain.map(|(c, _)| c.name.as_str()).collect();
    }
    // A child copied into a shared wrapper also loses the caller's ancestors.
    copied.retain(|name| !placed_vars.contains(name) && !expands(name));
    for c in file.components.iter().filter(|c| !c.resources.is_empty()) {
        let calls = |n: &Node| matches!(n, Node::Use { name, .. } if *name == c.name);
        let tied = |by: &&Component| around.tied.contains(by.name.as_str());
        if (file.components.iter().skip(1).filter(tied)).any(|by| Node::walk(&by.view).any(calls)) {
            copied.remove(c.name.as_str());
        }
    }
    if allow_frames {
        let before = census.is_some().then(|| keep.clone());
        crate::components_frames::prune_nested_dag(file, &mut keep, &copied);
        if let Some(before) = before {
            crate::components_census::record_pruned(
                census.as_deref_mut(),
                &before,
                &keep,
                "nested-dag-pruned",
            );
        }
    }
    #[cfg(test)]
    {
        work.foldings += foldings.get();
    }
    if keep.is_empty() {
        return None;
    }
    // Precompute derive-hygienic a11y-merge templates for candidates so uses under
    // `a11y-merge=true` can compile once when extraction succeeds cleanly.
    let mut a11y_templates: BTreeMap<String, Option<Expr>> = BTreeMap::new();
    for c in file.components.iter().skip(1) {
        if !keep.contains(&c.name) || no_label_template.contains(c.name.as_str()) {
            continue;
        }
        if let Ok(tmpl) = crate::a11y_merge::component_template(file, c, router_read(types, c)) {
            // The caller that builds the merged label cannot see a resource of a child.
            if !tmpl.as_ref().is_some_and(|e| reads_own_resource(c, e)) {
                a11y_templates.insert(c.name.clone(), tmpl);
            }
        }
    }
    // Selective per-use-site retention (`LLP 1243.002` D4):
    // Retain every `(name, ContextKey)` variant with `>= min_uses` (capped at 2 variants per
    // component) while selectively inlining singleton, tainted, or unproved-tint sites.
    let icons: BTreeMap<&str, _> = (file.components.iter())
        .filter(|c| keep.contains(&c.name))
        .filter_map(|c| Some((c.name.as_str(), crate::components_drawings::drawings(c)?)))
        .collect();
    let boxed = |name: &str| options.in_box.contains(name);
    let mut allowed_sites: Option<SiteContexts> = None;
    let mut unfiltered = None;
    loop {
        if keep.is_empty() {
            return None;
        }
        let retain = |name: &str, span, popover| {
            allowed_sites
                .as_ref()
                .is_none_or(|sites| sites.contains_key(&(name.to_owned(), span, popover)))
        };
        // Recheck admission on the published tree. Only an identical set of
        // calls and site filter can use the earlier argument substitutions.
        let cached =
            if let Some(p) = previous.take_if(|p| p.keep == keep && p.filter == allowed_sites) {
                Some((p.expanded, p.called))
            } else {
                previous
                    .as_mut()
                    .filter(|p| p.keep == keep && allowed_sites.is_none())
                    .and_then(|p| p.unfiltered.take())
                    .map(|s| *s)
            };
        let reused = cached.and_then(|selection| prune_elements(file, &keep, selection));
        let (ex, called, errors) = match reused {
            Some((ex, called)) => (ex, called, Vec::new()),
            None => {
                #[cfg(test)]
                EXPANSIONS.set(EXPANSIONS.get() + 1);
                contract_syntax::inline::expand_selective_sites(
                    file,
                    &keep,
                    Some(&retain),
                    capture_callers,
                    expanded,
                )
            }
        };
        // Collect use contexts from the expanded root AND from kept component bodies (for nested DAG uses).
        let mut contexts = use_contexts(
            (&ex.root, &types.components[0]),
            &expanded.task_frames,
            &style_map,
            &svg_tint_props,
            &untyped_actions,
            &boxed,
            &around,
            strict,
        );
        // A key on another call can keep the frame of a page's component. The page's own call still
        // expands, so that its root element carries the visit's key.
        if let Some(routes) = &file.routes {
            for (name, at) in crate::components_frames::page_calls(&ex.root.view, &routes.slot) {
                let sites = contexts.get_mut(name).filter(|_| page_roots.contains(name));
                for (span, context, why) in sites.into_iter().flatten() {
                    if *span == at {
                        (*context, *why) = (None, Some("page-root"));
                    }
                }
            }
        }
        let mut body_called: BTreeSet<&str> = BTreeSet::new();
        let mut body_sites = Vec::new();
        if allow_frames {
            for caller in called.iter().zip(&types.components).skip(1) {
                let c = caller.0;
                if keep.contains(&c.name) {
                    let body_ctxs = use_contexts(
                        caller,
                        &expanded.task_frames,
                        &style_map,
                        &svg_tint_props,
                        &untyped_actions,
                        &boxed,
                        &around,
                        strict,
                    );
                    for (name, list) in body_ctxs {
                        body_called.insert(name);
                        for &(sp, ctx, _) in &list {
                            body_sites.push((name, sp, ctx, c.name.as_str()));
                        }
                        let own = contexts.entry(name).or_default();
                        own.extend(list);
                    }
                }
            }
        }
        let mut next_keep = BTreeSet::new();
        let mut defs = BTreeMap::new();
        let mut site_contexts = SiteContexts::new();
        for name in &keep {
            let all = contexts.get(name.as_str()).map_or(&[][..], Vec::as_slice);
            if allowed_sites.is_none() {
                if let Some(cs) = census.as_deref_mut() {
                    cs.set_contexts(name, all);
                }
            }
            let has_a11y_tmpl = a11y_templates.contains_key(name);
            let mut by_ctx: BTreeMap<ContextKey, Vec<Span>> = BTreeMap::new();
            for &(span, ctx, _) in all {
                let Some(ctx) = ctx else {
                    continue;
                };
                if ctx.a11y_merged && !has_a11y_tmpl {
                    continue;
                }
                by_ctx.entry(ctx).or_default().push(span);
            }
            let had_valid_ctx = !by_ctx.is_empty();
            let min_uses = if single_use(name) {
                1
            } else {
                let nested = body_called.contains(name.as_str());
                let c = file.components.iter().find(|c| c.name == *name);
                c.map_or(2, |c| crate::components_frames::min_uses(c, nested))
            };
            let mut groups: Vec<(ContextKey, Vec<Span>)> = by_ctx
                .into_iter()
                .filter(|(_, spans)| spans.len() >= min_uses)
                .collect();
            groups.sort_by(|a, b| b.1.len().cmp(&a.1.len()).then_with(|| a.0.cmp(&b.0)));
            groups.truncate(2);
            if groups.is_empty() {
                if let Some(cs) = census.as_deref_mut() {
                    cs.drop_candidate(
                        name,
                        crate::components_census::site_drop_reason(all, had_valid_ctx, false),
                    );
                }
                continue;
            }
            // A tainted occurrence or inconsistent accessibility merge forces
            // the entire span inline. Popover variants can be retained separately.
            let mut span_ctx: BTreeMap<Span, Option<bool>> = BTreeMap::new();
            for &(span, ctx, _) in all {
                let merged = ctx.map(|c| c.a11y_merged);
                span_ctx
                    .entry(span)
                    .and_modify(|prev| {
                        if *prev != merged {
                            *prev = None;
                        }
                    })
                    .or_insert(merged);
            }
            let mut kept_any = false;
            let mut dropped = crate::components_census::site_drop_reason(all, had_valid_ctx, true);
            for (ctx, spans) in groups {
                let clean: Vec<Span> = spans
                    .into_iter()
                    .filter(|sp| span_ctx.get(sp).copied().flatten() == Some(ctx.a11y_merged))
                    .collect();
                if clean.len() < min_uses {
                    continue;
                }
                if let Some(drawings) = icons.get(name.as_str()) {
                    let bodies = called.iter().skip(1).filter(|c| keep.contains(&c.name));
                    let nodes =
                        Node::walk(&ex.root.view).chain(bodies.flat_map(|c| Node::walk(&c.view)));
                    if !drawings.repay(name, &clean, nodes, options.web_target) {
                        dropped = "conditional-svg";
                        continue;
                    }
                }
                kept_any = true;
                defs.insert((name.clone(), ctx), ());
                for sp in clean {
                    site_contexts.insert((name.clone(), sp, ctx.popover_child), ctx);
                }
            }
            if kept_any {
                next_keep.insert(name.clone());
            } else if let Some(cs) = census.as_deref_mut() {
                cs.drop_candidate(name, dropped);
            }
        }
        if allow_frames {
            let before = census.is_some().then(|| next_keep.clone());
            crate::components_frames::prune_nested_dag(file, &mut next_keep, &copied);
            if let Some(before) = before {
                crate::components_census::record_pruned(
                    census.as_deref_mut(),
                    &before,
                    &next_keep,
                    "nested-dag-pruned",
                );
            }
        }
        if next_keep != keep {
            unfiltered = None;
            keep = next_keep;
            allowed_sites = None;
            continue;
        }
        match site_step(
            &contexts,
            body_sites,
            allowed_sites.as_ref(),
            &site_contexts,
        ) {
            SiteStep::Ready => {}
            SiteStep::Filter => {
                if expanded.decided_arms && allowed_sites.is_none() && errors.is_empty() {
                    unfiltered = Some(Box::new((ex, called)));
                }
                allowed_sites = Some(site_contexts);
                continue;
            }
            SiteStep::Inline { names, nested } => {
                next_keep.retain(|name| !names.contains(name.as_str()));
                if allow_frames {
                    crate::components_frames::prune_nested_dag(file, &mut next_keep, &copied);
                }
                let dropped = keep.difference(&next_keep);
                if keep.len() == next_keep.len()
                    || dropped
                        .clone()
                        .any(|name| expanded.unexpanded.contains(name))
                {
                    if let Some(cs) = census.as_deref_mut() {
                        cs.reject_all_unset(if nested {
                            "uncovered-body-site-fallback"
                        } else {
                            "site-fixpoint-fallback"
                        });
                    }
                    return None;
                }
                if let Some(cs) = census.as_deref_mut() {
                    for name in dropped {
                        let why = if !names.contains(name.as_str()) {
                            "nested-dag-pruned"
                        } else if nested {
                            "nested-parent-uncovered-body-site"
                        } else {
                            "site-fixpoint-fallback"
                        };
                        cs.drop_candidate(name, why);
                    }
                }
                unfiltered = None;
                keep = next_keep;
                allowed_sites = None;
                continue;
            }
        }
        let full = &expanded.root;
        let same = errors.is_empty()
            && (allow_frames
                || (ex.root.states.len() == full.states.len()
                    && ex.root.actions.len() == full.actions.len()));
        if !same || defs.is_empty() {
            if let Some(cs) = census.as_deref_mut() {
                cs.reject_all_unset("expansion-mismatch-fallback");
            }
            return None;
        }
        let Ok(projected) = crate::components_frames::project_types(expanded, types, &ex, false)
        else {
            if let Some(cs) = census.as_deref_mut() {
                cs.reject_all_unset("type-projection-fallback");
            }
            // A kept call holds its `children` once, however many places draw them.
            apart.extend(repeats.into_iter().map(str::to_owned));
            return None;
        };
        return Some(Prepared {
            keep,
            unfiltered,
            filter: allowed_sites,
            types: crate::components_frames::with_signatures(
                file,
                types,
                projected,
                &untyped_actions,
            ),
            expanded: ex,
            called,
            defs,
            site_contexts,
            a11y_templates,
        });
    }
}

type Selection = (contract_syntax::Expanded, Vec<Component>);

/// A removed element tree adds no calls, declarations or region tags. Keep the
/// expanded calls and their argument substitutions, then check their contexts again.
fn prune_elements(
    file: &contract_syntax::File,
    keep: &BTreeSet<String>,
    (mut ex, called): Selection,
) -> Option<Selection> {
    use contract_syntax::inline::settled;
    if ex.folded_arms || ex.too_large {
        return None;
    }
    // Shared bodies can fold conditions independently of the expanded root.
    for c in called.iter().skip(1).filter(|c| keep.contains(&c.name)) {
        if Node::walk(&c.view)
            .any(|n| matches!(n, Node::When {cond, ..} if settled(cond).is_some()))
        {
            return None;
        }
    }
    let mut written = BTreeMap::new();
    for node in file.components.iter().flat_map(|c| Node::walk(&c.view)) {
        if let Node::When {
            span,
            cond,
            then,
            otherwise,
            ..
        } = node
        {
            if written.insert(*span, (cond, then, otherwise)).is_some() {
                return None;
            }
        }
    }
    let elements = |nodes: &[Node]| Node::walk(nodes).all(|n| matches!(n, Node::Element { .. }));
    let mut pending: Vec<_> = ex.root.view.iter_mut().collect();
    while let Some(node) = pending.pop() {
        if let Node::When {
            cond,
            then,
            otherwise,
            span,
            ..
        } = node
        {
            if let Some(on) = settled(cond) {
                let dead = if on { &mut *otherwise } else { &mut *then };
                if let Some((original, yes, no)) = written.get(span) {
                    if settled(original).is_none() {
                        if !elements(if on { no } else { yes }) || !elements(dead) {
                            return None;
                        }
                        dead.clear();
                    }
                } else if !dead.is_empty() {
                    return None;
                }
            }
        }
        pending.extend(node.child_lists_mut().flatten());
    }
    ex.decided_arms = false;
    ex.owning_arms = false;
    Some((ex, called))
}

#[test]
fn reusing_a_route_bar_matches_fresh_expansion() {
    use contract_syntax::inline::{expand, expand_selective_sites};
    let source = r#"component App:
  view:
    main:
      Screen(back=true)
      Screen(back=false)
component Screen(back: bool):
  view:
    column navigationKey="home":
      header:
        if !back:
          text "Next"
        else:
          text "Back"
        if true:
          text "Always"
        else:
          text "Still checked"
component Title:
  view:
    text "Next"
"#;
    for (body, reusable) in [("text \"Next\"", true), ("Title()", false)] {
        let file = contract_syntax::parse(&source.replacen("text \"Next\"", body, 1)).unwrap();
        let mut checked = expand(&file).unwrap();
        assert!(checked.decided_arms);
        let keep = BTreeSet::new();
        let select = |ex: &contract_syntax::Expanded| {
            let (root, called, errors) = expand_selective_sites(&file, &keep, None, true, ex);
            assert!(errors.is_empty());
            (root, called)
        };
        let cached = prune_elements(&file, &keep, select(&checked));
        assert_eq!(cached.is_some(), reusable);
        if let Some(reused) = cached {
            checked.owning_arms = false;
            assert_eq!(reused, select(&checked));
        }
    }
}

#[cfg(test)]
std::thread_local! {
    pub(crate) static EXPANSIONS: std::cell::Cell<usize> = const { std::cell::Cell::new(0) };
}
