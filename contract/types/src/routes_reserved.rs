//! Which URLs a named route can construct under LLP 1212.002 D3.
use super::*;
use contract_syntax::{RouteDecl, RoutePathParamDecl, RouteRedirectDecl};
use exact_route::loc::{parts, plain_pattern};

pub(super) struct Pattern<'a> {
    path: &'a str,
    types: &'a [RoutePathParamDecl],
    pages: Option<&'a [String]>,
}

impl<'a> Pattern<'a> {
    pub(super) fn route(row: &'a RouteDecl, pages: Option<&'a [String]>) -> Self {
        Self {
            path: &row.pattern,
            types: &row.path_params,
            pages,
        }
    }

    pub(super) fn redirect(row: &'a RouteRedirectDecl) -> Self {
        Self {
            path: &row.from_pattern,
            types: &row.typed_params,
            pages: None,
        }
    }

    fn admits(&self, segment: &str, value: &str, file: &File) -> bool {
        let Some(name) = segment.strip_prefix(':') else {
            return segment == value;
        };
        self.pages
            .is_none_or(|pages| pages.iter().any(|p| p == value))
            && self
                .types
                .iter()
                .find(|p| p.name == name)
                .is_none_or(|p| validate_typed_param(value, &p.kind, file).is_ok())
    }

    pub(super) fn parts(&self) -> impl Iterator<Item = &str> {
        self.path.split('/').filter(|s| !s.is_empty())
    }

    fn overlaps(&self, other: &Self) -> bool {
        self.parts().count() == other.parts().count()
            && self
                .parts()
                .zip(other.parts())
                .all(|(a, b)| a.starts_with(':') || b.starts_with(':') || a == b)
    }

    fn shared_url(&self, other: &Self, file: &File) -> Option<String> {
        use exact_route::loc::url::web_path_key;
        let a = Pattern {
            path: &web_path_key(self.path, true)?,
            ..*self
        };
        let b = Pattern {
            path: &web_path_key(other.path, true)?,
            ..*other
        };
        a.overlaps(&b).then(|| a.example(&b, file))?
    }

    // Redirects must be structurally disjoint even when their types exclude
    // all common values. Cite a URL only if both domains admit it.
    pub(super) fn redirect_overlap(&self, other: &Self, file: &File) -> Option<String> {
        self.overlaps(other).then(|| {
            self.example(other, file).map_or_else(
                || "have overlapping patterns".into(),
                |url| format!("both match {url}"),
            )
        })
    }

    fn example(&self, other: &Self, file: &File) -> Option<String> {
        let mut path = String::new();
        for (a, b) in self.parts().zip(other.parts()) {
            let literals = [a, b];
            let enums = file
                .enums
                .iter()
                .flat_map(|e| e.variants.iter().map(|v| v.name.as_str()));
            let pages = [self.pages, other.pages]
                .into_iter()
                .flatten()
                .flatten()
                .map(String::as_str);
            let literal = literals.into_iter().filter(|s| !s.starts_with(':'));
            let value = literal
                .chain(["x", "0", "true", "false"])
                .chain(enums)
                .chain(pages)
                .find(|v| self.admits(a, v, file) && other.admits(b, v, file))?;
            path.push('/');
            if literals.contains(&value) {
                path.push_str(value);
            } else {
                path.push_str(&exact_route::encode_uri_component(value));
            }
        }
        Some(exact_route::canonical(&path))
    }
}

/// Diagnose the first offending pair without changing the row name in the
/// lookup error, which locates the later declaration in the source file.
pub fn conflict(file: &File, table: &exact_route::Table, later: &str) -> Option<String> {
    use contract_syntax::RouteParamKindAst;
    use exact_route::loc::{check_path_patterns, PathPattern};
    let ordered = |pair: &[PathPattern<'_>]| check_path_patterns(pair).is_ok();
    let typed = |r: &RouteDecl| {
        let mut params = r.path_params.iter();
        let param = params.find(|p| p.kind != RouteParamKindAst::Text)?;
        Some(format!(
            "{} takes :{} as {}",
            r.name, param.name, param.kind
        ))
    };
    let rows = &file.routes.as_ref()?.rows;
    let nonplain = rows
        .iter()
        .find(|r| !r.notfound && !plain_pattern(&r.pattern));
    let pages = |i: usize| {
        table
            .routes
            .get(i)
            .and_then(|r| r.allowed_values.as_deref())
    };
    for (i, row) in rows.iter().enumerate() {
        if row.notfound || row.name != later {
            continue;
        }
        for (j, first) in rows[..i].iter().enumerate().filter(|(_, r)| !r.notfound) {
            let a = Pattern::route(first, pages(j));
            let b = Pattern::route(row, pages(i));
            let origin = |r: &RouteDecl| {
                r.mount.map_or_else(
                    || r.name.clone(),
                    |at| format!("{} (declared at {} and mounted at {at})", r.name, r.span),
                )
            };
            let open = pages(i).is_none() && pages(j).is_none();
            let Some(url) = a.shared_url(&b, file) else {
                let taken = |by: &Pattern<'_>, from: &Pattern<'_>| {
                    Pattern { types: &[], ..*by }.shared_url(from, file)
                };
                let Some(url) = open.then(|| taken(&a, &b)).flatten() else {
                    continue;
                };
                let fix = if taken(&b, &a).is_none() {
                    format!("Declare {} first.", row.name)
                } else {
                    "Choose disjoint patterns.".into()
                };
                let (first, row) = (origin(first), origin(row));
                return Some(format!("{url} is an address of {row}, but {first} comes first and has the same shape. A route is chosen before its parameter types are read. {fix}"));
            };
            let pair = [first, row].map(|r| PathPattern {
                name: &r.name,
                pattern: &r.pattern,
                params: &[],
            });
            let captures = first.pattern.contains("/:") && row.pattern.contains("/:");
            let needs_plain = nonplain.filter(|_| captures);
            let typed = (captures && open)
                .then(|| typed(first).or_else(|| typed(row)))
                .flatten();
            if open && needs_plain.is_none() && typed.is_none() && ordered(&pair) {
                continue;
            }
            let fix = if let Some(offender) = needs_plain {
                format!("Overlapping capture routes need plain literal segments throughout the table. Use only ASCII letters, digits, -, ., _ or ~ in {} or choose disjoint patterns.", offender.name)
            } else if let Some(typed) = typed {
                format!("Two routes with parameters can share a URL only if all of these parameters are text, and {typed}. Choose disjoint patterns.")
            } else if open && ordered(&[pair[1], pair[0]]) {
                format!("Declare {} first. Of two routes that match one URL, the first in the table opens it.", row.name)
            } else {
                "Choose disjoint patterns.".into()
            };
            return Some(format!(
                "{} and {} both match {url}. {fix}",
                origin(first),
                origin(row)
            ));
        }
    }
    None
}

/// Positional arguments that must all equal their decoded literals to take a path.
pub type Reservation = Vec<(usize, String)>;

enum Constant {
    Number(f64),
    Text(String),
}

impl Constant {
    fn text(self) -> String {
        match self {
            Self::Number(n) => exact_num::js(n),
            Self::Text(s) => s,
        }
    }
}

fn constant(value: &Expr) -> Option<Constant> {
    use Constant::*;
    match value {
        Expr::Number(n, _) => Some(Number(*n)),
        Expr::Str(s, _) => Some(Text(s.clone())),
        Expr::Bool(b, _) => Some(Text(b.to_string())),
        Expr::Unary(UnOp::Neg, n, _) => match constant(n)? {
            Number(n) => Some(Number(-n)),
            _ => None,
        },
        Expr::Binary(BinOp::Add, a, b, _) => match (constant(a)?, constant(b)?) {
            (Number(a), Number(b)) => Some(Number(a + b)),
            (Text(a), Text(b)) => Some(Text(a + &b)),
            _ => None,
        },
        Expr::Template(parts, _) => parts
            .iter()
            .map(|p| match p {
                TemplatePart::Text(t) => Some(t.clone()),
                TemplatePart::Expr(e) => Some(constant(e)?.text()),
            })
            .collect::<Option<_>>()
            .map(Text),
        Expr::Ternary(test, yes, no, _) => {
            let choose = contract_syntax::class::eval_const_bool(test)?;
            constant(if choose { yes } else { no })
        }
        Expr::Typed(e, ..) => constant(e),
        _ => None,
    }
}

/// Earlier rows that could own this path given the arguments known at build time. A row with a
/// list of pages owns only those.
pub fn reservations(
    file: &File,
    table: &exact_route::Table,
    args: &[Expr],
    span: Span,
) -> Result<Vec<Reservation>, TypeError> {
    let [Expr::Str(name, _), values @ ..] = args else {
        return Ok(Vec::new());
    };
    let named = |r: &exact_route::Route| !r.notfound && &r.name == name;
    let Some(index) = table.routes.iter().position(named) else {
        return Ok(Vec::new());
    };
    let pattern = &table.routes[index].pattern;
    let literal = |part| exact_route::loc::decode_url(part, false);
    let mut result = Vec::new();
    'row: for earlier in &table.routes[..index] {
        if earlier.notfound || parts(&earlier.pattern).count() != parts(pattern).count() {
            continue;
        }
        let pages = earlier.allowed_values.as_deref();
        // Every way in which this row can take the path: the tests, and an example.
        let mut ways = vec![(Reservation::new(), String::new())];
        let mut input = values.iter().enumerate();
        for (part, other) in parts(pattern).zip(parts(&earlier.pattern)) {
            let capture = other.starts_with(':');
            let admits = |value: &str| match pages.filter(|_| capture) {
                Some(pages) => pages.iter().any(|page| page == value),
                None => capture || literal(other) == value,
            };
            let mut known = |text: &str| {
                for (_, path) in &mut ways {
                    path.push('/');
                    path.push_str(text);
                }
            };
            if !part.starts_with(':') {
                if !admits(&literal(part)) {
                    continue 'row;
                }
                known(part);
                continue;
            }
            let Some((i, value)) = input.next() else {
                continue 'row;
            };
            if let Some(value) = constant(value).map(Constant::text) {
                if !admits(&value) {
                    continue 'row;
                }
                known(&exact_route::encode_uri_component(&value));
            } else if capture && pages.is_none() {
                known("x");
            } else {
                let one = [literal(other)];
                let mut owned = pages.filter(|_| capture).unwrap_or(&one).to_vec();
                owned.retain(|value| capture_admits(file, name, part, value));
                ways = (ways.iter())
                    .flat_map(|(tests, path)| {
                        owned.iter().map(move |value| {
                            let mut tests = tests.clone();
                            tests.push((i, value.clone()));
                            let text = exact_route::encode_uri_component(value);
                            (tests, format!("{path}/{text}"))
                        })
                    })
                    .collect();
            }
        }
        if let Some((_, path)) = ways.iter().find(|(tests, _)| tests.is_empty()) {
            return err(
                "route-unknown",
                format!("path(\"{name}\", ...) opens another destination. {path} is reserved for {}. Choose a different path value.", earlier.name),
                span,
            );
        }
        result.extend(ways.into_iter().map(|(tests, _)| tests));
    }
    Ok(result)
}

/// Whether the type of this capture of a route, such as `:id`, admits `value`.
pub fn capture_admits(file: &File, route: &str, capture: &str, value: &str) -> bool {
    let mut rows = file.routes.iter().flat_map(|routes| &routes.rows);
    rows.find(|r| r.name == route)
        .is_none_or(|r| Pattern::route(r, None).admits(capture, value, file))
}

/// Whether a listed page has an address that an open route also takes. `admits` reads the type
/// that a route gives to a capture: `(route, capture, value)`.
pub fn shares_pages(table: &exact_route::Table, admits: impl Fn(&str, &str, &str) -> bool) -> bool {
    let literal = |part| exact_route::loc::decode_url(part, false);
    let rows = || table.routes.iter().filter(|r| !r.notfound);
    rows().any(|listed| {
        let Some(pages) = listed.allowed_values.as_deref().filter(|p| !p.is_empty()) else {
            return false;
        };
        rows().filter(|r| r.allowed_values.is_none()).any(|open| {
            let (a, b) = (&listed.pattern, &open.pattern);
            let takes = |part, value: &str| admits(&open.name, part, value);
            parts(a).count() == parts(b).count()
                && parts(a).zip(parts(b)).all(|(a, b)| {
                    match (a.starts_with(':'), b.starts_with(':')) {
                        (true, true) => pages.iter().any(|page| takes(b, page)),
                        (false, true) => takes(b, &literal(a)),
                        (true, false) => pages.contains(&literal(b)),
                        (false, false) => literal(a) == literal(b),
                    }
                })
        })
    })
}

/// The routes with the pages that each lists, once those have been evaluated.
pub fn listed_table(file: &File) -> Option<exact_route::Table> {
    let mut table = table(file.routes.as_ref()?);
    for route in &mut table.routes {
        route.allowed_values = file.route_static_pages(&route.name).map(<[_]>::to_vec);
    }
    Some(table)
}

/// The first two open rows that match one URL, with that URL and where the later one is.
/// With `captures`, only two rows with parameters count.
pub fn shared_urls(file: &File, captures: bool) -> Option<(Span, String)> {
    let open = |r: &&RouteDecl| {
        !r.notfound
            && file.route_static_pages(&r.name).is_none()
            && (!captures || r.pattern.contains("/:"))
    };
    let rows: Vec<_> = file.routes.as_ref()?.rows.iter().filter(open).collect();
    // Types can only separate patterns that share a URL without them.
    let untyped: Vec<_> = (rows.iter())
        .map(|r| exact_route::loc::PathPattern {
            name: &r.name,
            pattern: &r.pattern,
            params: &[],
        })
        .collect();
    if exact_route::loc::check_path_patterns(&untyped) == Ok(false) {
        return None;
    }
    rows.iter().enumerate().find_map(|(i, row)| {
        let pattern = Pattern::route(row, None);
        rows[..i].iter().find_map(|first| {
            let url = Pattern::route(first, None).shared_url(&pattern, file)?;
            let pair = format!("{} and {} both match {url}", first.name, row.name);
            Some((row.span, pair))
        })
    })
}

/// A named path becomes a string during lowering. Reject a call that could
/// produce a different destination before that name is lost.
pub fn check_reserved_paths(
    file: &File,
    table: &exact_route::Table,
    root: &Component,
) -> Result<(), TypeError> {
    let Some(routes) = &file.routes else {
        return Ok(());
    };
    if file.fns.iter().any(|f| f.name == "path") {
        return Ok(());
    }
    // Only the expanded outlet knows each relative call's name and captures.
    let bound = (!routes.fragments.is_empty())
        .then(|| component_expressions(std::iter::once(root)))
        .into_iter()
        .flatten()
        .filter(|e| matches!(e, Expr::Call(name, _, _) if name == "path"));
    for call in calls(file, "path").into_iter().chain(bound) {
        if let Expr::Call(_, args, span) = call {
            reservations(file, table, args, *span)?;
        }
    }
    Ok(())
}
