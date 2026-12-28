//! The type that each part of an expression expects of a `?` in it.
use super::*;

impl HoleWalker<'_, '_> {
    pub(super) fn check_pair(
        &mut self,
        a: &Expr,
        b: &Expr,
        context: &str,
        scope: &Scope,
        comp: Option<&Component>,
    ) {
        let ta = if matches!(a, Expr::Hole(_)) {
            None
        } else {
            infer(a, scope, &self.types.shapes)
                .ok()
                .filter(|t| !matches!(t, Ty::Unknown))
        };
        let tb = if matches!(b, Expr::Hole(_)) {
            None
        } else {
            infer(b, scope, &self.types.shapes)
                .ok()
                .filter(|t| !matches!(t, Ty::Unknown))
        };
        let exp_a = tb.map(Expected::Ty).unwrap_or(Expected::Any);
        let exp_b = ta.map(Expected::Ty).unwrap_or(Expected::Any);
        self.check_expr(a, &exp_a, context, scope, comp);
        self.check_expr(b, &exp_b, context, scope, comp);
    }

    pub(super) fn check_expr(
        &mut self,
        expr: &Expr,
        expected: &Expected,
        context: &str,
        scope: &Scope,
        comp: Option<&Component>,
    ) {
        match expr {
            Expr::Hole(span) => {
                self.record(*span, expected, context, scope);
            }
            Expr::Typed(inner, ty_expr, _) => {
                let exp = self
                    .types
                    .shapes
                    .resolve(ty_expr)
                    .map(Expected::Ty)
                    .unwrap_or_else(|_| expected.clone());
                self.check_expr(inner, &exp, context, scope, comp);
            }
            Expr::Some(inner, _) => {
                let inner_exp = match expected.concrete_ty() {
                    Some(Ty::Option(t)) => Expected::Ty((**t).clone()),
                    _ => Expected::Any,
                };
                self.check_expr(inner, &inner_exp, context, scope, comp);
            }
            Expr::List(items, _) => {
                let elem_exp = match expected.concrete_ty() {
                    Some(Ty::List(t) | Ty::BoundedList(t, _)) => Expected::Ty((**t).clone()),
                    _ => items
                        .iter()
                        .filter(|e| !matches!(e, Expr::Hole(_)))
                        .find_map(|e| {
                            infer(e, scope, &self.types.shapes)
                                .ok()
                                .filter(|t| !matches!(t, Ty::Unknown))
                        })
                        .map(Expected::Ty)
                        .unwrap_or(Expected::Any),
                };
                for item in items {
                    self.check_expr(item, &elem_exp, "list element", scope, comp);
                }
            }
            Expr::Unary(op, inner, _) => {
                let inner_exp = match op {
                    UnOp::Neg => Expected::Ty(Ty::Number),
                    UnOp::Not => Expected::Ty(Ty::Bool),
                };
                self.check_expr(inner, &inner_exp, context, scope, comp);
            }
            Expr::Binary(op, a, b, _) => match op {
                BinOp::And | BinOp::Or => {
                    self.check_expr(a, &Expected::Ty(Ty::Bool), context, scope, comp);
                    self.check_expr(b, &Expected::Ty(Ty::Bool), context, scope, comp);
                }
                BinOp::Sub | BinOp::Mul | BinOp::Div | BinOp::Rem => {
                    self.check_expr(a, &Expected::Ty(Ty::Number), context, scope, comp);
                    self.check_expr(b, &Expected::Ty(Ty::Number), context, scope, comp);
                }
                BinOp::Add => {
                    if let Some(t @ (Ty::Number | Ty::String)) = expected.concrete_ty() {
                        self.check_expr(a, &Expected::Ty(t.clone()), context, scope, comp);
                        self.check_expr(b, &Expected::Ty(t.clone()), context, scope, comp);
                    } else {
                        let ta = (!matches!(a.as_ref(), Expr::Hole(_)))
                            .then(|| infer(a, scope, &self.types.shapes).ok())
                            .flatten()
                            .filter(|t| !matches!(t, Ty::Unknown));
                        let tb = (!matches!(b.as_ref(), Expr::Hole(_)))
                            .then(|| infer(b, scope, &self.types.shapes).ok())
                            .flatten()
                            .filter(|t| !matches!(t, Ty::Unknown));
                        let exp_a = tb.map(Expected::Ty).unwrap_or(Expected::NumericOrString);
                        let exp_b = ta.map(Expected::Ty).unwrap_or(Expected::NumericOrString);
                        self.check_expr(a, &exp_a, context, scope, comp);
                        self.check_expr(b, &exp_b, context, scope, comp);
                    }
                }
                BinOp::Eq | BinOp::Ne => {
                    self.check_pair(a, b, context, scope, comp);
                }
                BinOp::Lt | BinOp::Le | BinOp::Gt | BinOp::Ge => {
                    let ta = (!matches!(a.as_ref(), Expr::Hole(_)))
                        .then(|| infer(a, scope, &self.types.shapes).ok())
                        .flatten()
                        .filter(|t| !matches!(t, Ty::Unknown));
                    let tb = (!matches!(b.as_ref(), Expr::Hole(_)))
                        .then(|| infer(b, scope, &self.types.shapes).ok())
                        .flatten()
                        .filter(|t| !matches!(t, Ty::Unknown));
                    let exp_a = tb.map(Expected::Ty).unwrap_or(Expected::NumericOrString);
                    let exp_b = ta.map(Expected::Ty).unwrap_or(Expected::NumericOrString);
                    self.check_expr(a, &exp_a, context, scope, comp);
                    self.check_expr(b, &exp_b, context, scope, comp);
                }
            },
            Expr::Ternary(cond, then, els, _) => {
                self.check_expr(cond, &Expected::Ty(Ty::Bool), "condition", scope, comp);
                if expected.concrete_ty().is_some() {
                    self.check_expr(then, expected, context, scope, comp);
                    self.check_expr(els, expected, context, scope, comp);
                } else {
                    self.check_pair(then, els, context, scope, comp);
                }
            }
            Expr::Let {
                name, value, body, ..
            } => {
                self.check_expr(value, &Expected::Any, &format!("let {name}"), scope, comp);
                let ty = infer(value, scope, &self.types.shapes).unwrap_or(Ty::Unknown);
                let inner = scope_with(scope, name, Ref::Local(0), ty);
                self.check_expr(body, expected, context, &inner, comp);
            }
            Expr::Match {
                subject,
                var,
                some,
                none,
                ..
            } => {
                self.check_expr(subject, &Expected::OptionOf, "match subject", scope, comp);
                let inner_ty = match infer(subject, scope, &self.types.shapes) {
                    Ok(Ty::Option(t)) => *t,
                    _ => Ty::Unknown,
                };
                let some_scope = scope_with(scope, var, Ref::Bound(0), inner_ty);
                let arm_exp = if expected.concrete_ty().is_some() {
                    expected.clone()
                } else {
                    let ts = (!matches!(some.as_ref(), Expr::Hole(_)))
                        .then(|| infer(some, &some_scope, &self.types.shapes).ok())
                        .flatten()
                        .filter(|t| !matches!(t, Ty::Unknown));
                    let tn = (!matches!(none.as_ref(), Expr::Hole(_)))
                        .then(|| infer(none, scope, &self.types.shapes).ok())
                        .flatten()
                        .filter(|t| !matches!(t, Ty::Unknown));
                    ts.or(tn)
                        .map(Expected::Ty)
                        .unwrap_or_else(|| expected.clone())
                };
                self.check_expr(some, &arm_exp, context, &some_scope, comp);
                self.check_expr(none, &arm_exp, context, scope, comp);
            }
            Expr::EnumMatch {
                subject,
                outcome,
                arms,
                ..
            } => {
                self.check_expr(subject, &Expected::Any, "match subject", scope, comp);
                let subj_ty = infer(subject, scope, &self.types.shapes).ok();
                let arm_exp = if expected.concrete_ty().is_some() {
                    expected.clone()
                } else {
                    arms.iter()
                        .filter(|a| !matches!(a.body, Expr::Hole(_)))
                        .find_map(|a| {
                            let s = self.bind_match_arm_scope(
                                scope,
                                subj_ty.as_ref(),
                                outcome.as_deref(),
                                &a.pattern,
                            );
                            infer(&a.body, &s, &self.types.shapes)
                                .ok()
                                .filter(|t| !matches!(t, Ty::Unknown))
                        })
                        .map(Expected::Ty)
                        .unwrap_or_else(|| expected.clone())
                };
                for arm in arms {
                    let s = self.bind_match_arm_scope(
                        scope,
                        subj_ty.as_ref(),
                        outcome.as_deref(),
                        &arm.pattern,
                    );
                    self.check_expr(&arm.body, &arm_exp, context, &s, comp);
                }
            }
            Expr::Template(parts, _) => {
                for p in parts {
                    if let TemplatePart::Expr(e) = p {
                        self.check_expr(
                            e,
                            &Expected::NumericOrString,
                            "template interpolation",
                            scope,
                            comp,
                        );
                    }
                }
            }
            Expr::EnumVariant {
                enum_name,
                variant,
                args,
                ..
            } => {
                let fields = self
                    .types
                    .shapes
                    .tagged_enums
                    .get(enum_name)
                    .and_then(|vs| vs.iter().find(|(v, _)| v == variant))
                    .map(|(_, fs)| fs.as_slice())
                    .unwrap_or(&[]);
                for (i, arg) in args.iter().enumerate() {
                    let exp = fields
                        .get(i)
                        .map(|(_, t)| Expected::Ty(t.clone()))
                        .unwrap_or(Expected::Any);
                    self.check_expr(
                        arg,
                        &exp,
                        &format!("{enum_name}.{variant} arg"),
                        scope,
                        comp,
                    );
                }
            }
            Expr::Call(name, args, _) => {
                self.check_call_expr(name, args, expected, scope, comp);
            }
            Expr::RecordUpdate { base, fields, span } => {
                self.check_expr(base, expected, "record update base", scope, comp);
                let shape = match infer(base, scope, &self.types.shapes) {
                    Ok(Ty::Record(s)) => Some(s),
                    _ => self.types.shapes.record_update_shape(*span),
                };
                let shape_fields = shape.as_deref().and_then(|s| self.types.shapes.map.get(s));
                for arg in fields {
                    if let Expr::NamedArg(fname, val, _) = arg {
                        let exp = shape_fields
                            .and_then(|fs| fs.iter().find(|(n, _)| n == fname))
                            .map(|(_, t)| Expected::Ty(t.clone()))
                            .unwrap_or(Expected::Any);
                        let ctx = match &shape {
                            Some(s) => format!("{s}.{fname}"),
                            None => format!("with.{fname}"),
                        };
                        self.check_expr(val, &exp, &ctx, scope, comp);
                    }
                }
            }
            Expr::Member(obj, _, _) | Expr::OutcomeIs { subject: obj, .. } => {
                self.check_expr(obj, &Expected::Any, context, scope, comp);
            }
            Expr::NamedArg(_, val, _) | Expr::ParseId { expr: val, .. } => {
                self.check_expr(val, expected, context, scope, comp);
            }
            Expr::Arrow { body, .. } => {
                self.check_expr(body, expected, context, scope, comp);
            }
            Expr::Number(..)
            | Expr::Str(..)
            | Expr::Bool(..)
            | Expr::Ident(..)
            | Expr::None(..) => {}
        }
    }

    fn check_call_expr(
        &mut self,
        name: &str,
        args: &[Expr],
        expected: &Expected,
        scope: &Scope,
        comp: Option<&Component>,
    ) {
        // 1. Shape record constructor (positional, named, or copy-update).
        if let Some(fields) = self.types.shapes.map.get(name) {
            let has_named = args.iter().any(|a| matches!(a, Expr::NamedArg(..)));
            if has_named {
                for arg in args {
                    match arg {
                        Expr::NamedArg(fname, val, _) => {
                            let exp = fields
                                .iter()
                                .find(|(n, _)| n == fname)
                                .map(|(_, t)| Expected::Ty(t.clone()))
                                .unwrap_or(Expected::Any);
                            self.check_expr(val, &exp, &format!("{name}.{fname}"), scope, comp);
                        }
                        other => {
                            self.check_expr(
                                other,
                                &Expected::Ty(Ty::Record(name.to_string())),
                                &format!("{name} base"),
                                scope,
                                comp,
                            );
                        }
                    }
                }
            } else {
                for (i, arg) in args.iter().enumerate() {
                    let (fname, exp) = fields
                        .get(i)
                        .map(|(n, t)| (n.as_str(), Expected::Ty(t.clone())))
                        .unwrap_or(("arg", Expected::Any));
                    self.check_expr(arg, &exp, &format!("{name}.{fname}"), scope, comp);
                }
            }
            return;
        }

        // 2. Top-level `fn` call.
        if let Some((param_tys, _)) = self.types.shapes.fns.get(name) {
            for (i, arg) in args.iter().enumerate() {
                let exp = param_tys
                    .get(i)
                    .filter(|t| !matches!(t, Ty::Unknown))
                    .cloned()
                    .map(Expected::Ty)
                    .unwrap_or(Expected::Any);
                self.check_expr(arg, &exp, &format!("fn {name} arg"), scope, comp);
            }
            return;
        }

        // 3. Higher-order list callbacks (`map`, `filter`, `find`, `some`, `every`, `sortBy`).
        if matches!(
            name,
            "map" | "filter" | "find" | "some" | "every" | "sortBy"
        ) && args.len() >= 2
        {
            self.check_expr(
                &args[0],
                &Expected::ListOf,
                &format!("{name} list"),
                scope,
                comp,
            );
            let elem_ty = match infer(&args[0], scope, &self.types.shapes) {
                Ok(Ty::List(t) | Ty::BoundedList(t, _)) => *t,
                _ => Ty::Unknown,
            };
            if let Expr::Arrow { params, body, .. } = &args[1] {
                let mut cb_scope = scope.clone();
                if let Some(p0) = params.first() {
                    cb_scope = scope_with(&cb_scope, p0, Ref::Item(0), elem_ty);
                }
                if let Some(p1) = params.get(1) {
                    cb_scope = scope_with(&cb_scope, p1, Ref::Index(0), Ty::Number);
                }
                let cb_exp = match name {
                    "filter" | "find" | "some" | "every" => Expected::Ty(Ty::Bool),
                    "sortBy" => Expected::NumericOrString,
                    "map" => match expected.concrete_ty() {
                        Some(Ty::List(t) | Ty::BoundedList(t, _)) => Expected::Ty((**t).clone()),
                        _ => Expected::Any,
                    },
                    _ => Expected::Any,
                };
                self.check_expr(body, &cb_exp, &format!("{name} callback"), &cb_scope, comp);
            } else {
                self.check_expr(
                    &args[1],
                    &Expected::Any,
                    &format!("{name} callback"),
                    scope,
                    comp,
                );
            }
            for extra in &args[2..] {
                self.check_expr(
                    extra,
                    &Expected::Ty(Ty::String),
                    &format!("{name} arg"),
                    scope,
                    comp,
                );
            }
            return;
        }

        // 4. First-order stdlib functions with known parameter types.
        match name {
            "min" | "max" | "floor" | "ceil" | "round" | "toFixed" => {
                for arg in args {
                    self.check_expr(
                        arg,
                        &Expected::Ty(Ty::Number),
                        &format!("{name} arg"),
                        scope,
                        comp,
                    );
                }
                return;
            }
            "trim" | "toLowerCase" | "toUpperCase" | "parseNumber" | "startsWith" | "endsWith"
            | "split" | "replaceAll" | "normalize" | "foldAccents" | "graphemes"
            | "isIdeographic" | "canonicalLocale" | "langOf" => {
                for arg in args {
                    self.check_expr(
                        arg,
                        &Expected::Ty(Ty::String),
                        &format!("{name} arg"),
                        scope,
                        comp,
                    );
                }
                return;
            }
            "firstGraphemes" if args.len() == 2 => {
                let text = Expected::Ty(Ty::String);
                self.check_expr(&args[0], &text, "firstGraphemes text", scope, comp);
                let count = Expected::Ty(Ty::Number);
                self.check_expr(&args[1], &count, "firstGraphemes count", scope, comp);
                return;
            }
            "at" if args.len() == 2 => {
                self.check_expr(&args[0], &Expected::ListOf, "at list", scope, comp);
                self.check_expr(&args[1], &Expected::Ty(Ty::Number), "at index", scope, comp);
                return;
            }
            "includes" if args.len() == 2 => {
                let recv_exp = match infer(&args[1], scope, &self.types.shapes) {
                    Ok(t) if !matches!(t, Ty::Unknown) => {
                        if matches!(&args[0], Expr::Call(m, _, _) if m == "map") {
                            Expected::Ty(Ty::List(Box::new(t)))
                        } else {
                            Expected::Any
                        }
                    }
                    _ => Expected::Any,
                };
                self.check_expr(&args[0], &recv_exp, "includes receiver", scope, comp);
                let needle_exp = match infer(&args[0], scope, &self.types.shapes) {
                    Ok(Ty::List(t) | Ty::BoundedList(t, _)) => Expected::Ty(*t),
                    Ok(Ty::String) => Expected::Ty(Ty::String),
                    _ => Expected::Any,
                };
                self.check_expr(&args[1], &needle_exp, "includes value", scope, comp);
                return;
            }
            _ => {}
        }

        // 5. Component action / action prop call (e.g. handler `press=setAge(?)`).
        self.check_action_or_cmd_args(name, args, scope, comp);
    }
}
