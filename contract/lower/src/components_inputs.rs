//! What a shared component reads from each call: styles, tints, sizes and text menus.

use crate::components::component_inputs;
#[cfg(test)]
use crate::components_admit::AdmissionWork;
use crate::components_frames::{bundled_family, style_prop_reads, style_results};
use contract_syntax::{Attr, Component, Expr, Node, Span, VisitSpans};
use std::collections::{BTreeMap, BTreeSet, HashMap};
use std::hash::{DefaultHasher, Hash, Hasher};
use std::mem::discriminant;

/// Each candidate's style attribute, by its place and name: its component, its rows, and whether
/// it is a shorthand, whose only admission check is a colour chosen by the system's scheme.
/// The sizes that calls give an element share the place of its `style`.
type StyleRows<'a> = BTreeMap<
    (contract_syntax::Span, &'a str),
    (&'a str, &'static [exact_kernel_style::StyleId], bool),
>;

/// The design's family tokens, folded only when a shared component's font needs them.
type FamilyTokens<'f> = dyn Fn() -> &'f BTreeMap<String, Vec<String>> + 'f;

#[derive(Default)]
pub(crate) struct SharedInputs<'a> {
    pub(crate) styles: StyleRows<'a>,
    pub(crate) tint_props: BTreeSet<&'a str>,
    pub(crate) hidden_prop: bool,
    /// A size reads its number through another prop, such as a field of a record.
    pub(crate) number_within: bool,
}

/// Whether AppKit decides from the caller's action to show the menu of a text in `c`.
pub(crate) fn text_menu_needs_caller(
    c: &Component,
    types: &contract_types::ComponentTypes,
    styles: &BTreeMap<&str, &[Attr]>,
) -> bool {
    let action = |ty| matches!(ty, &contract_types::Ty::Action(_));
    types.props.iter().any(action)
        && Node::walk(&c.view).any(|n| {
            let Node::Element { tag, attrs, .. } = n else {
                return false;
            };
            if tag != "text" || !attrs.iter().any(|a| a.name == "contextmenu") {
                return false;
            }
            let style = |name: &str| styles.get(name).copied();
            let Ok(class) = crate::class::rows(attrs, &style, &[]) else {
                return true;
            };
            let rows = class.as_ref().map_or(&[][..], |(_, rows)| rows.as_slice());
            attrs.iter().chain(rows).any(|row| {
                row.name == "user-select" && !matches!(&row.value, Expr::Str(s, _) if s == "none")
            })
        })
}

/// The component whose text menu costs the call at `call` its frame, with the component called.
pub(crate) fn text_menu_at<'a>(
    file: &'a contract_syntax::File,
    types: &contract_types::Types,
    call: Span,
) -> Option<(&'a Component, &'a Component)> {
    let named = |name: &str| file.components.iter().position(|c| c.name == name);
    let mut calls = file.components.iter().flat_map(|c| Node::walk(&c.view));
    let target = calls.find_map(|n| match n {
        Node::Use { name, span, .. } if *span == call => named(name),
        _ => None,
    })?;
    let styles = file.styles.iter();
    let styles = styles.map(|s| (s.name.as_str(), s.attrs.as_slice()));
    let styles: BTreeMap<_, _> = styles.collect();
    let (mut seen, mut pending) = (BTreeSet::new(), vec![target]);
    while let Some(i) = pending.pop() {
        let c = &file.components[i];
        if !seen.insert(i) {
            continue;
        }
        if text_menu_needs_caller(c, types.components.get(i)?, &styles) {
            return Some((c, &file.components[target]));
        }
        let children = crate::components_frames::direct_use_targets(c);
        pending.extend(children.into_iter().filter_map(named));
    }
    None
}

pub(crate) fn shared_inputs<'a>(
    c: &'a Component,
    types: &contract_types::ComponentTypes,
    all: &contract_types::Types,
    file: &contract_syntax::File,
    family_tokens: &FamilyTokens<'_>,
    (keep_ids, strict): (bool, bool),
    styles: &BTreeMap<&str, &[Attr]>,
) -> Option<SharedInputs<'a>> {
    use crate::{
        tags::{self, AttrTarget},
        values::{self, PropSyntax},
    };
    use contract_types::Ty;
    if text_menu_needs_caller(c, types, styles) {
        return None;
    }
    let mut inputs = SharedInputs::default();
    let props: BTreeMap<_, _> = component_inputs(c)
        .zip(&types.props)
        .map(|(p, ty)| (p.name.as_str(), ty))
        .collect();
    let derives: BTreeMap<_, _> = c
        .derives
        .iter()
        .map(|d| (d.name.as_str(), &d.expr))
        .collect();
    // A colour shows a state's start value, so it reads what that value reads.
    let mut sources = derives.clone();
    sources.extend(c.states.iter().map(|s| (s.name.as_str(), &s.expr)));
    let scope = std::cell::OnceCell::new();

    for node in Node::walk(&c.view) {
        // The rows of `with style` land on elements, so they pass the same check.
        let (tag, positional, attrs): (&str, &[Expr], &[Attr]) = match node {
            Node::Element {
                tag,
                positional,
                attrs,
                ..
            } => (tag, positional, attrs),
            Node::WithStyle { attrs, .. } if strict => ("", &[], attrs),
            _ => continue,
        };
        let reads_input = |value: &Expr| value.walk().any(|e| matches!(e, Expr::Ident(..)));
        if positional.first().is_some_and(|value| {
            tags::tag(tag)
                .and_then(|tag| tag.positional)
                .is_some_and(|prop| match values::prop_syntax(tag, prop) {
                    PropSyntax::Value => false,
                    PropSyntax::Symbol => !crate::components_frames::is_non_literal_symbol_expr(
                        value, &props, &derives,
                    ),
                    _ => true,
                })
                && reads_input(value)
        }) {
            return None;
        }
        for a in attrs {
            // The web publisher counts literal targets after substituting the caller's props.
            // A shared declaration would hide repeated IDs from that check.
            if keep_ids && a.name == "id" {
                return None;
            }
            if matches!(
                a.value,
                Expr::Str(..) | Expr::Number(..) | Expr::Bool(..) | Expr::None(..)
            ) {
                continue;
            }
            let name = if let Some((state, row)) = contract_syntax::state::state_of(&a.name) {
                if crate::states::literal_rows(state) && reads_input(&a.value) {
                    return None;
                }
                row
            } else {
                &a.name
            };
            let literal = tags::requires_authored_value(name)
                || matches!(name, "a11y-merge" | "-exact-safe-area-extend" | "accept")
                || (name == "type" && !contract_syntax::text_input_type(&a.value));
            if literal && reads_input(&a.value) {
                return None;
            }
            let Some(target) = tags::attr(name) else {
                continue;
            };
            let operands = || style_results(&a.value).flat_map(Expr::walk);
            match target {
                AttrTarget::Prop(prop) | AttrTarget::InvertedBoolProp(prop) => {
                    let syntax = values::prop_syntax(name, prop);
                    if syntax == PropSyntax::Value
                        || !operands().any(|e| matches!(e, Expr::Ident(..)))
                    {
                        continue;
                    }
                    match syntax {
                        PropSyntax::AriaBool => {}
                        PropSyntax::AriaWords(_, words) if values::aria_takes_bool(words) => {}
                        _ => return None,
                    }
                    // A constant derive can inline to a string that needs checking or rewriting.
                    let reads = style_prop_reads(&a.value, &derives)?;
                    if reads.is_empty()
                        || !reads
                            .iter()
                            .all(|id| matches!(props.get(id), Some(Ty::Bool)))
                    {
                        return None;
                    }
                    // Label extraction skips a literal aria-hidden=true after substitution.
                    if name == "aria-hidden" && matches!(a.value, Expr::Ident(..)) {
                        inputs.hidden_prop = true;
                    }
                    continue;
                }
                AttrTarget::Styles(_) | AttrTarget::Flex | AttrTarget::Shorthand => {}
                _ => continue,
            }
            let syntax = values::style_syntax(&target);
            let drawing =
                |tag| tag == "svg" || crate::components_frames::SVG_INNER_TAGS.contains(&tag);
            if (syntax != values::StyleSyntax::Value || !props.is_empty())
                && operands().any(|e| matches!(e, Expr::Ident(..)))
            {
                let colour =
                    matches!(&target, AttrTarget::Styles(rows) if values::scheme_colours(rows));
                let read = style_prop_reads(&a.value, if colour { &sources } else { &derives });
                if syntax != values::StyleSyntax::Value
                    && !(syntax == values::StyleSyntax::Sides
                        && read.as_ref().is_some_and(|read| {
                            crate::components_frames::is_numeric_only_sides_expr(
                                &a.value, &props, read,
                            )
                        }))
                {
                    return None;
                }
                let is_number = || {
                    let scope = scope.get_or_init(|| all.component_scope(c, types).for_probe());
                    contract_types::infer(&a.value, scope, &all.shapes) == Ok(Ty::Number)
                };
                let number_props = read.as_ref().is_some_and(|read| {
                    let mut types = read.iter().filter_map(|name| props.get(name));
                    types.all(|ty| **ty == Ty::Number)
                });
                if !number_props {
                    if is_number() {
                        inputs.number_within = true;
                    } else if !strict && read.is_some() && !drawing(tag) {
                        // Each call checks the strings that it supplies.
                        continue;
                    } else if let (AttrTarget::Styles(rows), Some(_)) = (&target, read) {
                        let prop = crate::components_svg_tint::direct_svg_tint_prop(
                            tag, a, rows, &props, &derives,
                        )?;
                        inputs.tint_props.insert(prop);
                    } else {
                        return None;
                    }
                }
            }
            if let AttrTarget::Styles(rows) = target {
                // Inline lowering resolves the element's family, including a class's
                // family, before validating literal weights and styles.
                use exact_kernel_style::StyleId;
                if !file.fonts.is_empty()
                    && rows
                        .iter()
                        .any(|row| matches!(row, StyleId::FontWeight | StyleId::FontStyle))
                    && bundled_family(file, family_tokens(), attrs)
                {
                    return None;
                }
                inputs
                    .styles
                    .insert((a.span, a.name.as_str()), (&c.name, rows, false));
            }
            // Inline lowering checks each part of a shorthand chosen by a branch; a branch on
            // the system's scheme is refused there as it is for a longhand colour.
            if let (AttrTarget::Shorthand, Expr::Ternary(..)) = (target, &a.value) {
                let rows = crate::shorthands::rows(name);
                if values::scheme_colours(rows) {
                    inputs
                        .styles
                        .insert((a.span, a.name.as_str()), (&c.name, rows, true));
                }
            }
        }
    }
    if inputs.hidden_prop && crate::a11y_merge::needs_pass(&c.view) {
        return None;
    }
    if !inputs.tint_props.is_empty()
        && !crate::components_svg_tint::is_self_contained_svg_component(c)
    {
        return None;
    }
    Some(inputs)
}

/// Keep literals and bare names out of the expression cache.
#[derive(PartialEq, Eq, Hash)]
enum StyleLeaf<'a> {
    Number(u64),
    String(&'a str),
    Bool(bool),
    Ident(&'a str),
}

fn normalize_lifted_idents<'a>(value: &mut Expr, lifted: &mut impl FnMut(&str) -> Option<&'a str>) {
    if let Expr::Ident(name, _) = value {
        if let Some(first) = lifted(name) {
            first.clone_into(name);
        }
    } else {
        for child in value.operands_mut() {
            normalize_lifted_idents(child, lifted);
        }
    }
}

/// Group expansions by their literals and names. Only equal expressions
/// share a check, even when different patterns fall in the same bucket.
fn style_bucket(value: &Expr) -> u64 {
    let mut hash = DefaultHasher::new();
    for e in value.walk() {
        discriminant(e).hash(&mut hash);
        match e {
            Expr::Number(n, _) => n.to_bits().hash(&mut hash),
            Expr::Bool(b, _) => b.hash(&mut hash),
            Expr::Str(s, _) | Expr::Ident(s, _) | Expr::Call(s, ..) | Expr::Member(_, s, _) => {
                s.hash(&mut hash)
            }
            Expr::Binary(op, ..) => discriminant(op).hash(&mut hash),
            Expr::Unary(op, ..) => discriminant(op).hash(&mut hash),
            _ => {}
        }
    }
    hash.finish()
}

#[derive(Clone, Copy, PartialEq, Eq, Hash)]
struct StyleCheck<'a> {
    attr: &'a str,
    written: bool,
    rows: &'static [exact_kernel_style::StyleId],
    shorthand: bool,
    site: Option<Span>,
}

pub(crate) fn expanded_style_refusals<'a>(
    file: &'a contract_syntax::File,
    types: &contract_types::Types,
    expanded: &contract_syntax::Expanded,
    candidates: &StyleRows<'a>,
    folding: impl FnOnce() -> Option<&'a exact_forma::Folding>,
    #[cfg(test)] work: &mut AdmissionWork,
) -> BTreeSet<&'a str> {
    let mut refused = BTreeSet::new();
    if candidates.is_empty() {
        return refused;
    }
    #[cfg(test)]
    {
        work.walks += 1;
    }
    // Lowering declares these with the design, after admission: bind this file's own
    // profiles, axes and tokens, never what an earlier compile on this thread left.
    let _profiles = crate::color_profile::lint_scope(file);
    let mut cx = crate::cx::LowerCx::default();
    crate::theme::bind_axes(&mut cx, file);
    let (_theme, _) = crate::theme::lint_scope_folded(&mut cx, file, folding());
    let root = &expanded.root;
    let scope = types
        .component_scope(root, &types.components[0])
        .for_probe();
    // Use one representative name per typed declaration. A view binder or
    // another component's declaration can have the same written name.
    let has_lifted = crate::components_frames::has_lifted(expanded);
    let mut first_names = HashMap::new();
    let mut lifted = |name: &str| {
        use contract_types::Ref;
        if !has_lifted || !name.contains('#') {
            return None;
        }
        let (binding, ty) = scope.lookup(name)?;
        let (name, span) = match binding {
            Ref::Slot(i) => {
                let state = &root.states[i as usize];
                (&state.name, state.span)
            }
            Ref::Resource(i) => {
                let resource = &root.resources[i as usize];
                (&resource.name, resource.span)
            }
            Ref::Mutation(i) => {
                let mutation = &root.mutations[i as usize];
                (&mutation.name, mutation.span)
            }
            _ => return None,
        };
        let (first, first_ty) = first_names.entry(span).or_insert((name, ty));
        (*first_ty == ty).then_some(first.as_str())
    };
    let mut leaves = HashMap::new();
    let mut expressions: HashMap<(StyleCheck, u64), Vec<(Expr, bool)>> = HashMap::new();
    for node in Node::walk(&root.view) {
        #[cfg(test)]
        {
            work.nodes += 1;
        }
        let (Node::Element { attrs, .. } | Node::WithStyle { attrs, .. }) = node else {
            continue;
        };
        for a in attrs {
            let attr = a.name.as_str();
            let Some(&(name, rows, shorthand)) = candidates.get(&(a.span, attr)) else {
                continue;
            };
            if refused.contains(name) {
                continue;
            }
            let leaf = match &a.value {
                Expr::Number(n, _) => Some(StyleLeaf::Number(n.to_bits())),
                Expr::Str(s, _) => Some(StyleLeaf::String(s)),
                Expr::Bool(b, _) => Some(StyleLeaf::Bool(*b)),
                Expr::Ident(id, _) => Some(StyleLeaf::Ident(lifted(id).unwrap_or(id))),
                _ => None,
            };
            let key = StyleCheck {
                attr,
                written: a.written,
                rows,
                shorthand,
                site: (!types.shapes.site_independent(&a.value)).then_some(a.span),
            };
            let check = || {
                #[cfg(test)]
                {
                    work.style_checks += 1;
                }
                if shorthand {
                    return crate::values::scheme_colour(a, rows).is_err();
                }
                let ty = contract_types::infer(&a.value, &scope, &types.shapes)
                    .unwrap_or(contract_types::Ty::Unknown);
                crate::values::check_style_value(&cx, a, rows, &ty, &[], &scope, &types.shapes)
                    .is_err()
            };
            // An invalid value keeps every component that uses it inline for diagnostics.
            let fails = if let Some(leaf) = leaf {
                *leaves.entry((key, leaf)).or_insert_with(check)
            } else {
                let mut value = a.value.clone();
                value.visit_spans(&mut |span| *span = Span::default());
                if has_lifted {
                    normalize_lifted_idents(&mut value, &mut lifted);
                }
                let seen = expressions.entry((key, style_bucket(&value))).or_default();
                #[cfg(test)]
                {
                    work.style_probes += seen.len();
                }
                let cached = seen
                    .iter()
                    .find(|(other, _)| *other == value)
                    .map(|(_, fails)| *fails);
                let fails = cached.unwrap_or_else(check);
                if cached.is_none() {
                    seen.push((value, fails));
                }
                fails
            };
            if fails {
                refused.insert(name);
            }
        }
    }
    refused
}
