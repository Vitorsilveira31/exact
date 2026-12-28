//! Names that no scope declares in the JavaScript of the app's own modules.
//!
//! A window and a worker have a `name` of their own, so a bare `name` where the helper of that name
//! is out of scope raises no error. Every finding is a warning, because a script that this check
//! does not read can define a global.

use crate::{sources::line_span, CompileError};
use oxc_ast::ast::{Expression, UnaryOperator};
use oxc_ast::AstKind;
use oxc_semantic::SemanticBuilder;
use oxc_span::{GetSpan, SourceType, Span};
use std::collections::{BTreeMap, BTreeSet};
use std::path::{Path, PathBuf};

/// What a window, a worker or a worklet defines, from TypeScript's library declarations and
/// Chrome's global objects, and what a bundler supplies.
const GLOBALS: &str = include_str!("module_scripts_globals.txt");

/// Globals whose bare use almost always means a local name that is out of scope.
const MISTAKEN: &[&str] = &[
    "name", "event", "status", "length", "top", "parent", "origin", "closed",
];

/// A larger file is a library, not source that the app's author wrote.
const MAX_BYTES: u64 = 512 * 1024;

/// Checks each script in the app's `modules` directory.
pub(crate) fn check(app: &Path) -> Vec<CompileError> {
    let mut files = Vec::new();
    collect(&app.join("modules"), true, &mut files);
    files.sort();
    let mut found = Vec::new();
    for file in files {
        if let Ok(text) = std::fs::read_to_string(&file) {
            // A folder above the app can be named `web` too.
            let place = file.strip_prefix(app).unwrap_or(&file);
            for (id, message, span) in findings(place, &text) {
                found.push(CompileError {
                    pass: "warning",
                    id: id.into(),
                    message,
                    span,
                    file: Some(file.clone().into()),
                    related: Box::new([]),
                });
            }
        }
    }
    found
}

/// A module's folder can be a link. A link inside it is not followed.
fn collect(directory: &Path, top: bool, files: &mut Vec<PathBuf>) {
    for entry in std::fs::read_dir(directory).into_iter().flatten().flatten() {
        let (path, name) = (entry.path(), entry.file_name());
        let name = name.to_string_lossy();
        let Ok(kind) = entry.file_type() else {
            continue;
        };
        if kind.is_dir() || (top && path.is_dir()) {
            if !name.starts_with('.') && !matches!(&*name, "node_modules" | "build" | "tests") {
                collect(&path, false, files);
            }
        } else if kind.is_file()
            && [".js", ".mjs", ".ts", ".mts"]
                .iter()
                .any(|end| name.ends_with(end))
            && ![".d.", ".min.", ".test."]
                .iter()
                .any(|part| name.contains(part))
            && entry.metadata().is_ok_and(|data| data.len() <= MAX_BYTES)
        {
            files.push(path);
        }
    }
}

/// A program held as text, as a worker or a native engine receives it.
struct Held {
    text: String,
    literal: Span,
    /// The text stands in the file as written, so each place in it is a place in the file.
    verbatim: bool,
}

#[derive(Default)]
struct Script {
    /// The first use of each name that no scope declares.
    unresolved: BTreeMap<String, Span>,
    declared: BTreeMap<String, Span>,
    /// Names that `typeof` tests, or that the script reaches through the global object.
    expected: BTreeSet<String>,
    held: Vec<Held>,
    has_function: bool,
    /// Node runs this file, or another file declares its globals.
    foreign: bool,
}

fn read(text: &str, kind: SourceType) -> Option<Script> {
    let arena = oxc_allocator::Allocator::default();
    let parsed = oxc_parser::Parser::new(&arena, text, kind).parse();
    if parsed.diagnostics.has_errors() {
        return None;
    }
    let semantic = SemanticBuilder::new()
        .with_build_nodes(true)
        .build(&parsed.program)
        .semantic;
    let (scopes, nodes) = (semantic.scoping(), semantic.nodes());
    let mut script = Script {
        foreign: text.contains("/// <reference"),
        ..Default::default()
    };
    for (name, uses) in scopes.root_unresolved_references() {
        let values = uses.iter().map(|id| scopes.get_reference(*id));
        let spans = values
            .filter(|used| used.is_value())
            .map(|used| nodes.kind(used.node_id()).span());
        if let Some(first) = spans.min_by_key(|span| span.start) {
            script.unresolved.insert(name.to_string(), first);
        }
    }
    for symbol in scopes.symbol_ids() {
        let name = scopes.symbol_name(symbol).to_owned();
        let span = scopes.symbol_span(symbol);
        script.declared.entry(name).or_insert(span);
    }
    for node in nodes.iter() {
        match node.kind() {
            AstKind::UnaryExpression(unary) if unary.operator == UnaryOperator::Typeof => {
                if let Expression::Identifier(id) = &unary.argument {
                    script.expected.insert(id.name.to_string());
                }
            }
            AstKind::StaticMemberExpression(member) => {
                if matches!(&member.object, Expression::Identifier(id)
                    if matches!(id.name.as_str(), "globalThis" | "window" | "self"))
                {
                    script.expected.insert(member.property.name.to_string());
                }
            }
            AstKind::ImportDeclaration(import) => {
                script.foreign |= import.source.value.starts_with("node:");
            }
            AstKind::StringLiteral(literal) => {
                let text = literal.value.as_str().filter(|text| text.contains('\n'));
                script.held.extend(text.map(|text| Held {
                    text: text.to_owned(),
                    literal: literal.span,
                    verbatim: false,
                }));
            }
            AstKind::TemplateLiteral(literal) if literal.expressions.is_empty() => {
                let value = &literal.quasis[0].value;
                let text = value.cooked.as_ref().and_then(|text| text.as_str());
                script.held.extend(text.map(|text| Held {
                    text: text.to_owned(),
                    literal: literal.span,
                    verbatim: text == value.raw.as_str(),
                }));
            }
            AstKind::Function(_) | AstKind::ArrowFunctionExpression(_) => {
                script.has_function = true;
            }
            _ => {}
        }
    }
    Some(script)
}

type Finding = (&'static str, String, contract_syntax::Span);

fn findings(file: &Path, text: &str) -> Vec<Finding> {
    let kind = SourceType::from_path(file).unwrap_or_else(|_| SourceType::mjs());
    let Some(script) = read(text, kind) else {
        return Vec::new();
    };
    // A native host defines globals of its own for a script that it evaluates.
    let browser = !script.foreign && file.components().any(|part| part.as_os_str() == "web");
    let known: BTreeSet<&str> = GLOBALS.split_whitespace().collect();
    let mut found = Vec::new();
    for (name, &used) in &script.unresolved {
        let elsewhere = elsewhere(&script, name, text, 0);
        let span = line_span(text, used);
        if MISTAKEN.contains(&name.as_str()) {
            found.push(mistaken(name, "", &elsewhere, span));
        } else if browser && !script.expected.contains(name) && !known.contains(name.as_str()) {
            found.push((
                "module-name-undeclared",
                format!(
                    "nothing in scope declares `{name}`, and a browser has no global `{name}`, so this throws a ReferenceError when it runs{elsewhere}. Declare or import it, or write `globalThis.{name}` if another script defines it"
                ),
                span,
            ));
        }
    }
    // Another part of a held program can declare what this part lacks, so only the names that
    // hide a mistake are reported there.
    for held in &script.held {
        let Some(inner) = read(&held.text, SourceType::script()).filter(|s| s.has_function) else {
            continue;
        };
        let literal = line_span(text, held.literal);
        let above = if held.verbatim { literal.line - 1 } else { 0 };
        for (name, &used) in &inner.unresolved {
            if !MISTAKEN.contains(&name.as_str()) {
                continue;
            }
            let elsewhere = elsewhere(&inner, name, &held.text, above);
            let line = line_span(&held.text, used).line;
            let place = format!("in line {line} of the script that this string holds, ");
            found.push(if held.verbatim {
                let start = held.literal.start + 1;
                let used = Span::new(start + used.start, start + used.end);
                mistaken(name, "", &elsewhere, line_span(text, used))
            } else {
                mistaken(name, &place, &elsewhere, literal)
            });
        }
    }
    found
}

/// Where another scope declares `name`, with `above` lines before the text.
fn elsewhere(script: &Script, name: &str, text: &str, above: u32) -> String {
    script.declared.get(name).map_or_else(String::new, |&at| {
        let line = line_span(text, at).line + above;
        format!(" (the `{name}` that line {line} declares is out of scope here)")
    })
}

fn mistaken(name: &str, place: &str, elsewhere: &str, span: contract_syntax::Span) -> Finding {
    (
        "module-name-global",
        format!(
            "{place}nothing in scope declares `{name}`, so this reads the global `{name}` of the window or worker{elsewhere}. Declare or import the `{name}` you mean, or write `globalThis.{name}` for the global"
        ),
        span,
    )
}

#[cfg(test)]
#[path = "module_scripts_tests.rs"]
mod tests;
