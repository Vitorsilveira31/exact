//! Buttons native by default, with one static admission rule (LLP 1104 D1, D2).
//! Reuse the explicit native check; a default refusal becomes a bare box.

use crate::{err, ButtonSite, LowerError, Lowerer};
use contract_syntax::{Attr, Expr, Node, Span};
use contract_types::{Scope, Ty};
use exact_kernel_style::StyleId;
use exact_plan::{asm::Asm, Code, Opcode, Value};
use std::collections::{BTreeMap, BTreeSet};

use crate::controls::literals;
use crate::tags::rows;

/// Rows that place, size or show a native button without changing its face.
/// `display` is here because admission (`check_native_button`) takes only the
/// button's own `flex` or `none`.
fn preserves_face(id: StyleId) -> bool {
    use StyleId::*;
    matches!(
        id,
        Display
            | Opacity
            | PressHaptic
            | Width
            | Height
            | MinWidth
            | MinHeight
            | MaxWidth
            | MaxHeight
            | MarginTop
            | MarginRight
            | MarginBottom
            | MarginLeft
            | MarginInlineStart
            | MarginInlineEnd
            | AlignSelf
            | FlexGrow
            | FlexShrink
            | FlexBasis
            | PositionType
            | Top
            | Right
            | Bottom
            | Left
            | InsetInlineStart
            | InsetInlineEnd
            | AspectRatio
            | ZIndex
            | GridColumn
            | GridRow
    )
}

/// The control's tint, which the platform applies to its own button (LLP 1104
/// D3's table: `tintColor`), so it preserves no authored appearance.
fn tint(id: StyleId) -> bool {
    id == StyleId::AccentColor
}

/// Each button that leaves its look to the compiler.
pub(crate) fn undecided(view: &[Node]) -> impl Iterator<Item = &Node> {
    Node::walk(view).filter(|n| undecided_button(n))
}

fn undecided_button(node: &Node) -> bool {
    let decided = |a: &Attr| a.name == "appearance";
    matches!(node, Node::Element { tag, attrs, .. } if tag == "button" && !attrs.iter().any(decided))
}

impl Lowerer<'_> {
    /// The shared components that a page can expand instead.
    pub(crate) fn expandable<'a>(
        &self,
        prepared: &'a crate::components::Prepared,
        full: &contract_syntax::Expanded,
    ) -> BTreeSet<&'a str> {
        // Such a page has nothing smaller to fall back to.
        let keyed = self.file.vnext().is_some_and(|v| v.keep_keyed_calls);
        let shared = prepared.defs.keys().map(|(name, _)| name.as_str());
        shared
            .filter(|name| !full.too_large && !keyed && !full.task_frames.contains_key(*name))
            .collect()
    }

    /// Those that hold a button whose look one of their calls changes. A text
    /// or a label that is blank there, or an arm that it settles, can decide between the
    /// platform's button and a box, and a shared body draws one of them. Those that change only
    /// because a call is inside a `canvas` come second, whether or not they are in `kept`.
    pub(crate) fn drawn_apart(
        &mut self,
        prepared: &crate::components::Prepared,
        full: &contract_syntax::Expanded,
        kept: &BTreeSet<&str>,
    ) -> (BTreeSet<String>, BTreeSet<String>) {
        let shares = |c: &str| prepared.defs.keys().any(|(name, _)| name == c);
        let mut shared: BTreeMap<Span, Vec<(&str, Option<bool>)>> = BTreeMap::new();
        for c in &prepared.called {
            if shares(&c.name) {
                for button in undecided(&c.view) {
                    let (span, look, _) = self.look(button, false);
                    shared.entry(span).or_default().push((&c.name, look));
                }
            }
        }
        let (mut apart, mut in_canvas) = (BTreeSet::new(), BTreeSet::new());
        if shared.is_empty() {
            return (apart, in_canvas);
        }
        let mut pending: Vec<_> = full.root.view.iter().map(|n| (n, false)).collect();
        while let Some((node, canvas)) = pending.pop() {
            let inner = canvas || matches!(node, Node::Element { tag, .. } if tag == "canvas");
            let children = node.child_lists().into_iter().flatten();
            pending.extend(children.map(|n| (n, inner)));
            let bodies = shared.get(&node.span()).filter(|_| undecided_button(node));
            for &(name, drawn) in bodies.into_iter().flatten() {
                let (_, look, instance) = self.look(node, false);
                let caller = |&at: &u32| full.instances[at as usize].parent;
                let mut within = std::iter::successors(Some(instance), caller);
                if !within.any(|at| full.instances[at as usize].component == name) {
                    continue;
                }
                if look != drawn && kept.contains(name) {
                    apart.insert(name.to_owned());
                } else if canvas && self.look(node, true).1 != drawn {
                    // A shared caller would hold the call that has to expand.
                    let callers = std::iter::successors(Some(instance), caller)
                        .map(|at| &full.instances[at as usize].component)
                        .filter(|c| shares(c) && !self.cx.in_canvas.contains(*c));
                    in_canvas.extend(callers.cloned());
                }
            }
        }
        (apart, in_canvas)
    }

    /// Where a button is written, whether it is the platform's there or in a `canvas` (`None`
    /// if it is refused), and its instance.
    fn look(&mut self, button: &Node, canvas: bool) -> (Span, Option<bool>, u32) {
        let Node::Element {
            tag,
            attrs,
            children,
            span,
            instance,
            ..
        } = button
        else {
            unreachable!("`undecided` gives elements")
        };
        let omitted = self.without_inherited(attrs);
        let own = omitted.as_deref().unwrap_or(attrs);
        let site = self.class_rows(own).and_then(|class| {
            let class = class.map(|(_, rows)| rows).unwrap_or_default();
            let context = canvas.then_some("a `canvas`");
            self.button_appearance(tag, &class, own, children, context, *span)
        });
        (*span, site.ok().flatten().map(|b| b.native), *instance)
    }

    /// Decide from authored class-then-own rows, before any grouped-list UA
    /// sheet. A sheet is not author CSS and cannot disable native appearance.
    pub(crate) fn button_appearance(
        &mut self,
        tag: &str,
        class: &[Attr],
        own: &[Attr],
        children: &[Node],
        context: Option<&str>,
        span: Span,
    ) -> Result<Option<ButtonSite>, LowerError> {
        if tag != "button" {
            return Ok(None);
        }
        let attrs: Vec<_> = class.iter().chain(own).cloned().collect();
        let explicit = match attrs.iter().rev().find(|a| a.name == "appearance") {
            None => None,
            Some(a) => match &a.value {
                Expr::Str(v, _) if v == "auto" || v == "none" => Some(v.as_str()),
                _ => return err("lower-appearance", "a `button`'s `appearance` is a literal: `\"auto\"` (the platform's own button) or `\"none\"` (the bare box). To switch between them, write `if` with two buttons", a.span),
            },
        };
        if explicit == Some("none") {
            return Ok(Some(ButtonSite {
                native: false,
                bare_reason: None,
                migrate: false,
            }));
        }
        let face = crate::grouped::unsheet(children);
        let children = face.as_deref().unwrap_or(children);
        let timed = crate::motion::attrs(&attrs, crate::theme::motion_tokens(&self.cx));
        let timed = timed.as_deref().unwrap_or(&attrs);
        let composed = self.compose_animation(timed)?;
        let checked = composed.as_deref().unwrap_or(timed);
        let disabled = attrs.iter().find_map(|a| {
            rows(a)
                .into_iter()
                .find(|id| crate::fields::disables(*id))
                .map(|id| {
                    let longhand = crate::vocab::style_longhand(id)
                        .expect("a disabling row has a CSS longhand")
                        .to_string();
                    // The reason names the longhand; the edit, what the author wrote.
                    (longhand, a.name.clone())
                })
        });
        if explicit == Some("auto") {
            self.check_native_button(checked, children, span)?;
            return Ok(Some(ButtonSite {
                native: true,
                bare_reason: None,
                migrate: false,
            }));
        }
        let bare = if let Some(context) = context {
            Some((Bare::Place, context.to_owned()))
        } else if let Some((longhand, written)) = disabled {
            Some((Bare::Drops(written), longhand))
        } else {
            self.check_native_button(checked, children, span)
                .err()
                .map(|e| {
                    let kind = match e.id {
                        "lower-button-content" | "lower-button-style-attr" => Bare::Face,
                        "lower-button-style" => Bare::Style,
                        _ => Bare::Place,
                    };
                    (kind, e.message)
                })
        };
        if let Some((kind, reason)) = &bare {
            if let Some(style) = attrs.iter().find(|a| a.name == "buttonStyle") {
                return err(
                    "lower-button-style",
                    button_style_edit(kind, reason),
                    style.span,
                );
            }
            let titles = attrs.iter().find(|a| a.name == "-exact-sizing-titles");
            if let (Bare::Face, Some(titles)) = (kind, titles) {
                return err("lower-button-style-attr", reason.clone(), titles.span);
            }
        }
        let bare_reason = bare.map(|(_, reason)| reason);
        let native = bare_reason.is_none();
        let migrate = native
            && self.sites.is_some()
            && (attrs
                .iter()
                .any(|a| rows(a).iter().any(|id| !preserves_face(*id) && !tint(*id)))
                || self.styled_button_face(children)?);
        Ok(Some(ButtonSite {
            native,
            bare_reason,
            migrate,
        }))
    }

    fn styled_button_face(&self, nodes: &[Node]) -> Result<bool, LowerError> {
        for node in nodes {
            let styled = match node {
                // A tab's badge is the author's own box, drawn as written.
                node if crate::controls::is_badge(node) => false,
                Node::Element { attrs, .. } => {
                    let omitted = self.without_inherited(attrs);
                    let attrs = omitted.as_deref().unwrap_or(attrs);
                    let class = self
                        .class_rows(attrs)?
                        .map(|(_, rows)| rows)
                        .unwrap_or_default();
                    class.iter().chain(attrs).any(|a| !rows(a).is_empty())
                }
                Node::When {
                    then, otherwise, ..
                } => self.styled_button_face(then)? || self.styled_button_face(otherwise)?,
                Node::Match { some, none, .. } => {
                    self.styled_button_face(&some.1)? || self.styled_button_face(none)?
                }
                Node::MatchArms { arms, .. } => {
                    let mut hit = false;
                    for arm in arms {
                        if self.styled_button_face(&arm.body)? {
                            hit = true;
                            break;
                        }
                    }
                    hit
                }
                Node::Let { body, .. } | Node::WithStyle { body, .. } => {
                    self.styled_button_face(body)?
                }
                _ => false,
            };
            if styled {
                return Ok(true);
            }
        }
        Ok(false)
    }
}

impl Lowerer<'_> {
    /// `-exact-sizing-titles`, the titles the native button around this caption can show. The
    /// caption carries them, one to a line, as the width candidates a live time also has, so each
    /// is measured as it is. A caption in a branch reads them from there. A blank first title says
    /// that the button's size and titles are not all written out, so captured metrics may cover
    /// only some of its states.
    pub(crate) fn sizing_titles(
        &mut self,
        scope: &Scope,
        mut locals: u16,
    ) -> Result<Option<Code>, LowerError> {
        let Some((a, known)) = self.sizing_titles.clone() else {
            return Ok(None);
        };
        if let Expr::List(titles, _) = &a.value {
            let literal: Vec<_> = titles.iter().map(crate::values::constant_text).collect();
            if literal.iter().flatten().any(|t| t.contains(['\n', '\r'])) {
                return err(
                    "lower-attr-type",
                    "each title in `-exact-sizing-titles` is one line",
                    a.span,
                );
            }
            if let Some(mut titles) = literal.into_iter().collect::<Option<Vec<_>>>() {
                titles.retain(|title| !title.trim().is_empty());
                if titles.is_empty() {
                    return Ok(None);
                }
                if !known {
                    titles.insert(0, String::new());
                }
                return Ok(Some(self.b.constant(&Value::str(&titles.join("\n")))));
            }
        }
        let mut asm = Asm::new();
        asm.str(self.b.str("\n"));
        let ty = crate::expr::compile(self, &mut asm, &a.value, scope, &mut locals)?;
        if !matches!(&ty, Ty::List(t) | Ty::BoundedList(t, _) if t.is_string()) {
            return err(
                "lower-attr-type",
                format!("`-exact-sizing-titles` is a list of strings, the titles the button can show; got `{ty}`"),
                a.span,
            );
        }
        asm.str(self.b.str("\n"));
        asm.call(exact_plan::Stdlib::Join);
        asm.simple(Opcode::Concat);
        Ok(Some(self.b.code(asm)))
    }
}

/// Whether each caption at `node` stands in the button or in an `if` there. No name is bound
/// on the way, so the button's list means the same in the caption's scope.
pub(crate) fn plain_caption(node: &Node) -> bool {
    match node {
        Node::Element { tag, .. } => tag == "text",
        Node::When { .. } => node.children().all(plain_caption),
        _ => false,
    }
}

/// Whether a button's size and captions are written out, each side of a choice included.
pub(crate) fn known_face(attrs: &[Attr], children: &[Node]) -> bool {
    let size = attrs.iter().rfind(|a| a.name == "-exact-control-size");
    size.is_some_and(|a| literals(&a.value).is_some()) && children.iter().all(known_caption)
}

fn known_caption(node: &Node) -> bool {
    match node {
        Node::Element { positional, .. } => positional.iter().all(|t| literals(t).is_some()),
        _ => node.children().all(known_caption),
    }
}

/// The literal value of `name` among `attrs`, the last written.
fn literal<'a>(attrs: &'a [Attr], name: &str) -> Option<&'a str> {
    match &attrs.iter().rev().find(|a| a.name == name)?.value {
        Expr::Str(v, _) => Some(v),
        _ => None,
    }
}

impl Lowerer<'_> {
    /// The `appearance: none` a `role="radiogroup"` takes when one of its
    /// radios paints itself, decided here once, as LLP 1104 D2 decides a
    /// button: a radio whose class or own rows write a background, border
    /// or radius on any arm (CSS UI 4 §7.2.1's disabling rows) makes the
    /// group the author's drawn control on every host, never the
    /// platform's segmented one (LLP 1115: what the author writes wins).
    /// None when the group says its own `appearance` or no radio paints.
    pub(crate) fn painted_radio_group(
        &self,
        attrs: &[Attr],
        class: &[Attr],
        children: &[Node],
        span: Span,
    ) -> Result<Option<Attr>, LowerError> {
        let all = || class.iter().chain(attrs);
        if literal(attrs, "role") != Some("radiogroup") || all().any(|a| a.name == "appearance") {
            return Ok(None);
        }
        if !self.paints_a_radio(children)? {
            return Ok(None);
        }
        // Written, as the author's paint is what asked for it: every host
        // keeps a group whose `appearance: none` is written as authored.
        Ok(Some(Attr {
            name: "appearance".into(),
            value: Expr::Str("none".into(), span),
            span,
            written: true,
        }))
    }

    /// Whether a `button role="radio"` among `nodes` (through `if`, `for`
    /// and `match`, the children a group's control is made of) writes a
    /// disabling row.
    fn paints_a_radio(&self, nodes: &[Node]) -> Result<bool, LowerError> {
        for node in nodes {
            let paints = match node {
                Node::Element { tag, attrs, .. }
                    if tag == "button" && literal(attrs, "role") == Some("radio") =>
                {
                    let omitted = self.without_inherited(attrs);
                    let attrs = omitted.as_deref().unwrap_or(attrs);
                    let class = self.class_rows(attrs)?.map(|(_, r)| r).unwrap_or_default();
                    class
                        .iter()
                        .chain(attrs)
                        .any(|a| rows(a).into_iter().any(crate::fields::disables))
                }
                Node::Element { .. } | Node::Use { .. } | Node::Children { .. } => false,
                node => {
                    let mut hit = false;
                    for list in node.child_lists() {
                        if self.paints_a_radio(list)? {
                            hit = true;
                            break;
                        }
                    }
                    hit
                }
            };
            if paints {
                return Ok(true);
            }
        }
        Ok(false)
    }
}

/// Why a default button is bare (LLP 1116.014 D1): the edit that fixes it
/// depends on which.
enum Bare {
    /// The face or an attribute on it: a native button's own.
    Face,
    /// An attribute of the button, as written, that CSS UI 4 §7.2.1 says
    /// drops the platform's appearance.
    Drops(String),
    /// Where it stands, or an attribute a native button lacks.
    Place,
    /// `buttonStyle` itself, which names its fix.
    Style,
}

/// A `buttonStyle` on a bare button: the edit that keeps the native button,
/// when there is one, then the edit that makes the custom face knowingly
/// custom, then why it is bare.
fn button_style_edit(kind: &Bare, reason: &str) -> String {
    let custom =
        "for a custom face, remove `buttonStyle` (or write `appearance=\"none\"` without it)";
    match kind {
        // The reason leads: for the face it names the edit that keeps what
        // the attribute was for (LLP 1116.018).
        Bare::Face => format!(
            "{reason}. A native button's face is `text`s and a symbol `image`, the symbol sized by `font-size` on the `image` (`font-size=\"-exact-title3\"`); {custom}"
        ),
        Bare::Drops(written) => format!(
            "to keep the native button, remove `{written}` (it drops the platform's appearance); {custom}"
        ),
        Bare::Place => format!("{custom}. This button is bare: {reason}"),
        Bare::Style => reason.to_owned(),
    }
}
