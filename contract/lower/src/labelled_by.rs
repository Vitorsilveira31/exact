//! Bind row titles when compiling a scene. HTML resolves the original ID list in the browser.
use crate::a11y_merge::{
    a11y_visibility, as_string_expr, join_two, mark_aria_hidden, A11yVisibility,
};
use contract_syntax::{Attr, BinOp, Expanded, Expr, File, Node, Span, VisitSpans};
use std::borrow::Cow;
use std::collections::{BTreeMap, BTreeSet};

/// Whether a control in the view takes its name from other elements.
pub(crate) fn has_reference(nodes: &[Node]) -> bool {
    Node::walk(nodes).any(|node| {
        matches!(node, Node::Element { attrs, .. } if attr(attrs, "aria-labelledby").is_some())
    })
}

impl crate::Lowerer<'_> {
    pub(super) fn scene_view<'n>(&self, nodes: &'n [Node]) -> Cow<'n, [Node]> {
        if self.cx.native_scene && has_reference(nodes) {
            let mut view = nodes.to_vec();
            bind(&mut view, 0, &Place::new(), None);
            Cow::Owned(view)
        } else {
            Cow::Borrowed(nodes)
        }
    }

    /// The components with a call that stands between a title and its control. A body and the
    /// children of a call are lowered apart, so neither can name a control in the other.
    pub(crate) fn labelled_apart(
        &self,
        kept: &BTreeSet<&str>,
        full: &Expanded,
    ) -> BTreeSet<String> {
        if kept.is_empty() || !self.cx.native_scene || !has_reference(&full.root.view) {
            return BTreeSet::new();
        }
        Calls::read(kept, full).apart
    }
}

/// Whether the title of a control can be in a body that the type pass left unexpanded. Its
/// control cannot: a component with an `aria-` attribute is always expanded.
pub(crate) fn is_hidden(file: &File, full: &Expanded) -> bool {
    full.unexpanded.iter().any(|name| writes_id(file, name))
        && has_reference(&full.root.view)
        && Calls::read(&BTreeSet::new(), full).missing
}

/// Whether the component or one that it calls writes an `id`.
fn writes_id(file: &File, name: &str) -> bool {
    let mut called = vec![name];
    let mut next = 0;
    while let Some(name) = called.get(next) {
        next += 1;
        let c = file.components.iter().find(|c| c.name == *name);
        for node in Node::walk(c.map_or(&[], |c| &c.view)) {
            match node {
                Node::Element { attrs, .. } if attr(attrs, "id").is_some() => return true,
                Node::Use { name, .. } if !called.contains(&name.as_str()) => called.push(name),
                _ => {}
            }
        }
    }
    false
}

/// The calls around an element that stay calls, outermost first: the component, which call of
/// it, and whether the element is one of its children.
type Place = Vec<(String, u32, bool)>;

/// What `bind` needs to find such calls in the expanded page.
struct Calls<'a> {
    kept: &'a BTreeSet<&'a str>,
    full: &'a Expanded,
    apart: BTreeSet<String>,
    /// Whether a control has a reference to an ID that is not beside it.
    missing: bool,
    /// How many calls that the type pass left unexpanded were read.
    unexpanded: u32,
}

impl<'a> Calls<'a> {
    fn read(kept: &'a BTreeSet<&'a str>, full: &'a Expanded) -> Self {
        let mut calls = Calls {
            kept,
            full,
            apart: BTreeSet::new(),
            missing: false,
            unexpanded: 0,
        };
        let mut view = full.root.view.clone();
        bind(&mut view, 0, &Place::new(), Some(&mut calls));
        calls
    }

    /// The place of an element of the instance `to` in one of the instance `from` at `place`.
    fn place(&self, place: &Place, from: u32, to: u32) -> Place {
        let mut place = place.clone();
        if from != to {
            let instance = |at: u32| &self.full.instances[at as usize];
            let up = |at| std::iter::successors(Some(at), |&at| instance(at).parent);
            let (left, entered): (Vec<_>, Vec<_>) = (up(from).collect(), up(to).collect());
            let out = left.iter().filter(|at| !entered.contains(at));
            let into = entered.iter().rev().filter(|at| !left.contains(at));
            let steps = out.map(|&at| (at, true)).chain(into.map(|&at| (at, false)));
            place.extend(steps.filter_map(|(at, child)| {
                let name = &instance(at).component;
                (self.kept.contains(name.as_str())).then(|| (name.clone(), at, child))
            }));
        }
        place
    }

    /// Expand each call around only one of the two elements.
    fn join(&mut self, title: &Place, control: &Place) {
        let common = title
            .iter()
            .zip(control)
            .take_while(|(a, b)| a == b)
            .count();
        let apart = title[common..].iter().chain(&control[common..]);
        self.apart.extend(apart.map(|(name, ..)| name.clone()));
    }
}

fn attr<'a>(attrs: &'a [Attr], name: &str) -> Option<&'a Expr> {
    attrs
        .iter()
        .rev()
        .find(|a| a.name == name)
        .map(|a| &a.value)
}

/// The value of an attribute without the type of the prop that it came through.
fn untyped(mut e: &Expr) -> &Expr {
    while let Expr::Typed(value, ..) = e {
        e = value;
    }
    e
}

/// An ID as written. A computed one is known by its expression.
fn id_of(e: &Expr) -> String {
    match untyped(e) {
        Expr::Str(id, _) => id.clone(),
        e => {
            let mut e = e.clone();
            e.visit_spans(&mut |span| *span = Span::default());
            format!("{e:?}")
        }
    }
}

#[derive(Default)]
struct Found<'a> {
    /// The text of each element with an ID, or `None` if it has no single one, and its place.
    titles: BTreeMap<String, Option<(Expr, Place)>>,
    /// The attributes of each control with a reference, whether a `label` is around it, and
    /// its place.
    controls: Vec<(&'a mut Vec<Attr>, bool, Place)>,
}

// A branch or repeated row has its own locals and copies of the IDs. Collect
// before binding so forward references work and a chain never follows a second ID.
// With `calls`, the nodes are those of the expanded page, `place` and `inside` say where
// they stand, and the calls between a title and its control are noted.
fn bind(nodes: &mut [Node], inside: u32, place: &Place, mut calls: Option<&mut Calls>) {
    fn collect<'a>(
        nodes: &'a mut [Node],
        found: &mut Found<'a>,
        in_label: bool,
        inside: u32,
        place: &Place,
        mut calls: Option<&mut Calls>,
    ) {
        for node in nodes {
            let (tag, attrs, positional, children, instance) = match node {
                Node::Element {
                    tag,
                    attrs,
                    positional,
                    children,
                    instance,
                    ..
                } => (tag, attrs, positional, children, *instance),
                Node::Use { name, children, .. } => {
                    let Some(known) = calls.as_deref_mut() else {
                        bind(children, inside, place, None);
                        continue;
                    };
                    let mut place = place.clone();
                    if known.kept.contains(name.as_str()) {
                        known.unexpanded += 1;
                        place.push((name.clone(), u32::MAX - known.unexpanded, true));
                    }
                    collect(children, found, in_label, inside, &place, Some(known));
                    continue;
                }
                _ => {
                    for body in node.child_lists_mut() {
                        bind(body, inside, place, calls.as_deref_mut());
                    }
                    continue;
                }
            };
            let place = match &calls {
                Some(calls) => calls.place(place, inside, instance),
                None => Place::new(),
            };
            let inside = instance;
            let kind = crate::warnings::names::kind(tag, attrs);
            if let Some(id) = attr(attrs, "id").map(id_of) {
                let text = if kind.is_none()
                    && children.is_empty()
                    && crate::tags::tag(tag).and_then(|t| t.positional)
                        == Some(exact_kernel_style::PropId::Text)
                {
                    positional.first().map(|e| {
                        let content = flat(e);
                        match attr(attrs, "aria-label") {
                            Some(label) => fallback(flat(label), content),
                            None => content,
                        }
                    })
                } else {
                    None
                };
                found
                    .titles
                    .entry(id)
                    .and_modify(|t| *t = None)
                    .or_insert(text.map(|text| (text, place.clone())));
            }
            if kind.is_some() && attr(attrs, "aria-labelledby").is_some() {
                found.controls.push((attrs, in_label, place.clone()));
            }
            let in_label = in_label || tag == "label";
            let calls = calls.as_deref_mut();
            collect(children, found, in_label, inside, &place, calls);
        }
    }
    let mut found = Found::default();
    collect(
        nodes,
        &mut found,
        false,
        inside,
        place,
        calls.as_deref_mut(),
    );
    for (attrs, in_label, place) in found.controls {
        let Some(reference) = attr(attrs, "aria-labelledby") else {
            continue;
        };
        let span = reference.span();
        let ids: Vec<_> = match untyped(reference) {
            Expr::Str(ids, _) => ids.split_ascii_whitespace().map(str::to_owned).collect(),
            _ => vec![id_of(reference)],
        };
        if let Some(calls) = &mut calls {
            calls.missing |= ids.iter().any(|id| !found.titles.contains_key(id));
        }
        let titles = ids.iter().map(|id| found.titles.get(id)?.clone());
        let Some(titles) = titles.collect::<Option<Vec<_>>>() else {
            continue;
        };
        if let Some(calls) = &mut calls {
            titles
                .iter()
                .for_each(|(_, title)| calls.join(title, &place));
        }
        let texts = titles.into_iter().map(|(text, _)| text);
        let Some(value) = texts.reduce(|a, b| join_two(a, b, " ", span)) else {
            continue;
        };
        if matches!(&value, Expr::Str(s, _) if s.is_empty()) {
            continue;
        }
        // Keep an empty reference until the wrapping label can supply its title.
        // Elsewhere an absent string lets the scene read the current caption.
        if let Some(label) = attrs.iter_mut().rev().find(|a| a.name == "aria-label") {
            label.value = fallback(value, label.value.clone());
        } else {
            attrs.push(Attr {
                name: "aria-label".into(),
                value: if in_label {
                    value
                } else {
                    fallback(value, Expr::None(span))
                },
                span,
                written: false,
            });
        }
    }
}

fn fallback(value: Expr, other: Expr) -> Expr {
    if let Expr::Str(ref s, _) = value {
        return if s.is_empty() { other } else { value };
    }
    let span = value.span();
    let name = "$title".to_string();
    let title = Expr::Ident(name.clone(), span);
    let empty = Expr::Binary(
        BinOp::Eq,
        Box::new(title.clone()),
        Box::new(Expr::Str(String::new(), span)),
        span,
    );
    Expr::Let {
        name,
        value: Box::new(value),
        body: Box::new(Expr::Ternary(
            Box::new(empty),
            Box::new(other),
            Box::new(title),
            span,
        )),
        span,
    }
}

fn flat(e: &Expr) -> Expr {
    let span = e.span();
    match e {
        Expr::Str(s, _) => Expr::Str(
            s.split_ascii_whitespace().collect::<Vec<_>>().join(" "),
            span,
        ),
        Expr::Ternary(test, a, b, _) => {
            Expr::Ternary(test.clone(), Box::new(flat(a)), Box::new(flat(b)), span)
        }
        _ => words(as_string_expr(e, span), span),
    }
}

fn words(mut text: Expr, span: Span) -> Expr {
    let string = |s: &str| Expr::Str(s.to_owned(), span);
    for space in ["\t", "\r", "\n", "\x0c"] {
        text = Expr::Call(
            "replaceAll".into(),
            vec![text, string(space), string(" ")],
            span,
        );
    }
    let list = Expr::Call("split".into(), vec![text, string(" ")], span);
    let word = "$word".to_string();
    let nonempty = Expr::Arrow {
        params: vec![word.clone()],
        body: Box::new(Expr::Binary(
            BinOp::Ne,
            Box::new(Expr::Ident(word, span)),
            Box::new(string("")),
            span,
        )),
        span,
    };
    let filtered = Expr::Call("filter".into(), vec![list, nonempty], span);
    Expr::Call("join".into(), vec![filtered, string(" ")], span)
}

const REMEDY: &str = "Give each setting a separate `label` containing its title and one control. Put links and buttons outside it.";

// Walk only the title and static containers. A select's choices never name it.
fn collect_label<'a>(
    nodes: &'a mut [Node],
    title: &mut Option<Expr>,
    control: &mut Option<&'a mut Vec<Attr>>,
    cx: &crate::cx::LowerCx,
) -> Result<(), crate::LowerError> {
    use crate::warnings::names::kind;
    for node in nodes {
        let Node::Element {
            tag,
            attrs,
            positional,
            children,
            span,
            ..
        } = node
        else {
            return crate::err("lower-attr-tag", REMEDY, node.span());
        };
        let span = *span;
        if crate::controls::labelable(tag) && kind(tag, attrs).is_some() {
            if control.is_some() {
                return crate::err(
                    "lower-attr-tag",
                    format!("Multiple controls in one label. {REMEDY}"),
                    span,
                );
            }
            if let Some(name) = contract_syntax::input_control(tag, attrs)
                .filter(|name| cx.android_target && !matches!(*name, "checkbox" | "range"))
            {
                return crate::err("lower-attr-tag", format!("Android cannot present a labeled `{name}` control. Use named buttons for the choices."), span);
            }
            *control = Some(attrs);
            continue;
        }
        if tag == "label"
            || kind(tag, attrs).is_some()
            || attrs
                .iter()
                .any(|a| matches!(a.name.as_str(), "press" | "href"))
        {
            return crate::err(
                "lower-attr-tag",
                format!("A label cannot contain `{tag}` here. {REMEDY}"),
                span,
            );
        }
        let visibility = a11y_visibility(attrs);
        let mut own = None;
        if tag == "text" && !matches!(visibility, A11yVisibility::Hidden) {
            own = positional.first().map(flat);
            if cx.native_scene {
                mark_aria_hidden(attrs, children, span);
            }
        }
        collect_label(children, &mut own, control, cx)?;
        let own = match (own, visibility) {
            (None, _) | (_, A11yVisibility::Hidden) => continue,
            (Some(text), A11yVisibility::Visible) => text,
            (Some(text), A11yVisibility::Conditional(shown)) => Expr::Ternary(
                Box::new(shown),
                Box::new(text),
                Box::new(Expr::Str(String::new(), span)),
                span,
            ),
        };
        *title = Some(match title.take() {
            Some(first) => join_two(first, own, " ", span),
            None => own,
        });
    }
    Ok(())
}

impl crate::Lowerer<'_> {
    pub(super) fn control_children(
        &self,
        tag: &str,
        control: Option<&str>,
        children: &[Node],
        span: Span,
    ) -> Result<Option<Vec<Node>>, crate::LowerError> {
        if tag != "label" {
            return Ok((control == Some("button"))
                .then(|| crate::grouped::unsheet(children))
                .flatten());
        }
        let mut children = children.to_vec();
        let (mut title, mut input) = (None, None);
        collect_label(&mut children, &mut title, &mut input, &self.cx)?;
        let (Some(title), Some(attrs)) = (title, input) else {
            return crate::err("lower-attr-tag", REMEDY, span);
        };
        if matches!(&title, Expr::Str(s, _) if s.is_empty()) {
            return crate::err(
                "lower-control-unnamed",
                "Give the `label` a nonempty text title.",
                span,
            );
        }
        if self.cx.native_scene {
            if let Some(label) = attrs.iter_mut().rev().find(|a| a.name == "aria-label") {
                label.value = fallback(flat(&label.value), title);
            } else {
                attrs.push(Attr {
                    name: "aria-label".into(),
                    value: title,
                    span,
                    written: false,
                });
            }
        }
        Ok(Some(children))
    }
}
