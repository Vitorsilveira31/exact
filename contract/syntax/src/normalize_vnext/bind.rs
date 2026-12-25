//! `bind=` on controls, dialogs, keyed lists and component calls (LLP 1259.003).

use crate::ast::{Attr, Component, Expr, Node, Stmt, TypeExpr};
use crate::parser::SyntaxError;
use std::collections::BTreeMap;

const LIST_PRESS: &str = "@__list_press";

/// Each component's value prop, setter prop and payload type.
pub(super) type ComponentPairs = BTreeMap<String, (String, String, TypeExpr)>;

/// Lower a binding in the component that owns the state, before expansion (LLP 1259.003).
pub(super) fn desugar_binds(c: &mut Component, pairs: &ComponentPairs) -> Result<(), SyntaxError> {
    let mut bindings = Bindings {
        pairs,
        dialogs: BTreeMap::new(),
        generated: Vec::new(),
        persist: c.persist.iter().map(|p| p.name.as_str()).collect(),
        states: c
            .states
            .iter()
            .map(|s| (s.name.as_str(), &s.expr))
            .collect(),
        setters: BTreeMap::new(),
        list_press: None,
    };
    bindings.nodes(&mut c.view)?;
    c.actions.extend(bindings.setters.into_values());
    if !bindings.dialogs.is_empty() {
        for action in &mut c.actions {
            bind_writes(&mut action.body, &bindings.dialogs);
        }
        c.actions.extend(bindings.generated);
    }
    c.actions
        .extend(bindings.list_press.map(|span| crate::Action {
            name: LIST_PRESS.into(),
            params: vec![],
            requires: vec![],
            body: vec![],
            span,
        }));
    Ok(())
}

struct Bindings<'a> {
    pairs: &'a ComponentPairs,
    dialogs: BTreeMap<String, String>,
    generated: Vec<crate::Action>,
    persist: Vec<&'a str>,
    states: BTreeMap<&'a str, &'a Expr>,
    setters: BTreeMap<(String, String), crate::Action>,
    list_press: Option<crate::Span>,
}

// A write evaluates its argument once. The generated setter compares it with the
// opening item. The close action clears the slot itself, without another close command.
fn bind_writes(body: &mut [Stmt], dialogs: &BTreeMap<String, String>) {
    for stmt in body {
        match stmt {
            Stmt::Assign { target, expr, span } => {
                if let Some(name) = dialogs.get(target) {
                    *stmt = Stmt::Command {
                        name: name.clone(),
                        args: vec![expr.clone()],
                        span: *span,
                    };
                }
            }
            Stmt::If {
                then, otherwise, ..
            } => {
                bind_writes(then, dialogs);
                bind_writes(otherwise, dialogs);
            }
            Stmt::Match { some, none, .. } => {
                bind_writes(&mut some.1, dialogs);
                bind_writes(none, dialogs);
            }
            Stmt::MatchArms { arms, .. } => {
                for arm in arms {
                    bind_writes(&mut arm.body, dialogs);
                }
            }
            _ => {}
        }
    }
}

impl Bindings<'_> {
    fn dialog(&mut self, attrs: &mut Vec<Attr>, pos: usize) -> Result<(), SyntaxError> {
        let span = attrs[pos].span;
        let invalid = || {
            bind_error(span, "For dialog `bind`, declare an optional state in this component, such as `state pending: string? = none`.")
        };
        let Expr::Ident(slot, _) = &attrs[pos].value else {
            return Err(invalid());
        };
        let Some(Expr::Typed(value, ty @ TypeExpr::Option(..), _)) = self.states.get(slot.as_str())
        else {
            return Err(invalid());
        };
        if !matches!(**value, Expr::None(_)) {
            return Err(invalid());
        }
        // A restored item would sit behind a closed dialog.
        if self.persist.contains(&slot.as_str()) {
            return Err(bind_error(
                span,
                format!("A dialog `bind` lasts for one opening. Remove `persist` from `{slot}`."),
            ));
        }
        let Some(Expr::Str(id, _)) = attrs.iter().find(|a| a.name == "id").map(|a| &a.value) else {
            return Err(bind_error(
                span,
                "Give the dialog with `bind` a literal `id`.",
            ));
        };
        if id.is_empty() || attrs.iter().any(|a| a.name == "popover") {
            return Err(bind_error(
                span,
                "Use dialog `bind` on a modal with a nonempty `id` and remove `popover`.",
            ));
        }
        let setter = format!("{}{slot}", super::BOUND_DIALOG_SET);
        if self.dialogs.insert(slot.clone(), setter.clone()).is_some() {
            return Err(bind_error(
                span,
                "Use a separate state for each dialog `bind`.",
            ));
        }
        let current = Expr::Ident(slot.clone(), span);
        let next = Expr::Ident(Expr::BIND_PARAM.into(), span);
        let different =
            |a: Expr, b: Expr| Expr::Binary(crate::BinOp::Ne, Box::new(a), Box::new(b), span);
        let when = |cond, then| Stmt::If {
            cond,
            then,
            otherwise: vec![],
            span,
        };
        let present = |item, name: &str| {
            when(
                different(item, Expr::None(span)),
                vec![Stmt::Command {
                    name: name.into(),
                    args: vec![Expr::Str(id.clone(), span)],
                    span,
                }],
            )
        };
        let store = |expr| Stmt::Assign {
            target: slot.clone(),
            expr,
            span,
        };
        self.generated.push(crate::Action {
            name: setter,
            params: vec![crate::Param {
                name: Expr::BIND_PARAM.into(),
                ty: Some(ty.clone()),
                span,
            }],
            requires: vec![],
            body: vec![when(
                different(current.clone(), next.clone()),
                vec![
                    present(current.clone(), "close"),
                    present(next.clone(), "showModal"),
                    store(next),
                ],
            )],
            span,
        });

        let name = format!("{}{slot}", super::BOUND_DIALOG_CLOSE);
        // Clear first, so that an item assigned by the authored close action stays.
        let mut finish = vec![store(Expr::None(span))];
        if let Some(close) = attrs.iter_mut().find(|a| a.name == "close") {
            let Expr::Ident(action, _) = &close.value else {
                return Err(bind_error(
                    close.span,
                    "For dialog `bind`, use a named close action such as `close=finish`.",
                ));
            };
            finish.push(Stmt::Command {
                name: action.clone(),
                args: vec![],
                span: close.span,
            });
            close.value = Expr::Ident(name.clone(), span);
        } else {
            attrs.push(Attr {
                name: "close".into(),
                value: Expr::Ident(name.clone(), span),
                span,
                written: false,
            });
        }
        self.generated.push(crate::Action {
            name,
            params: vec![],
            requires: vec![],
            body: vec![when(different(current, Expr::None(span)), finish)],
            span,
        });
        Ok(())
    }

    fn expand(
        &mut self,
        attrs: &mut Vec<Attr>,
        pos: usize,
        prop: &str,
        event: &str,
        ty: Option<&TypeExpr>,
    ) -> Result<(), SyntaxError> {
        let bind = &mut attrs[pos];
        let span = bind.span;
        let (base, field) = match &bind.value {
            Expr::Member(base, field, _) => (base.as_ref(), Some(field)),
            value => (value, None),
        };
        let invalid = || {
            bind_error(
                span,
                "`bind=` needs a state of this component or a field of that state. \
                For other values, pass the value and an explicit setter",
            )
        };
        let Expr::Ident(slot, _) = base else {
            return Err(invalid());
        };
        if !self.states.contains_key(slot.as_str()) {
            return Err(invalid());
        }
        let path = field.map_or_else(|| slot.clone(), |name| format!("{slot}.{name}"));
        let next = self.setters.len();
        let setter = self
            .setters
            .entry((
                path.clone(),
                ty.map_or("string".into(), ToString::to_string),
            ))
            .or_insert_with(|| {
                // The update reads its base on dispatch. Its parameter must never hide that base.
                let param = if field.is_some() {
                    Expr::BIND_PARAM
                } else {
                    "v"
                };
                let value = Expr::Ident(param.into(), span);
                let expr = match field {
                    None => value,
                    Some(name) => Expr::RecordUpdate {
                        base: Box::new(base.clone()),
                        fields: vec![Expr::NamedArg(name.clone(), Box::new(value), span)],
                        span,
                    },
                };
                let name = match ty {
                    None => format!("@__bind_{path}_string"),
                    Some(TypeExpr::Named(n, _))
                        if matches!(n.as_str(), "string" | "number" | "bool") =>
                    {
                        format!("@__bind_{path}_{n}")
                    }
                    _ => format!("@__bind_{path}@{next}"),
                };
                crate::Action {
                    name,
                    params: vec![crate::Param {
                        name: param.into(),
                        ty: ty.cloned(),
                        span,
                    }],
                    requires: Vec::new(),
                    body: vec![Stmt::Assign {
                        target: slot.clone(),
                        expr,
                        span,
                    }],
                    span,
                }
            });
        // A text control and a `select` on one state share its setter, which then takes a string.
        if let (Some(ty), [param]) = (ty, setter.params.as_mut_slice()) {
            param.ty.get_or_insert_with(|| ty.clone());
        }
        bind.name = prop.into();
        attrs.insert(
            pos + 1,
            Attr {
                name: event.into(),
                value: Expr::Ident(setter.name.clone(), span),
                span,
                written: true,
            },
        );
        Ok(())
    }

    /// The lowering turns the list's `bind` into its `change` action. Here each row gets
    /// the attributes that expose its selection.
    fn list_row(&mut self, bind: &Attr, children: &mut [Node]) -> Result<(), SyntaxError> {
        let span = bind.span;
        if !matches!(&bind.value, Expr::Ident(name, _) if self.states.contains_key(name.as_str())) {
            return Err(bind_error(
                span,
                "List `bind` needs a state of this component. A field of that state cannot hold the selection",
            ));
        }
        let invalid = || {
            bind_error(
                span,
                "List `bind` needs one keyed loop with one row element.",
            )
        };
        let [Node::Each { body, .. }] = children else {
            return Err(invalid());
        };
        let [Node::Element { attrs: row, .. }] = body.as_mut_slice() else {
            return Err(invalid());
        };
        if let Some(attr) = row.iter().find(|a| a.name == "aria-selected") {
            return Err(bind_error(
                attr.span,
                "List `bind` supplies the row's `aria-selected`. Remove the explicit attribute.",
            ));
        }
        let attr = |name: &str, value| Attr {
            name: name.into(),
            value,
            span,
            written: true,
        };
        // Reserve the accessibility column. Core fills it from the ordered key index.
        row.push(attr("aria-selected", Expr::Bool(false, span)));
        if !row.iter().any(|a| a.name == "role") {
            row.push(attr("role", Expr::Str("option".into(), span)));
        }
        // A row without a navigation handler still needs a press target. Its empty
        // action is shared. The list intercepts the press while selection is active.
        if !row.iter().any(|a| a.name == "press") {
            self.list_press.get_or_insert(span);
            row.push(attr("press", Expr::Ident(LIST_PRESS.into(), span)));
        }
        Ok(())
    }

    fn scoped<'n>(
        &mut self,
        names: impl IntoIterator<Item = &'n String>,
        body: &mut [Node],
    ) -> Result<(), SyntaxError> {
        let hidden: Vec<_> = names
            .into_iter()
            .filter_map(|n| self.states.remove_entry(n.as_str()))
            .collect();
        self.nodes(body)?;
        self.states.extend(hidden);
        Ok(())
    }

    fn nodes(&mut self, nodes: &mut [Node]) -> Result<(), SyntaxError> {
        for node in nodes {
            match node {
                Node::Element {
                    tag,
                    attrs,
                    children,
                    ..
                } => {
                    if let Some(pos) = attrs.iter().position(|a| a.name == "bind") {
                        let span = attrs[pos].span;
                        refuse_explicit_pair(tag, attrs, span)?;
                        if tag == "dialog" {
                            self.dialog(attrs, pos)?;
                        } else if tag == "list" {
                            self.list_row(&attrs[pos], children)?;
                        } else {
                            let (prop, event, ty) = control_pair(tag, attrs, span)?;
                            let ty = ty.map(|ty| TypeExpr::Named(ty.into(), span));
                            self.expand(attrs, pos, prop, event, ty.as_ref())?;
                        }
                    }
                    self.nodes(children)?;
                }
                Node::Use {
                    name,
                    args,
                    children,
                    ..
                } => {
                    if let Some((prop, event, ty)) = self.pairs.get(name) {
                        if let Some(pos) = args.iter().position(|a| a.name == "bind") {
                            if let Some(second) = args[pos + 1..].iter().find(|a| a.name == "bind")
                            {
                                return Err(SyntaxError {
                                    id: "syntax-duplicate-attr",
                                    message: format!(
                                        "Remove the second `bind` argument to `{name}`"
                                    ),
                                    span: second.span,
                                });
                            }
                            if let Some(arg) =
                                args.iter().find(|a| a.name == *prop || a.name == *event)
                            {
                                return Err(bind_error(arg.span, format!(
                                    "`bind=` supplies both `{prop}` and `{event}`. Remove `{}` or pass both props explicitly", arg.name
                                )));
                            }
                            self.expand(args, pos, prop, event, Some(ty))?;
                            args[pos].written = false;
                            args[pos + 1].written = false;
                        }
                    }
                    self.nodes(children)?;
                }
                Node::When {
                    then, otherwise, ..
                } => {
                    self.nodes(then)?;
                    self.nodes(otherwise)?;
                }
                Node::Each {
                    var, index, body, ..
                } => {
                    self.scoped(std::iter::once(&*var).chain(index.iter()), body)?;
                }
                Node::Let { name, body, .. } => self.scoped([&*name], body)?,
                Node::WithStyle { body, .. } | Node::Section { body, .. } => self.nodes(body)?,
                Node::Match { some, none, .. } => {
                    self.scoped([&some.0], &mut some.1)?;
                    self.nodes(none)?;
                }
                Node::MatchArms { arms, .. } => {
                    for arm in arms {
                        self.scoped(arm.pattern.bindings(), &mut arm.body)?;
                    }
                }
                Node::Children { .. } | Node::Empty(_) | Node::Hole(_) | Node::Slot { .. } => {}
            }
        }
        Ok(())
    }
}

fn bind_error(span: crate::Span, message: impl Into<String>) -> SyntaxError {
    SyntaxError {
        id: "syntax-expected",
        message: message.into(),
        span,
    }
}

/// `bind=` supplies the value and its event, so neither may also be written.
fn refuse_explicit_pair(tag: &str, attrs: &[Attr], span: crate::Span) -> Result<(), SyntaxError> {
    if let Some(conflict) = attrs
        .iter()
        .find(|a| matches!(a.name.as_str(), "value" | "checked" | "input" | "change"))
    {
        return Err(bind_error(
            span,
            format!(
                "Remove `{}` from `{tag}` or replace `bind=` with the value and an explicit setter",
                conflict.name
            ),
        ));
    }
    Ok(())
}

/// The value attribute, its event and the setter's parameter type. A `select` leaves the type
/// to inference: its options carry a string or the state's `Id<T>` (LLP 1196 D2a).
fn control_pair(
    tag: &str,
    attrs: &[Attr],
    span: crate::Span,
) -> Result<(&'static str, &'static str, Option<&'static str>), SyntaxError> {
    Ok(match tag {
        "textarea" => ("value", "input", Some("string")),
        "select" => ("value", "change", None),
        "input" => {
            let kind = match attrs.iter().find(|a| a.name == "type").map(|a| &a.value) {
                None => "text",
                Some(Expr::Str(s, _)) => s,
                _ => {
                    return Err(bind_error(
                        span,
                        "`bind=` on `input` requires a literal `type` attribute",
                    ))
                }
            };
            match kind.to_ascii_lowercase().as_str() {
                "checkbox" => ("checked", "change", Some("bool")),
                "range" => ("value", "input", Some("number")),
                "date" | "time" | "datetime-local" => ("value", "change", Some("string")),
                "text" | "search" | "email" | "url" | "tel" | "password" => ("value", "input", Some("string")),
                _ => return Err(bind_error(span, format!("`bind=` does not support `input type=\"{kind}\"`. Use `value` or `checked` and an explicit setter"))),
            }
        }
        _ => {
            return Err(bind_error(
                span,
                format!("`bind=` on `{tag}` requires an `input`, `textarea`, `select`, virtualized `list` or `dialog`"),
            ))
        }
    })
}
