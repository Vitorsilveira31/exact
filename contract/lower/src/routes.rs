//! @ref LLP 1038 D2/D3 — the table and launch slot; generated paths use the standard URL encoders.

use super::*;
pub(crate) use contract_syntax::inline::routes::is_stack_list;
use contract_types::routes::ANDROID_DETENTS;

mod place;
pub(crate) use place::{matches_id, split_placeholder, NavPlace};

/// Metadata from a declarative `routes` block used to synthesize `NavigationKey`,
/// `NavigationBack`, and `NavigationScroll` when not authored explicitly (LLP 1212 D2/D3).
#[derive(Clone)]
pub(crate) struct DeclaredRoutesMeta {
    pub(crate) slot: String,
    pub(crate) back: String,
    pub(crate) scrolls: Vec<(String, Expr)>,
}

impl DeclaredRoutesMeta {
    pub(crate) fn from_file(file: &File) -> Option<Self> {
        let routes = contract_syntax::inline::routes::declared_router(file)?;
        let back_field = routes
            .fields
            .iter()
            .find(|f| f.name == "back")
            .and_then(|f| {
                if let Expr::Str(s, _) = &f.value {
                    Some(s.clone())
                } else {
                    None
                }
            });
        let scrolls: Vec<(String, Expr)> = routes
            .rows
            .iter()
            .filter_map(|r| {
                r.fields
                    .iter()
                    .find(|f| f.name == "scroll")
                    .map(|f| (r.name.clone(), f.value.clone()))
            })
            .collect();
        Some(Self {
            slot: routes.slot.clone(),
            back: back_field.unwrap_or_default(),
            scrolls,
        })
    }

    pub(crate) fn scroll_expr(
        &self,
        entry_var: &str,
        arm_route: Option<&str>,
        span: Span,
    ) -> Option<Expr> {
        if let Some(name) = arm_route {
            return self
                .scrolls
                .iter()
                .find(|(r, _)| r == name)
                .map(|(_, e)| resolve_scroll_expr(e, entry_var, span));
        }
        let pairs: Vec<(String, Expr)> = self
            .scrolls
            .iter()
            .map(|(r, e)| (r.clone(), resolve_scroll_expr(e, entry_var, span)))
            .collect();
        route_dispatch_expr(entry_var, &pairs, span)
    }
}

fn resolve_scroll_expr(expr: &Expr, entry_var: &str, span: Span) -> Expr {
    match expr {
        Expr::Str(s, _) => Expr::Str(s.clone(), span),
        Expr::Template(parts, _) => Expr::Template(
            parts
                .iter()
                .map(|p| match p {
                    contract_syntax::TemplatePart::Text(s) => {
                        contract_syntax::TemplatePart::Text(s.clone())
                    }
                    contract_syntax::TemplatePart::Expr(Expr::Ident(name, _)) if name == "id" => {
                        contract_syntax::TemplatePart::Expr(Expr::Member(
                            Box::new(Expr::Ident(entry_var.into(), span)),
                            "id".into(),
                            span,
                        ))
                    }
                    contract_syntax::TemplatePart::Expr(other) => {
                        contract_syntax::TemplatePart::Expr(other.clone())
                    }
                })
                .collect(),
            span,
        ),
        other => other.clone(),
    }
}

fn route_dispatch_expr(entry_var: &str, pairs: &[(String, Expr)], span: Span) -> Option<Expr> {
    if pairs.is_empty() {
        return None;
    }
    let mut expr = Expr::Str(String::new(), span);
    for (route, value) in pairs.iter().rev() {
        let cond = Expr::Binary(
            contract_syntax::BinOp::Eq,
            Box::new(Expr::Member(
                Box::new(Expr::Ident(entry_var.into(), span)),
                "name".into(),
                span,
            )),
            Box::new(Expr::Str(route.clone(), span)),
            span,
        );
        expr = Expr::Ternary(
            Box::new(cond),
            Box::new(value.clone()),
            Box::new(expr),
            span,
        );
    }
    Some(expr)
}

pub(crate) fn top_id_expr(slot: &str, span: Span) -> Expr {
    Expr::Template(
        vec![contract_syntax::TemplatePart::Expr(Expr::Member(
            Box::new(Expr::Call(
                "top".into(),
                vec![Expr::Ident(slot.into(), span)],
                span,
            )),
            "id".into(),
            span,
        ))],
        span,
    )
}

pub(crate) fn entry_id_expr(entry_var: &str, span: Span) -> Expr {
    Expr::Template(
        vec![contract_syntax::TemplatePart::Expr(Expr::Member(
            Box::new(Expr::Ident(entry_var.into(), span)),
            "id".into(),
            span,
        ))],
        span,
    )
}

pub(crate) fn route_arm_match(cond: &Expr) -> Option<String> {
    let Expr::Binary(contract_syntax::BinOp::Eq, l, r, _) = cond else {
        return None;
    };
    match (&**l, &**r) {
        (Expr::Member(_, field, _), Expr::Str(name, _)) if field == "name" => Some(name.clone()),
        (Expr::Str(name, _), Expr::Member(_, field, _)) if field == "name" => Some(name.clone()),
        _ => None,
    }
}

pub(super) fn detents(row: &contract_syntax::RouteDecl, android: bool) -> Option<(&str, Span)> {
    let mut fallback = None;
    for field in &row.fields {
        match (field.name.as_str(), &field.value) {
            (ANDROID_DETENTS, Expr::Str(stops, _)) if android => return Some((stops, field.span)),
            ("detents", Expr::Str(stops, _)) => fallback = Some((stops.as_str(), field.span)),
            _ => {}
        }
    }
    fallback
}

impl Lowerer<'_> {
    /// Synthesize navigation IR props from declarative `routes` when not authored explicitly (LLP 1212 D2/D3).
    pub(super) fn bind_navigation(
        &mut self,
        first_root: bool,
        span: Span,
        scope: &Scope,
        locals: u16,
        bindings: &mut Vec<BindingsRow>,
        origins: &mut Option<Vec<Origin>>,
    ) -> Result<(), LowerError> {
        let has_prop = |rows: &[BindingsRow], prop: exact_kernel_style::PropId| {
            rows.iter()
                .any(|b| b.kind == BindingKind::Prop && b.id == prop as u16)
        };
        if first_root {
            if let Some(meta) = self.declared_routes.clone() {
                if !has_prop(bindings, exact_kernel_style::PropId::NavigationKey) {
                    let key_expr = routes::top_id_expr(&meta.slot, span);
                    let key_code = self.expr_code(&key_expr, scope, locals)?;
                    bindings.push(prop_row(
                        exact_kernel_style::PropId::NavigationKey,
                        key_code,
                        IMPLIED,
                    ));
                }
                if !has_prop(bindings, exact_kernel_style::PropId::NavigationBack) {
                    let back_code = self.b.constant(&Value::str(&meta.back));
                    bindings.push(prop_row(
                        exact_kernel_style::PropId::NavigationBack,
                        back_code,
                        IMPLIED,
                    ));
                }
                if let Some(origins) = origins {
                    origins.resize(bindings.len(), Origin::Tag);
                }
            }
        } else if let Some(entry_var) = self.route_entry_var.as_deref() {
            let nav_exprs = self.declared_routes.as_ref().map(|meta| {
                let arm_name = self.route_arm_name.as_deref();
                (
                    routes::entry_id_expr(entry_var, span),
                    meta.scroll_expr(entry_var, arm_name, span),
                )
            });
            if let Some((key_expr, scroll_expr)) = nav_exprs {
                if !has_prop(bindings, exact_kernel_style::PropId::NavigationKey) {
                    let key_code = self.expr_code(&key_expr, scope, locals)?;
                    bindings.push(prop_row(
                        exact_kernel_style::PropId::NavigationKey,
                        key_code,
                        IMPLIED,
                    ));
                }
                if let Some(scroll_expr) = scroll_expr {
                    if !has_prop(bindings, exact_kernel_style::PropId::NavigationScroll) {
                        let scroll_code = self.expr_code(&scroll_expr, scope, locals)?;
                        bindings.push(prop_row(
                            exact_kernel_style::PropId::NavigationScroll,
                            scroll_code,
                            IMPLIED,
                        ));
                    }
                }
                if let Some(origins) = origins {
                    origins.resize(bindings.len(), Origin::Tag);
                }
            }
        }
        Ok(())
    }

    pub(super) fn declare_routes(&mut self, file: &File) {
        let Some(routes) = &file.routes else { return };
        let mut names: std::collections::BTreeSet<String> =
            contract_types::routes::query_calls(file)
                .into_iter()
                .filter_map(|e| match e {
                    Expr::Call(_, args, _) => match args.get(1) {
                        Some(Expr::Str(name, _)) => Some(name.clone()),
                        _ => None,
                    },
                    _ => None,
                })
                .collect();
        for row in &routes.rows {
            for qp in &row.query_params {
                names.insert(qp.name.clone());
            }
        }
        for name in names {
            self.b.query_param(&name);
        }
        let mut route_ids: Vec<(String, exact_plan::RoutesId)> = Vec::new();
        for row in &routes.rows {
            let id = self.b.route(
                &row.name,
                &row.pattern,
                row.parent.map(|p| exact_plan::RoutesId(p as u32)),
                row.tab,
                row.notfound,
            );
            route_ids.push((row.name.clone(), id));
            let presentation = match row.presentation.as_deref() {
                Some("inspector") => {
                    self.b.route_inspector(id);
                    exact_plan::RoutePresentation::Sheet
                }
                Some("modal") => exact_plan::RoutePresentation::Sheet,
                Some("fullscreen") => exact_plan::RoutePresentation::FullScreen,
                Some("modal-on-compact") => exact_plan::RoutePresentation::ModalOnCompact,
                _ => exact_plan::RoutePresentation::Push,
            };
            let stops = detents(row, self.cx.android_target).map_or("", |(stops, _)| stops);
            self.b.set_route_presentation(id, presentation, stops);
            let mut undimmed = "";
            let mut edge_attached = false;
            let mut scroll_expands = None;
            let mut width_follows = None;
            let mut form = None;
            let mut width = None;
            for field in &row.fields {
                match (field.name.as_str(), &field.value) {
                    ("-exact-sheet-placement", Expr::Str(word, _)) => {
                        self.b.route_sheet_placement(id, word);
                        if let Some(sites) = &mut self.sites {
                            sites.sheet_placement.get_or_insert(field.span);
                        }
                    }
                    ("sizing", Expr::Str(size, _)) => form = Some(size == "form"),
                    ("width", Expr::Number(n, _)) => width = Some((*n, field.span)),
                    ("undimmed", Expr::Str(stop, _)) => undimmed = stop,
                    ("edgeAttached", Expr::Bool(edge, _)) => edge_attached = *edge,
                    ("scrollExpands", Expr::Bool(expand, _)) => scroll_expands = Some(*expand),
                    ("widthFollowsPreferredContentSize", Expr::Bool(follow, _)) => {
                        width_follows = Some(*follow)
                    }
                    _ => {}
                }
            }
            self.b
                .route_sheet_options(id, undimmed, edge_attached, scroll_expands, width_follows);
            if let Some(form) = form {
                if let (Some(sites), Some((_, span))) = (&mut self.sites, width) {
                    sites.form_width.get_or_insert(span);
                }
                self.b.route_sheet_size(id, form, width.map(|(n, _)| n));
            }
            if row.split {
                let width = width.map_or(320, |(n, _)| n as u32);
                let min_width = row
                    .fields
                    .iter()
                    .find(|f| f.name == "minWidth")
                    .and_then(|f| match f.value {
                        Expr::Number(n, _) => Some(n as u32),
                        _ => None,
                    })
                    // Zero keeps an omitted threshold distinct from an authored 600.
                    .unwrap_or(0);
                let min_pane = row
                    .fields
                    .iter()
                    .find(|f| f.name == "minPane")
                    .and_then(|f| match f.value {
                        Expr::Number(n, _) => Some(n as u32),
                        _ => None,
                    })
                    .unwrap_or(0);
                let max_pane = row
                    .fields
                    .iter()
                    .find(|f| f.name == "maxPane")
                    .and_then(|f| match f.value {
                        Expr::Number(n, _) => Some(n as u32),
                        _ => None,
                    })
                    .unwrap_or(0);
                self.b
                    .route_split_bounds(id, width, min_width, min_pane, max_pane);
            }
            if let Some(policy) = row
                .fields
                .iter()
                .find(|f| f.name == "window")
                .and_then(|f| match &f.value {
                    Expr::Ident(w, _) => match w.as_str() {
                        "reuse" => Some(1u32),
                        "single" => Some(2u32),
                        "new" => Some(3u32),
                        _ => None,
                    },
                    _ => None,
                })
            {
                self.b.route_window(id, policy);
            }
            if let Some(field) = row.fields.iter().find(|f| f.name == "handoff") {
                if let Expr::Bool(enabled, _) = field.value {
                    self.b.route_handoff(id, enabled);
                }
            }
            let map_kind =
                |k: &contract_syntax::RouteParamKindAst| -> (exact_plan::RouteParamKind, String) {
                    match k {
                        contract_syntax::RouteParamKindAst::Text => {
                            (exact_plan::RouteParamKind::Text, String::new())
                        }
                        contract_syntax::RouteParamKindAst::SafeUint => {
                            (exact_plan::RouteParamKind::SafeUint, String::new())
                        }
                        contract_syntax::RouteParamKindAst::SafeInt => {
                            (exact_plan::RouteParamKind::SafeInt, String::new())
                        }
                        contract_syntax::RouteParamKindAst::Bool => {
                            (exact_plan::RouteParamKind::Bool, String::new())
                        }
                        contract_syntax::RouteParamKindAst::Enum(ename) => {
                            let vals = file
                                .enums
                                .iter()
                                .find(|e| e.name == *ename)
                                .map(|e| {
                                    e.variants
                                        .iter()
                                        .map(|v| v.name.as_str())
                                        .collect::<Vec<_>>()
                                        .join(",")
                                })
                                .unwrap_or_default();
                            (exact_plan::RouteParamKind::Enum, vals)
                        }
                    }
                };
            for pp in &row.path_params {
                let (kind, enum_vals) = map_kind(&pp.kind);
                self.b
                    .route_param(id, &pp.name, false, kind, true, true, "", &enum_vals);
            }
            for qp in &row.query_params {
                let (kind, enum_vals) = map_kind(&qp.kind);
                self.b.route_param(
                    id,
                    &qp.name,
                    true,
                    kind,
                    qp.identity,
                    qp.default_value.is_none(),
                    qp.default_value.as_deref().unwrap_or(""),
                    &enum_vals,
                );
            }
            match route_policy(row) {
                Ok((render, activate, paint)) => {
                    self.b.set_route_policy(id, render, activate, paint)
                }
                Err(e) => self.errors.push(e),
            }
            // @ref LLP 1048.000 D2, LLP 1235 D2 — either a pre-evaluated pure static
            // `pages=<expr>` list (stored as `pages = "@static"`, `pages_args = [slugs...]`)
            // or an external `pages=source(lit...)` call.
            let pages = row.fields.iter().find(|f| f.name == "pages");
            if let Some(static_slugs) = file.route_static_pages(&row.name) {
                let values: Vec<Value> = static_slugs.iter().map(|s| Value::str(s)).collect();
                self.b
                    .set_route_pages(id, exact_plan::STATIC_PAGES, &values);
            } else if let Some(field) = pages {
                if contract_types::routes::is_external_pages_call(&field.value, &self.types.shapes)
                {
                    if let Expr::Call(source, args, _) = &field.value {
                        let args: Vec<Value> = args
                            .iter()
                            .map(|arg| match arg {
                                Expr::Number(n, _) => Value::Number(*n),
                                Expr::Str(s, _) => Value::str(s),
                                Expr::Bool(b, _) => Value::Bool(*b),
                                _ => Value::Unit,
                            })
                            .collect();
                        self.b.set_route_pages(id, source, &args);
                    }
                }
            }
        }
        for rd in &routes.redirects {
            if let Some((_, target_id)) = route_ids.iter().find(|(n, _)| n == &rd.to_route) {
                let target_row = &routes.rows[target_id.0 as usize];
                let param_map = target_row
                    .pattern
                    .split('/')
                    .filter_map(|s| s.strip_prefix(':'))
                    .map(|p| format!("{p}={p}"))
                    .collect::<Vec<_>>()
                    .join(",");
                self.b
                    .redirect(&rd.from_pattern, *target_id, &param_map, rd.status);
            }
        }
        // @ref LLP 1116.009 D2 — the `notfound` the compiler writes: the
        // table `contract_types::routes` checked, in the plan.
        if contract_syntax::implicit_notfound(file) {
            self.b.route("notfound", "", None, false, true);
        }
        // expand inserted this root slot before all authored/lifted states.
        self.b.set_router(self.slots[0]);
    }

    pub(super) fn compile_route_guards(
        &mut self,
        file: &File,
        scope: &Scope,
    ) -> Result<(), LowerError> {
        let Some(routes) = &file.routes else {
            return Ok(());
        };
        let default_pending = routes
            .fields
            .iter()
            .find_map(|f| {
                (f.name == "pending")
                    .then(|| match &f.value {
                        Expr::Ident(name, _) => Some(name.as_str()),
                        _ => None,
                    })
                    .flatten()
            })
            .unwrap_or("");
        let hold_slot = self.slots.iter().copied().find(|&id| {
            self.b.plan().str(self.b.plan().slot(id).name)
                == contract_syntax::inline::routes::ROUTE_HOLD_SLOT
        });
        for (idx, row) in routes.rows.iter().enumerate() {
            // Propagate ancestor guards outermost -> innermost (`LLP 1212.001` D1).
            let mut chain = Vec::new();
            let mut cur = Some(idx);
            while let Some(ci) = cur {
                chain.push(ci);
                cur = routes.rows[ci].parent;
            }
            chain.reverse();
            let route_pending = row
                .fields
                .iter()
                .find_map(|f| {
                    (f.name == "pending")
                        .then(|| match &f.value {
                            Expr::Ident(name, _) => Some(name.as_str()),
                            _ => None,
                        })
                        .flatten()
                })
                .unwrap_or(default_pending);
            let mut emitted: Vec<(usize, exact_plan::Code)> = Vec::new();
            for ci in chain {
                let Some(guard) = &routes.rows[ci].guard else {
                    continue;
                };
                let Some(target_idx) = routes
                    .rows
                    .iter()
                    .position(|r| !r.notfound && r.name == guard.redirect_to)
                else {
                    continue;
                };
                let code = self.expr_code(&guard.condition, scope, 0)?;
                if emitted.iter().any(|&(t, c)| t == target_idx && c == code) {
                    continue;
                }
                emitted.push((target_idx, code));
                let slot_name = match &guard.condition {
                    Expr::Ident(name, _) => name.clone(),
                    Expr::Unary(contract_syntax::UnOp::Not, inner, _) => match inner.as_ref() {
                        Expr::Ident(name, _) => format!("!{name}"),
                        _ => String::new(),
                    },
                    _ => String::new(),
                };
                let res_names =
                    contract_syntax::inline::routes::guard_root_resources(file, &guard.condition);
                let mut res_indices: Vec<u32> = res_names
                    .iter()
                    .filter_map(|rname| {
                        self.b
                            .plan()
                            .resources
                            .iter()
                            .position(|r| self.b.plan().str(r.name) == rname)
                            .map(|i| i as u32)
                    })
                    .collect();
                res_indices.sort_unstable();
                res_indices.dedup();
                let guard_hold = (!res_indices.is_empty()).then_some(hold_slot).flatten();
                let pending = if res_indices.is_empty() {
                    ""
                } else {
                    route_pending
                };
                self.b.route_guard_full(
                    exact_plan::RoutesId(idx as u32),
                    code,
                    exact_plan::RoutesId(target_idx as u32),
                    &slot_name,
                    &res_indices,
                    pending,
                    guard_hold,
                );
            }
        }
        Ok(())
    }

    pub(crate) fn compile_path(
        &mut self,
        asm: &mut exact_plan::asm::Asm,
        args: &[Expr],
        span: Span,
        scope: &Scope,
        locals: &mut u16,
    ) -> Result<Ty, LowerError> {
        use contract_types::routes::PathPart;
        use exact_plan::{Opcode, Stdlib};
        let lower = |e: contract_types::TypeError| LowerError {
            id: e.id,
            message: e.message,
            span: e.span,
        };
        let parts =
            contract_types::routes::expand_absolute_path(args, span, scope, &self.types.shapes)
                .map_err(lower)?;
        let reservations = match &self.cx.reserved_routes {
            Some(table) => {
                contract_types::routes::reservations(self.file, table, args, span).map_err(lower)?
            }
            None => Vec::new(),
        };
        let base = *locals;
        for (i, part) in parts.iter().enumerate() {
            match part {
                PathPart::Text(s) => {
                    asm.str(self.b.str(s));
                }
                PathPart::Segment(arg) | PathPart::Query(arg) => {
                    let ty = crate::expr::compile(self, asm, arg, scope, locals)?;
                    if !ty.is_string()
                        && !matches!(ty, Ty::Id(_, contract_syntax::IdCarrier::String))
                    {
                        asm.call(Stdlib::ToString);
                    }
                    if matches!(part, PathPart::Segment(_)) {
                        if !reservations.is_empty() {
                            let value = next_local(locals, span)?;
                            asm.bind_local();
                            self.guard_segment(asm, base, value, &reservations);
                        }
                        asm.call(Stdlib::EncodeRouteSegment);
                    } else {
                        asm.call(Stdlib::EncodeURIComponent);
                    }
                }
            }
            if i != 0 {
                asm.simple(Opcode::Concat);
            }
        }
        while *locals > base {
            asm.drop_local();
            *locals -= 1;
        }
        Ok(Ty::String)
    }

    // Check each conjunction at its last argument. Bound values let multiple
    // reservations inspect the same argument without evaluating it again.
    fn guard_segment(
        &mut self,
        asm: &mut Asm,
        base: u16,
        value: u16,
        rows: &[contract_types::routes::Reservation],
    ) {
        let mut ends = Vec::new();
        for row in rows {
            if row
                .last()
                .is_none_or(|(i, _)| *i != usize::from(value - base))
            {
                continue;
            }
            let mut conditions = Vec::new();
            for (i, literal) in row {
                let slot = base + *i as u16;
                asm.load_local(slot)
                    .str(self.b.str(literal))
                    .simple(exact_plan::Opcode::Eq);
                if slot != value {
                    let no = asm.label();
                    asm.jump_if_false(no);
                    conditions.push(no);
                }
            }
            for no in conditions.into_iter().rev() {
                let end = asm.label();
                asm.jump(end).place(no).bool(false).place(end);
            }
            // Empty has no URL spelling. The normal segment encoder
            // refuses the call before any navigation.
            let free = asm.label();
            let end = asm.label();
            asm.jump_if_false(free)
                .str(self.b.str(""))
                .jump(end)
                .place(free);
            ends.push(end);
        }
        asm.load_local(value);
        for end in ends.into_iter().rev() {
            asm.place(end);
        }
    }
}

/// A route's policy fields (LLP 1048.003 D5): `render=client|build|cached|
/// request`, undeclared `client`; `activate=idle|never|interaction`, inferred when
/// undeclared; `paint=settled|boot` (LLP 1048.005), undeclared `settled`. Each
/// value is a word, read by its spelling.
fn route_policy(
    row: &contract_syntax::RouteDecl,
) -> Result<
    (
        exact_plan::RenderPolicy,
        exact_plan::ActivatePolicy,
        exact_plan::PaintPolicy,
    ),
    LowerError,
> {
    use exact_plan::{ActivatePolicy, PaintPolicy, RenderPolicy};
    let mut render = RenderPolicy::Client;
    let mut activate = ActivatePolicy::Inferred;
    let mut paint = PaintPolicy::Settled;
    for field in &row.fields {
        let word = match &field.value {
            Expr::Ident(word, _) => word.as_str(),
            _ => "",
        };
        let refusal = match (field.name.as_str(), word) {
            ("render", "client") => {
                render = RenderPolicy::Client;
                continue;
            }
            ("render", "build") => {
                render = RenderPolicy::Build;
                continue;
            }
            ("render", "cached") => {
                render = RenderPolicy::Cached;
                continue;
            }
            ("render", "request") => {
                render = RenderPolicy::Request;
                continue;
            }
            ("activate", "idle") => {
                activate = ActivatePolicy::Idle;
                continue;
            }
            ("activate", "never") => {
                activate = ActivatePolicy::Never;
                continue;
            }
            ("activate", "interaction") => {
                activate = ActivatePolicy::Interaction;
                continue;
            }
            ("paint", "settled") => {
                paint = PaintPolicy::Settled;
                continue;
            }
            ("paint", "boot") => {
                paint = PaintPolicy::Boot;
                continue;
            }
            // Checked by types (`pages=`, `width=`, `minWidth=`, `minPane=`, `maxPane=`,
            // `empty=`, `pending=`, `window=`, `detents=`, `android.detents=`) or `scroll=`.
            (
                "pages" | "scroll" | "restore" | "detents" | ANDROID_DETENTS | "sizing" | "-exact-sheet-placement" | "undimmed" | "edgeAttached" | "scrollExpands" | "widthFollowsPreferredContentSize" | "width" | "minWidth" | "minPane" | "maxPane"
                | "empty" | "pending" | "window" | "handoff",
                _,
            ) => {
                continue;
            }
            ("render", _) => "`render` is a word: client, build, cached or request".to_owned(),
            ("activate", _) => "`activate` is a word: idle, never or interaction".to_owned(),
            ("paint", _) => "`paint` is a word: settled or boot".to_owned(),
            (other, _) => format!(
                "a route has no field `{other}`: it takes `render=`, `activate=`, `paint=`, `pages=`, `scroll=`, `restore=`, `detents=`, `{ANDROID_DETENTS}=`, `sizing=`, `-exact-sheet-placement=`, `undimmed=`, `edgeAttached=`, `scrollExpands=`, `widthFollowsPreferredContentSize=`, `width=`, `minWidth=`, `minPane=`, `maxPane=`, `empty=`, `pending=`, `handoff=`, or `window=`"
            ),
        };
        return err(
            "lower-route-field",
            format!("{refusal} (route `{}`)", row.name),
            field.span,
        );
    }
    // A parameterized route renders at build only the pages `pages=` lists
    // (LLP 1048.000 D2); `pages=` names pages a build or a server renders.
    let listed = row.fields.iter().any(|f| f.name == "pages");
    if render == RenderPolicy::Build
        && !listed
        && row.pattern.split('/').any(|s| s.starts_with(':'))
    {
        return err(
            "lower-route-field",
            format!(
                "route `{}` has parameters, so it renders at build only the pages `pages=source()` lists",
                row.name
            ),
            row.span,
        );
    }
    if listed && render == RenderPolicy::Client {
        return err(
            "lower-route-field",
            format!(
                "route `{}` renders on the client, so it has no pages to list: `pages=` goes with `render=build`, `cached` or `request`",
                row.name
            ),
            row.span,
        );
    }
    // A boot document is sent while a served page waits on its answers; a
    // page made at build, or on the client, waits on nothing a reader sees.
    if paint == PaintPolicy::Boot && !matches!(render, RenderPolicy::Cached | RenderPolicy::Request)
    {
        return err(
            "lower-route-field",
            format!(
                "route `{}` is not rendered per request, so it has no boot document to paint first: `paint=boot` goes with `render=cached` or `request`",
                row.name
            ),
            row.span,
        );
    }
    Ok((render, activate, paint))
}

/// A picker can return only to an action declared by this use of its screen.
pub(super) fn receiver(
    ex: &contract_syntax::Expanded,
    caller: usize,
    value: &Expr,
) -> Option<usize> {
    let Expr::Ident(name, _) = value else {
        return None;
    };
    let owner = ex.action_instances[caller];
    ex.root.actions.iter().enumerate().position(|(i, a)| {
        ex.action_instances[i] == owner && contract_syntax::inline::calls::shown(&a.name) == name
    })
}
