//! A control with no accessible name does not compile (LLP 1172.024 V11).
//!
//! A control is an element a person presses, edits or picks with: a `button`, a `link`, a
//! text field (`input` of a text type, `textarea`), a checkbox or switch, a radio button, a slider
//! (`range`), a date or time picker, a file picker, a `select` and each of its `option`s, and any
//! element with a written widget role. Its name
//! is the first of: a non-empty `aria-labelledby`; a non-empty `aria-label`; a wrapping `label`; and, for a
//! button, a link, an option and a role named from its content, that content: a text that is not the empty string, or
//! an image with a non-empty `alt`, anywhere inside it. Nothing else names it: a
//! `placeholder` is gone once the field holds text and is no `accessibilityLabel` on
//! UIKit, and a symbol's own name is the glyph's ("plus"), not what the control does, and
//! nothing on the web. This is WAI-ARIA's accessible name computation (accname 1.2 §4.3,
//! steps 2B, 2C and 2F; HTML-AAM's `alt` for an image) cut to what UIKit also carries as
//! a control's `accessibilityLabel`. A control hidden from assistive technology
//! (`aria-hidden`) needs none. A name the compiler cannot see is accepted: a text or label
//! bound to state (whether it is empty at run time is the walk's to read), and an
//! unexpanded slot. A call left unexpanded gives what its component does with the blank
//! texts and the children of that call. A drawn shape takes its activation from a named control around it.

use super::BOXES;
use crate::LowerError;
use contract_syntax::{Attr, Binds, Component, Expanded, Expr, File, Node, Span, TemplatePart};
use std::collections::{BTreeMap, BTreeSet};

/// Why a control has no name, one diagnostic id each, in the order a better name wins: a
/// control's name is `None` of these.
#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord)]
enum Unnamed {
    /// It shows only an image with no name: drawn, and read as nothing.
    Image,
    /// Nothing names it.
    Nothing,
}

/// WAI-ARIA 1.2's widget roles a person acts on (§5.3.2, without `progressbar` and
/// `tabpanel`, which take no input): a written one makes any element a control.
const WIDGETS: &[&str] = &[
    "button",
    "checkbox",
    "gridcell",
    "link",
    "menuitem",
    "menuitemcheckbox",
    "menuitemradio",
    "option",
    "radio",
    "row",
    "scrollbar",
    "searchbox",
    "slider",
    "spinbutton",
    "switch",
    "tab",
    "textbox",
    "treeitem",
];

/// The widget roles named from their content (WAI-ARIA 1.2 §5.2.8.4).
const FROM_CONTENT: &[&str] = &[
    "button",
    "checkbox",
    "gridcell",
    "link",
    "menuitem",
    "menuitemcheckbox",
    "menuitemradio",
    "option",
    "radio",
    "row",
    "switch",
    "tab",
    "treeitem",
];

/// The kind of control a `tag` element is, and whether its content names it; `None` for
/// one that is no control. A written widget role makes any element one.
pub(crate) fn kind(tag: &str, attrs: &[Attr]) -> Option<(&'static str, bool)> {
    classify(tag, attrs).ok()
}

fn classify<'a>(tag: &str, attrs: &'a [Attr]) -> Result<(&'static str, bool), Option<&'a str>> {
    Ok(match tag {
        "button" => ("button", true),
        "link" => ("link", true),
        "summary" => ("disclosure", true),
        "option" => ("picker row", true),
        "textarea" => ("text field", false),
        "select" => ("picker", false),
        // A hidden input is no control: nothing shows it or reads it.
        "input"
            if super::literal(attrs, "type").is_some_and(|t| t.eq_ignore_ascii_case("hidden")) =>
        {
            return Err(None)
        }
        "input" => match contract_syntax::input_control(tag, attrs) {
            None => ("text field", false),
            Some("checkbox") => ("checkbox or switch", false),
            Some("radio") => ("radio button", false),
            Some("range") if contract_syntax::stepper(attrs).is_some() => ("stepper", false),
            Some("range") => ("slider", false),
            Some("file") => ("file picker", false),
            Some(_) => ("date or time picker", false),
        },
        _ => return widget(attrs),
    })
}

// A row can be purely structural. A computed role on a pressed element
// can also clear the role in one state. Check every arm we can see.
fn widget(attrs: &[Attr]) -> Result<(&'static str, bool), Option<&str>> {
    let value = &attrs
        .iter()
        .rev()
        .find(|a| a.name == "role")
        .ok_or(None)?
        .value;
    let pressed = super::has(attrs, "press");
    let computed = !matches!(value, Expr::Str(..));
    if computed && !pressed {
        return Err(None);
    }
    let (mut kind, mut cleared) = (None, None);
    crate::roles::literals(value, &mut |text, _| -> Result<_, Option<&str>> {
        let (role, by_content) = match text {
            None => ("control", true),
            Some(text) => {
                let role = crate::roles::applied(text);
                if computed && (text.trim().is_empty() || role == Some("none")) {
                    cleared = Some(text);
                    return Ok(());
                }
                let role = role
                    .filter(|r| WIDGETS.contains(r) && (*r != "row" || pressed))
                    .ok_or(Some(text))?;
                (role, FROM_CONTENT.contains(&role))
            }
        };
        // One result that content cannot name asks for a written name.
        if kind.is_none_or(|(_, named)| named && !by_content) {
            kind = Some((role, by_content));
        }
        Ok(())
    })?;
    kind.ok_or(cleared)
}

fn hidden_mark(tag: &str, attrs: &[Attr]) -> bool {
    !matches!(tag, "input" | "svg")
        && !crate::svg::is_element(tag)
        && attrs
            .iter()
            .rev()
            .find(|a| a.name == "aria-hidden")
            .is_some_and(|a| {
                matches!(a.value, Expr::Bool(true, _))
                    || matches!(&a.value, Expr::Str(s, _) if s == "true")
            })
}

/// What a call left unexpanded decides about the names in the body of its component.
#[derive(Clone, Default, PartialEq, Eq, PartialOrd, Ord)]
struct Call<'a> {
    /// The inputs and derives that are blank.
    blank: BTreeSet<&'a str>,
    /// Why the children give no name; `None` also when they are not known.
    fill: Option<Unnamed>,
    /// Whether the call stands in a `label`.
    labelled: bool,
}

impl<'a> Call<'a> {
    /// The same call in a list below `node`, where `binds` can hold the name of an input.
    fn below(&self, node: &'a Node, binds: Binds<'_>) -> Self {
        let mut call = self.clone();
        call.blank.retain(|name| !binds.contains(name));
        if let Node::Let { name, value, .. } = node {
            call.blank
                .extend(self.blank(value).then_some(name.as_str()));
        }
        call.labelled |= matches!(node, Node::Element { tag, .. } if tag == "label");
        call
    }

    /// Whether a value is the empty string, or only white space, as written.
    fn blank(&self, value: &Expr) -> bool {
        self.blank_in(value, &mut Vec::new())
    }

    /// The same inside `lets`, the names bound around the value and whether each is blank.
    fn blank_in<'e>(&self, value: &'e Expr, lets: &mut Vec<(&'e str, bool)>) -> bool {
        match value {
            Expr::Str(v, _) => v.trim().is_empty(),
            Expr::Ident(name, _) => match lets.iter().rev().find(|(bound, _)| bound == name) {
                Some((_, blank)) => *blank,
                None => self.blank.contains(name.as_str()),
            },
            // The inliner gives an enum literal its type, and binds a derive that is read twice.
            Expr::Typed(value, ..) => self.blank_in(value, lets),
            Expr::Let {
                name, value, body, ..
            } => {
                let blank = self.blank_in(value, lets);
                lets.push((name, blank));
                let blank = self.blank_in(body, lets);
                lets.pop();
                blank
            }
            Expr::Template(parts, _) => parts.iter().all(|p| match p {
                TemplatePart::Text(t) => t.trim().is_empty(),
                TemplatePart::Expr(e) => self.blank_in(e, lets),
            }),
            _ => false,
        }
    }

    /// Whether the last written `name` is there and not blank.
    fn given(&self, attrs: &[Attr], name: &str) -> bool {
        (attrs.iter().rev().find(|a| a.name == name)).is_some_and(|a| !self.blank(&a.value))
    }

    /// Whether an element names itself.
    fn own(&self, attrs: &[Attr]) -> bool {
        self.given(attrs, "aria-labelledby") || self.given(attrs, "aria-label")
    }
}

fn hidden(attrs: &[Attr]) -> bool {
    let hidden = attrs.iter().rev().find(|a| a.name == "aria-hidden");
    hidden.is_some_and(|a| match &a.value {
        Expr::Bool(b, _) => *b,
        Expr::Str(v, _) => v != "false",
        _ => true,
    })
}

struct Names<'a> {
    expanded: &'a Expanded,
    components: BTreeMap<&'a str, &'a Component>,
    /// The components that draw their children.
    drawing: BTreeSet<&'a str>,
    /// What a call gives as content.
    contents: BTreeMap<(&'a str, Call<'a>), Option<Unnamed>>,
    /// What the children of a call give as content, by the first of them.
    fills: BTreeMap<(*const Node, Call<'a>), Option<Unnamed>>,
    walked: BTreeSet<(&'a str, Call<'a>)>,
    seen: BTreeSet<Span>,
    out: Vec<LowerError>,
    #[cfg(test)]
    visits: usize,
}

/// The refusals of V11 over the expanded root and the calls left in it, once for each place an
/// element is written, whichever use of it draws it so: a control with no name
/// (`lower-control-unnamed`), one that shows only an image with no name
/// (`lower-control-image-unnamed`), and `press` on an element that is no control
/// (`lower-press-not-control`). Each names the edit.
pub(crate) fn refusals(file: &File, expanded: &Expanded) -> Vec<LowerError> {
    Names::read(file, expanded).out
}

impl<'a> Names<'a> {
    fn read(file: &'a File, expanded: &'a Expanded) -> Self {
        let mut names = Names {
            expanded,
            components: BTreeMap::new(),
            drawing: BTreeSet::new(),
            contents: BTreeMap::new(),
            fills: BTreeMap::new(),
            walked: BTreeSet::new(),
            seen: BTreeSet::new(),
            out: Vec::new(),
            #[cfg(test)]
            visits: 0,
        };
        if !expanded.unexpanded.is_empty() {
            names.drawing = file.child_renderers();
            // The first component of a name is the one that a call means.
            let components = file.components.iter().rev();
            names.components = components.map(|c| (c.name.as_str(), c)).collect();
        }
        names.walk(&expanded.root.view, &Call::default());
        names
    }

    fn walk(&mut self, nodes: &'a [Node], at: &Call<'a>) {
        for node in nodes {
            if let Node::Element {
                tag,
                positional,
                attrs,
                children,
                span,
                ..
            } = node
            {
                let refused = match classify(tag, attrs) {
                    Ok(_) if at.labelled && crate::controls::labelable(tag) => None,
                    Ok(control) => self.unnamed(control, positional, attrs, children, at),
                    Err(_) if !super::has(attrs, "press") || hidden_mark(tag, attrs) => None,
                    Err(None) => Some((
                        "lower-press-not-control",
                        format!(
                            "`press` on a `{tag}`, which is no control: a screen reader is not told it can be pressed. Make it a `button` holding this content, with text inside it or an `aria-label` for its name"
                        ),
                    )),
                    Err(Some(role)) => Some(("lower-press-not-control", format!(
                        "`press` on a `{tag}` can have `role=\"{role}\"`, which is no widget. Give it a widget role such as `option`, or use a `button`"
                    ))),
                };
                if let Some((id, message)) = refused.filter(|_| self.seen.insert(*span)) {
                    self.out.push(LowerError {
                        id,
                        message,
                        span: *span,
                    });
                }
            }
            if let Some((c, call, fill)) = self.call(node, at) {
                if self.walked.insert((&c.name, call.clone())) {
                    self.walk(&c.view, &call);
                }
                if self.drawing.contains(c.name.as_str()) {
                    self.walk(fill, at);
                }
                continue;
            }
            for (list, binds) in node.scoped_child_lists() {
                self.walk(list, &at.below(node, binds));
            }
        }
    }

    /// The component that `node` calls, what the call decides there and the children it passes.
    /// The type pass keeps only calls of components without a computed attribute, a role or a
    /// default, so their bodies read here as they do expanded.
    fn call(
        &mut self,
        node: &'a Node,
        at: &Call<'a>,
    ) -> Option<(&'a Component, Call<'a>, &'a [Node])> {
        let Node::Use {
            name,
            args,
            children,
            ..
        } = node
        else {
            return None;
        };
        let c = *self.components.get(name.as_str())?;
        // The children of one call can end in a copy of the body.
        let fill = match children.split_last() {
            Some((Node::Element { instance, .. }, fill))
                if self.expanded.bodies.contains(instance) =>
            {
                fill
            }
            _ => children,
        };
        let blank = args.iter().filter(|a| at.blank(&a.value));
        let mut call = Call {
            blank: blank.map(|a| a.name.as_str()).collect(),
            fill: self.fill(fill, at),
            labelled: at.labelled,
        };
        // A derive can read a later one.
        loop {
            let known = call.blank.len();
            let blank: Vec<_> = (c.derives.iter().filter(|d| call.blank(&d.expr)))
                .map(|d| d.name.as_str())
                .collect();
            call.blank.extend(blank);
            if call.blank.len() == known {
                return Some((c, call, fill));
            }
        }
    }

    /// What the children of a call give as content, read once however deep the calls nest.
    fn fill(&mut self, nodes: &'a [Node], at: &Call<'a>) -> Option<Unnamed> {
        let Some(first) = nodes.first() else {
            return Some(Unnamed::Nothing);
        };
        let key = (std::ptr::from_ref(first), at.clone());
        if let Some(known) = self.fills.get(&key) {
            return *known;
        }
        let gives = self.content(nodes, false, at);
        self.fills.insert(key, gives);
        gives
    }

    /// Why `nodes` give no name as content, or `None` when one of them does. An `if`, `for` or
    /// `match` gives what its best arm does; a slot and an element this walk does not know are
    /// given the benefit of the doubt.
    fn content(&mut self, nodes: &'a [Node], in_svg: bool, at: &Call<'a>) -> Option<Unnamed> {
        (nodes.iter().map(|node| self.gives(node, in_svg, at)))
            .min()
            .unwrap_or(Some(Unnamed::Nothing))
    }

    fn gives(&mut self, node: &'a Node, in_svg: bool, at: &Call<'a>) -> Option<Unnamed> {
        #[cfg(test)]
        {
            self.visits += 1;
        }
        match node {
            Node::Element {
                tag,
                positional,
                attrs,
                children,
                ..
            } => match tag.as_str() {
                _ if at.own(attrs) => None,
                "text" | "p" | "strong" | "em" | "tspan" => match positional.first() {
                    Some(v) => at.blank(v).then_some(Unnamed::Nothing),
                    None => self.content(children, in_svg, at),
                },
                "image" => (!at.given(attrs, "alt")).then_some(Unnamed::Image),
                // An `svg`'s shapes are drawn and read as nothing; its `text` is words.
                "svg" => self.content(children, true, at).min(Some(Unnamed::Image)),
                "blockquote" | "ul" | "ol" | "li" => self.content(children, in_svg, at),
                t if BOXES.contains(&t) || in_svg => self.content(children, in_svg, at),
                _ => None,
            },
            Node::Use { .. } => {
                let (c, call, _) = self.call(node, at)?;
                let key = (c.name.as_str(), call);
                if let Some(known) = self.contents.get(&key) {
                    return *known;
                }
                let gives = self.content(&c.view, in_svg, &key.1);
                self.contents.insert(key, gives);
                gives
            }
            Node::Children { .. } => at.fill,
            node => (node.scoped_child_lists())
                .map(|(list, binds)| self.content(list, in_svg, &at.below(node, binds)))
                .min()
                .unwrap_or(Some(Unnamed::Nothing)),
        }
    }

    /// The refusal for a `tag` element that is a control with no name.
    fn unnamed(
        &mut self,
        kind: (&'static str, bool),
        positional: &[Expr],
        attrs: &[Attr],
        children: &'a [Node],
        at: &Call<'a>,
    ) -> Option<(&'static str, String)> {
        let (kind, from_content) = kind;
        // The host names a button that has a system role.
        if hidden(attrs) || at.own(attrs) || super::has(attrs, crate::menus::BUTTON_ROLE) {
            return None;
        }
        let why = match positional.first() {
            _ if !from_content => Unnamed::Nothing,
            Some(v) if !at.blank(v) => return None,
            _ => self.content(children, false, at)?,
        };
        Some(match why {
        Unnamed::Image => ("lower-control-image-unnamed", format!(
            "this {kind} shows only an image with no name: the web reads it as just \"{kind}\", and VoiceOver by the symbol's own name, not what it does. Name it: `aria-label=\"Add\"` on it, beside its `image`"
        )),
        Unnamed::Nothing if from_content => ("lower-control-unnamed", format!(
            "this {kind} has no name: it holds no text and writes no `aria-label`, so it is blank to a person and just \"{kind}\" to VoiceOver. Give it text (a `text \"Save\"` inside it), or `aria-label=\"Save\"`"
        )),
        Unnamed::Nothing => ("lower-control-unnamed", format!(
            "this {kind} has no name: nothing labels it{}, so VoiceOver reads just \"{kind}\" and a person on a screen reader cannot tell what it sets. Give it `aria-label=\"…\"` saying what it sets (`aria-label=\"Email\"`), or `aria-labelledby` with the `id` of the `text` that labels it",
            if at.given(attrs, "placeholder") { " (a `placeholder` is no name: it is gone once the field holds text, and VoiceOver does not read it as the label)" } else { "" },
        )),
    })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn visits(depth: usize) -> usize {
        let mut source = String::from("component App\n  view\n    column\n");
        for level in 0..depth {
            source += &format!("{}Twice()\n", "  ".repeat(level + 3));
        }
        source += &format!("{}text \"x\"\n", "  ".repeat(depth + 3));
        source += "component Twice()\n  slot\n  view\n    column\n      children\n      children\n";
        let file = contract_syntax::parse(&source).unwrap();
        let checked = contract_types::check(&file, crate::is_module_tag).unwrap();
        assert!(!checked.expanded.unexpanded.is_empty());
        let names = Names::read(&file, &checked.expanded);
        assert!(names.out.is_empty());
        names.visits
    }

    #[test]
    fn the_children_of_nested_calls_are_read_once() {
        let (half, full) = (visits(12), visits(24));
        assert!(full <= 2 * half, "{half} visits, then {full}");
    }
}
