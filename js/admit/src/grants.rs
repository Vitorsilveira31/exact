//! Reads the `grants` export of an app entry without running the file.
use crate::GrantedCapabilities;
use oxc_ast::ast::{BinaryOperator, Declaration, Expression, Program, Statement};
use std::ops::Range;

const STATELESS_TIMER_ERROR: &str = "The `timers` grant is unavailable in stateless app calls. \
    Remove `timers` and replace `setTimeout` with `after(ms, action)` in a Contract task.";

/// Check grants for a stateless app entry. Keep the grant record available
/// to app code while removing it from the named source exports.
pub fn entry_source(
    path: &std::path::Path,
    text: &str,
    mut grants: GrantedCapabilities,
) -> Result<(String, GrantedCapabilities), GrantError> {
    if grants.timers {
        return Err(GrantError {
            range: 0..0,
            message: STATELESS_TIMER_ERROR,
        });
    }
    let export = grant_export(path, text, &mut grants)?;
    let mut source = text.to_owned();
    if let Some(start) = export.map(|e| e.range.start) {
        source.replace_range(start..start + "export".len(), "      ");
    }
    Ok((source, grants))
}

#[derive(Debug)]
pub struct GrantError {
    pub range: Range<usize>,
    pub message: &'static str,
}

impl GrantError {
    /// The one-based line and byte column in `text` where the declaration starts.
    pub fn position(&self, text: &str) -> (u32, u32) {
        let before = &text[..self.range.start];
        let line = before.matches('\n').count() as u32 + 1;
        (line, before.rsplit('\n').next().unwrap().len() as u32 + 1)
    }

    /// The refusal after its place in `file`, whose source is `text`.
    pub fn located(&self, file: &str, text: &str) -> String {
        let (line, col) = self.position(text);
        format!("{file}:{line}:{col}: {}", self.message)
    }
}

const COMPUTED_GRANTS: &str = "declare grants as a standalone export const grants = '…'. A build reads \
    its value from strings, joined with a template, `+` or `['…', '…'].join('\\n')`, and from string \
    constants declared above it in the same file. It does not call other functions or read other files.";

/// The value of an expression at `start`, made only of strings that this file fixes above it.
/// A `join` counts only `in_place`, because the web build takes no call in another constant.
fn constant_string(
    program: &Program<'_>,
    value: &Expression<'_>,
    start: u32,
    in_place: bool,
) -> Option<String> {
    let read = |value| constant_string(program, value, start, in_place);
    match value.get_inner_expression() {
        Expression::StringLiteral(s) => s.value.as_str().map(str::to_owned),
        Expression::TemplateLiteral(t) => {
            let mut text = String::new();
            for (i, part) in t.quasis.iter().enumerate() {
                text.push_str(part.value.cooked.as_ref()?.as_str()?);
                if let Some(value) = t.expressions.get(i) {
                    text.push_str(&read(value)?);
                }
            }
            Some(text)
        }
        Expression::BinaryExpression(sum) if sum.operator == BinaryOperator::Addition => {
            Some(read(&sum.left)? + &read(&sum.right)?)
        }
        Expression::Identifier(name) => {
            let (value, start) = constant_above(program, &name.name, start)?;
            constant_string(program, value, start, false)
        }
        Expression::CallExpression(call) if in_place && !call.optional => {
            let Expression::StaticMemberExpression(join) = &call.callee else {
                return None;
            };
            let Expression::ArrayExpression(list) = join.object.get_inner_expression() else {
                return None;
            };
            if join.optional || join.property.name != "join" {
                return None;
            }
            let separator = match call.arguments.as_slice() {
                [] => ",".into(),
                [separator] => read(separator.as_expression()?)?,
                _ => return None,
            };
            let parts = list.elements.iter().map(|part| read(part.as_expression()?));
            Some(parts.collect::<Option<Vec<_>>>()?.join(&separator))
        }
        _ => None,
    }
}

/// The value and start of the top-level constant `name`, if it is declared before `start`.
fn constant_above<'a>(
    program: &'a Program<'a>,
    name: &str,
    start: u32,
) -> Option<(&'a Expression<'a>, u32)> {
    program.body.iter().find_map(|stmt| {
        let var = match stmt {
            Statement::VariableDeclaration(var) => var,
            Statement::ExportDeclaration(export) => match &export.declaration {
                Declaration::VariableDeclaration(var) => var,
                _ => return None,
            },
            _ => return None,
        };
        let mut found = var.declarations.iter().filter(|_| var.kind.is_const());
        let found = found
            .find(|d| d.id.get_identifier_name().is_some_and(|id| id == name))
            .filter(|d| d.span.start < start)?;
        Some((found.init.as_ref()?, found.span.start))
    })
}

/// Check the same declaration without rewriting the entry or invoking the TypeScript tools.
pub fn check_app_grants(text: &str) -> Result<Option<GrantExport>, GrantError> {
    grant_export("app.ts".as_ref(), text, &mut GrantedCapabilities::default())
}

fn grant_export(
    path: &std::path::Path,
    text: &str,
    grants: &mut GrantedCapabilities,
) -> Result<Option<GrantExport>, GrantError> {
    if !text.contains("grants") && !text.as_bytes().contains(&b'\\') {
        return Ok(None);
    }
    use oxc_allocator::Allocator;
    use oxc_parser::Parser;
    use oxc_span::SourceType;

    let arena = Allocator::default();
    let ty = SourceType::from_path(path).unwrap_or_else(|_| SourceType::ts());
    let parsed = Parser::new(&arena, text, ty).parse();
    app_grant_export(&parsed.program, grants)
}

#[derive(Debug)]
pub struct GrantExport {
    pub range: Range<usize>,
    /// Only the app plan can say whether another consumer needs these lines.
    pub fetch: Vec<String>,
    /// The `fs.read` lines, for `exactBodyFrom`.
    pub files: Vec<String>,
    /// The `fs.write` lines, for `exactBodyTo`.
    pub write_files: Vec<String>,
    pub secrets: Vec<String>,
    /// The `net.websocket` lines, for the `WebSocket` of a session actor.
    pub sockets: Vec<String>,
    /// Every line, for a host that reads more than the fetch grants.
    pub lines: String,
}

/// Read the same grant declaration when the compiler already parsed the entry for imports.
pub fn app_grant_export(
    program: &Program<'_>,
    grants: &mut GrantedCapabilities,
) -> Result<Option<GrantExport>, GrantError> {
    for stmt in &program.body {
        let Statement::ExportDeclaration(export) = stmt else {
            continue;
        };
        let Declaration::VariableDeclaration(var) = &export.declaration else {
            continue;
        };
        if !var
            .declarations
            .iter()
            .any(|d| d.id.get_identifier_name().is_some_and(|id| id == "grants"))
        {
            continue;
        }
        let error = |message| GrantError {
            range: export.span.start as usize..export.span.end as usize,
            message,
        };
        let literal = match var.declarations.as_slice() {
            [d] if var.kind.is_const() => d
                .init
                .as_ref()
                .and_then(|init| constant_string(program, init, d.span.start, true)),
            _ => None,
        }
        .ok_or_else(|| error(COMPUTED_GRANTS))?;
        let mut fetch = Vec::new();
        let mut files = Vec::new();
        let mut write_files = Vec::new();
        let mut secrets = Vec::new();
        let mut sockets = Vec::new();
        for line in literal.lines().map(str::trim) {
            let kind = line.split_whitespace().next();
            match line {
                "clock" => grants.clock = true,
                "timers" => return Err(error(STATELESS_TIMER_ERROR)),
                "crypto.random" => grants.crypto_random = true,
                _ if kind == Some("net.fetch") => fetch.push(line.to_owned()),
                _ if kind == Some("net.websocket") => sockets.push(line.to_owned()),
                _ if kind == Some("fs.read") => files.push(line.to_owned()),
                _ if kind == Some("fs.write") => write_files.push(line.to_owned()),
                _ if matches!(kind, Some("secret.keep" | "secret.hold")) => {
                    secrets.push(line.to_owned())
                }
                _ if kind == Some("sqlite.open") => {
                    return Err(error(
                        "Named TypeScript sources receive only their Contract arguments and have no SQLite provider. Remove `sqlite.open` from `grants`.",
                    ));
                }
                _ => {}
            }
        }
        return Ok(Some(GrantExport {
            range: export.span.start as usize..export.span.end as usize,
            fetch,
            files,
            write_files,
            secrets,
            sockets,
            lines: literal,
        }));
    }
    Ok(None)
}
