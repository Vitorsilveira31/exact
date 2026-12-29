//! Admission for the stateless kept-secret import (LLP 1172.009.000 D2).
use crate::locals::binding;
use oxc_ast::{ast::*, AstKind};
use oxc_semantic::{Semantic, SemanticBuilder, SymbolId};
use oxc_span::{GetSpan, Span};
use std::collections::{BTreeMap, BTreeSet, HashMap};

pub const IMPORT: &str = "exact:secrets";

/// A value that reaches `exact:secrets`: one of its functions, or the object of a module
/// that forwards one. Modules can import each other, so an object is its module's number.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Value {
    Function,
    Module(usize),
}

/// What a module exports from `exact:secrets`, by exported name.
pub type Forwarded = BTreeMap<String, Value>;

/// The number of `exact:secrets` itself in every module table.
const SECRETS: usize = 0;

/// What the local modules around one file forward.
pub struct Links<'t> {
    /// The number of the module behind each local import specifier of the file.
    pub files: &'t BTreeMap<String, usize>,
    /// What each module forwards, by number. It starts with [`functions`].
    pub modules: &'t [Forwarded],
}

impl Links<'_> {
    fn module(&self, source: &str) -> Option<usize> {
        if source == IMPORT {
            return Some(SECRETS);
        }
        let id = *self.files.get(source)?;
        (!self.modules[id].is_empty()).then_some(id)
    }

    /// A computed name can be any function of `exact:secrets`. Another module can also hold
    /// functions of its own, so there it says nothing.
    fn member(&self, module: usize, name: Option<&str>) -> Option<Value> {
        match name {
            Some(name) => self.modules[module].get(name).copied(),
            None => (module == SECRETS).then_some(Value::Function),
        }
    }
}

/// A refused call, with the literal name when the refusal is about one call.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Refusal<At> {
    pub id: &'static str,
    pub message: String,
    pub at: At,
    pub name: Option<String>,
}

/// The exports of `exact:secrets`.
pub fn functions() -> Forwarded {
    ["read", "write", "remove"]
        .map(|name| (name.to_owned(), Value::Function))
        .into()
}

/// A reserved name remains available to the account door under its own grant.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Reservations {
    pub auth: Option<String>,
    pub headers: BTreeSet<String>,
}

impl Reservations {
    fn refusal(&self, name: &str, lines: &[String]) -> Option<(&'static str, &'static str)> {
        if self.headers.contains(name) {
            return Some(("secret-name-header", "reserved by a request header"));
        }
        if self.auth.as_deref() == Some(name) {
            return Some(("secret-name-auth", "reserved by app.json auth.secret"));
        }
        for line in lines {
            let mut words = line.split_whitespace();
            let kind = words.next();
            if words.next() == Some(name) {
                return (kind != Some("secret.keep"))
                    .then_some(("secret-name-held", "held for one launch by secret.hold"));
            }
        }
        Some(("secret-name-missing", "missing a secret.keep grant"))
    }

    /// Only eligible lines may cross into the signed artifact. `calls` lists the literal
    /// names of the whole app, and a refusal of the grants is reported at `site`.
    pub fn admit<At>(
        &self,
        lines: &[String],
        site: At,
        calls: impl IntoIterator<Item = (String, At)>,
    ) -> Result<Vec<String>, Refusal<At>> {
        let grants = |message, at| Refusal {
            id: "contract-ts-grants",
            message,
            at,
            name: None,
        };
        let kept = match self.eligible(lines) {
            Ok(kept) => kept,
            Err(why) => return Err(grants(why, site)),
        };
        for (name, at) in calls {
            if let Some((id, reason)) = self.refusal(&name, lines) {
                let message = format!(
                    "`{name}` is {reason}. Use a separate name with its own `secret.keep` grant."
                );
                return Err(Refusal {
                    id,
                    message,
                    at,
                    name: Some(name),
                });
            }
        }
        if kept.is_empty() {
            let why = "Declare a separate `secret.keep` name for `exact:secrets` in app.ts.";
            return Err(grants(why.into(), site));
        }
        Ok(kept)
    }

    fn eligible(&self, lines: &[String]) -> Result<Vec<String>, String> {
        let mut names = BTreeSet::new();
        let mut kept = Vec::new();
        for line in lines {
            let mut words = line.split_whitespace();
            let kind = words.next();
            if kind == Some("secret.hold") {
                exact_grants::process::validate(line)?;
            } else {
                exact_grants::GrantSet::parse(line)?;
            }
            let name = words.next().ok_or("Give each secret grant a name.")?;
            if !names.insert(name) {
                return Err(format!("Declare only one secret grant for `{name}`."));
            }
            if kind == Some("secret.keep")
                && !self.headers.contains(name)
                && self.auth.as_deref() != Some(name)
            {
                kept.push(line.clone());
            }
        }
        Ok(kept)
    }
}

/// The iOS account worker has a store but cannot present a prompt (LLP 1172.009.000 D5).
pub fn secret_store(host: &str, collection: bool) -> &str {
    if host == "ios" && collection {
        "An iOS app with a collection"
    } else {
        host
    }
}

/// Why `host` refuses the `kept` lines for a presence policy its store does not apply
/// (LLP 1172.009.000 D5). The iOS Keychain store applies the four policies and
/// `apple.accessible`, but not `optional` or another device's approval; the other stores apply
/// none yet.
pub fn unapplied_policy(host: &str, kept: &[String]) -> Option<String> {
    kept.iter().find_map(|line| {
        let mut words = line.split_whitespace().skip(1);
        let name = words.next()?;
        let words: Vec<&str> = words.collect();
        let policy = *words.first()?;
        if host == "ios" {
            let presence = exact_grants::presence_words(&words).ok().flatten()?;
            let word = exact_grants::apple_unapplied(&presence)?;
            return Some(format!(
                "{host} cannot apply `{word}` in the `{policy}` policy of `{name}` yet. Remove \
                 `{word}` from its `secret.keep` grant."
            ));
        }
        Some(format!(
            "{host} cannot apply the `{policy}` policy of `{name}` yet. Remove the policy from \
             its `secret.keep` grant."
        ))
    })
}

/// The symbols of one file that reach `exact:secrets`. Following symbols, not names,
/// keeps a shadowing parameter from triggering a refusal.
struct Values<'s, 'a> {
    sem: &'s Semantic<'a>,
    links: &'s Links<'s>,
    symbols: HashMap<SymbolId, Value>,
}

impl<'s, 'a> Values<'s, 'a> {
    fn new(program: &Program<'a>, sem: &'s Semantic<'a>, links: &'s Links<'s>) -> Self {
        let mut values = Self {
            sem,
            links,
            symbols: HashMap::new(),
        };
        for stmt in &program.body {
            let Statement::ImportDeclaration(import) = stmt else {
                continue;
            };
            if import.import_kind.is_type() {
                continue;
            }
            let Some(module) = import.source.value.as_str().and_then(|s| links.module(s)) else {
                continue;
            };
            for spec in import.specifiers.iter().flatten() {
                let (symbol, value) = match spec {
                    ImportDeclarationSpecifier::ImportSpecifier(row) => {
                        if row.import_kind.is_type() {
                            continue;
                        }
                        let name = row.imported.name();
                        let value = links.member(module, Some(name.as_str()));
                        (row.local.symbol_id.get(), value)
                    }
                    ImportDeclarationSpecifier::ImportDefaultSpecifier(row) => {
                        let value = links.member(module, Some("default"));
                        (row.local.symbol_id.get(), value)
                    }
                    ImportDeclarationSpecifier::ImportNamespaceSpecifier(row) => {
                        (row.local.symbol_id.get(), Some(Value::Module(module)))
                    }
                };
                if let (Some(symbol), Some(value)) = (symbol, value) {
                    values.symbols.insert(symbol, value);
                }
            }
        }
        if !values.symbols.is_empty() {
            values.follow_declarations();
        }
        values
    }

    /// Aliases and destructured members, such as `const { read } = keys`, until no
    /// declaration reaches a new symbol.
    fn follow_declarations(&mut self) {
        let declarators: Vec<&'s VariableDeclarator<'a>> = self
            .sem
            .nodes()
            .iter()
            .filter_map(|node| match node.kind() {
                AstKind::VariableDeclarator(d) => Some(d),
                _ => None,
            })
            .collect();
        for _ in 0..=declarators.len() {
            let mut changed = false;
            for declarator in &declarators {
                let Some(value) = declarator.init.as_ref().and_then(|e| self.eval(e)) else {
                    continue;
                };
                changed |= self.bind(&declarator.id, value);
            }
            if !changed {
                break;
            }
        }
    }

    fn bind(&mut self, pattern: &BindingPattern<'a>, value: Value) -> bool {
        match pattern {
            BindingPattern::BindingIdentifier(id) => {
                // A variable that is assigned again can hold another function by then.
                let scopes = self.sem.scoping();
                id.symbol_id.get().is_some_and(|symbol| {
                    !scopes.symbol_is_mutated(symbol)
                        && scopes.symbol_redeclarations(symbol).is_empty()
                        && self.symbols.insert(symbol, value) != Some(value)
                })
            }
            BindingPattern::AssignmentPattern(pattern) => self.bind(&pattern.left, value),
            BindingPattern::ObjectPattern(pattern) => {
                let Value::Module(module) = value else {
                    return false;
                };
                let mut changed = false;
                for property in &pattern.properties {
                    let name = property.key.static_name();
                    let name = name.as_ref().and_then(|n| n.as_str());
                    if let Some(value) = self.links.member(module, name) {
                        changed |= self.bind(&property.value, value);
                    }
                }
                if let Some(rest) = &pattern.rest {
                    changed |= self.bind(&rest.argument, value);
                }
                changed
            }
            BindingPattern::ArrayPattern(_) => false,
        }
    }

    fn eval(&self, expr: &Expression<'a>) -> Option<Value> {
        match expr.get_inner_expression() {
            Expression::ChainExpression(chain) => match &chain.expression {
                ChainElement::TSNonNullExpression(inner) => self.eval(&inner.expression),
                ChainElement::CallExpression(_) => None,
                element => self.member(element.as_member_expression()?),
            },
            inner => match inner.as_member_expression() {
                Some(member) => self.member(member),
                None => self.symbols.get(&binding(self.sem, inner)?).copied(),
            },
        }
    }

    fn member(&self, member: &MemberExpression<'a>) -> Option<Value> {
        let Value::Module(module) = self.eval(member.object())? else {
            return None;
        };
        let name = member.static_property_name();
        self.links.member(module, name.and_then(|n| n.as_str()))
    }

    fn reference(&self, name: &ModuleExportName<'a>) -> Option<Value> {
        let ModuleExportName::IdentifierReference(id) = name else {
            return None;
        };
        let symbol = self
            .sem
            .scoping()
            .get_reference(id.reference_id.get()?)
            .symbol_id()?;
        self.symbols.get(&symbol).copied()
    }
}

/// Each literal name passed to a function that reaches `exact:secrets`, with its span.
pub fn calls<'a>(program: &'a Program<'a>, links: &Links<'_>) -> Vec<(String, Span)> {
    let built = SemanticBuilder::new().with_build_nodes(true).build(program);
    let values = Values::new(program, &built.semantic, links);
    if values.symbols.is_empty() {
        return Vec::new();
    }
    built
        .semantic
        .nodes()
        .iter()
        .filter_map(|node| {
            let AstKind::CallExpression(call) = node.kind() else {
                return None;
            };
            if values.eval(&call.callee) != Some(Value::Function) {
                return None;
            }
            let arg = call
                .arguments
                .first()?
                .as_expression()?
                .get_inner_expression();
            let name = match arg {
                Expression::StringLiteral(s) => s.value.as_str()?,
                Expression::TemplateLiteral(t) if t.expressions.is_empty() => {
                    t.quasis.first()?.value.cooked.as_ref()?.as_str()?
                }
                _ => return None,
            };
            Some((name.to_owned(), arg.span()))
        })
        .collect()
}

/// What this module exports from `exact:secrets`, given what its own imports forward.
pub fn forwarded<'a>(program: &'a Program<'a>, links: &Links<'_>) -> Forwarded {
    let built = SemanticBuilder::new().with_build_nodes(true).build(program);
    let values = Values::new(program, &built.semantic, links);
    let module = |source: &StringLiteral<'_>| links.module(source.value.as_str()?);
    // A name that the module exports itself hides the same name of an `export *`.
    let mut own = BTreeMap::<String, Option<Value>>::new();
    let mut stars = Forwarded::new();
    for stmt in &program.body {
        match stmt {
            Statement::ExportFromDeclaration(e) if !e.export_kind.is_type() => {
                let module = module(&e.source);
                for spec in e.specifiers.iter().filter(|s| !s.export_kind.is_type()) {
                    let value =
                        module.and_then(|m| links.member(m, Some(spec.local.name().as_str())));
                    own.insert(spec.exported.name().as_str().to_owned(), value);
                }
            }
            Statement::ExportNamedDeclaration(e) if !e.export_kind.is_type() => {
                for spec in e.specifiers.iter().filter(|s| !s.export_kind.is_type()) {
                    let ExportSpecifier {
                        local, exported, ..
                    } = spec;
                    let value = values.reference(local);
                    own.insert(exported.name().as_str().to_owned(), value);
                }
            }
            Statement::ExportDeclaration(e) => match &e.declaration {
                Declaration::VariableDeclaration(d) => {
                    let ids = d.declarations.iter();
                    for id in ids.flat_map(|d| d.id.get_binding_identifiers()) {
                        let value = id.symbol_id.get().and_then(|s| values.symbols.get(&s));
                        own.insert(id.name.as_str().to_owned(), value.copied());
                    }
                }
                declared => {
                    let id = declared.id();
                    own.extend(id.map(|id| (id.name.as_str().to_owned(), None)));
                }
            },
            Statement::ExportAllDeclaration(e) if !e.export_kind.is_type() => {
                let module = module(&e.source);
                if let Some(name) = &e.exported {
                    own.insert(name.name().as_str().to_owned(), module.map(Value::Module));
                } else if let Some(module) = module {
                    let names = links.modules[module].iter();
                    let names = names.filter(|(name, _)| *name != "default");
                    stars.extend(names.map(|(name, value)| (name.clone(), *value)));
                }
            }
            Statement::ExportDefaultDeclaration(e) => {
                let value = e.declaration.as_expression().and_then(|x| values.eval(x));
                own.insert("default".to_owned(), value);
            }
            _ => {}
        }
    }
    stars.retain(|name, _| !own.contains_key(name));
    stars.extend(
        own.into_iter()
            .filter_map(|(name, value)| Some((name, value?))),
    );
    stars
}

#[cfg(test)]
mod tests {
    use super::*;
    use oxc_allocator::Allocator;

    fn with_program<T>(src: &str, f: impl for<'a> FnOnce(&'a Program<'a>) -> T) -> T {
        let arena = Allocator::default();
        let parsed = oxc_parser::Parser::new(&arena, src, oxc_span::SourceType::ts()).parse();
        assert!(
            parsed.diagnostics.is_empty(),
            "{src}: {:?}",
            parsed.diagnostics
        );
        let program = arena.alloc(parsed.program);
        f(program)
    }

    /// Runs `f` where each file specifier leads to a module that forwards these names.
    fn with_links<T>(files: &[(&str, &[(&str, Value)])], f: impl FnOnce(&Links<'_>) -> T) -> T {
        let mut modules = vec![functions()];
        modules.extend(files.iter().map(|(_, names)| {
            let names = names.iter();
            names
                .map(|(name, value)| (name.to_string(), *value))
                .collect()
        }));
        let files = files
            .iter()
            .map(|(spec, _)| spec.to_string())
            .zip(1..)
            .collect();
        f(&Links {
            files: &files,
            modules: &modules,
        })
    }

    fn names(src: &str, files: &[(&str, &[(&str, Value)])]) -> Vec<String> {
        with_links(files, |links| {
            with_program(src, |program| {
                let calls = calls(program, links).into_iter();
                calls.map(|(name, _)| name).collect()
            })
        })
    }

    fn exports(src: &str, files: &[(&str, &[(&str, Value)])]) -> Forwarded {
        with_links(files, |links| {
            with_program(src, |program| forwarded(program, links))
        })
    }

    #[test]
    fn optional_destructured_and_asserted_calls_are_checked() {
        for src in [
            r#"import * as keys from "exact:secrets"; keys?.read("a");"#,
            r#"import * as keys from "exact:secrets"; keys.read?.("a");"#,
            r#"import * as keys from "exact:secrets"; (keys?.read)("a");"#,
            r#"import * as keys from "exact:secrets"; keys?.["read"]("a");"#,
            r#"import * as keys from "exact:secrets"; keys!.read("a");"#,
            r#"import { read } from "exact:secrets"; read!("a");"#,
            r#"import { read } from "exact:secrets"; read?.("a");"#,
            r#"import * as keys from "exact:secrets"; const { read } = keys; read("a");"#,
            r#"import * as keys from "exact:secrets"; const { read: r = null } = keys; r("a");"#,
            r#"import * as keys from "exact:secrets"; const { ...rest } = keys; rest.read("a");"#,
            r#"import * as keys from "exact:secrets"; const k = keys; const { write } = k; write("a", "");"#,
            r#"import * as keys from "exact:secrets"; const r = keys.remove; r(`a`);"#,
            r#"import { read as get } from "exact:secrets"; const g = get; g("a");"#,
        ] {
            assert_eq!(names(src, &[]), ["a"], "{src}");
        }
    }

    #[test]
    fn shadowed_and_unrelated_calls_are_not_checked() {
        for src in [
            r#"import { read } from "exact:secrets"; function f(read: Function) { read("a"); }"#,
            r#"import * as keys from "exact:secrets"; function f(keys: any) { keys.read("a"); }"#,
            r#"import * as keys from "exact:secrets"; function f({ read }: any) { read("a"); }"#,
            r#"import type { read } from "exact:secrets"; read("a");"#,
            r#"import * as keys from "./other"; keys.read("a");"#,
            r#"import * as keys from "exact:secrets"; keys.read(name);"#,
            r#"import { read } from "exact:secrets"; let get = read; get = other; get("a");"#,
            r#"import { read } from "exact:secrets"; var get = read; var get = other; get("a");"#,
        ] {
            assert!(names(src, &[]).is_empty(), "{src}");
        }
    }

    #[test]
    fn re_exported_functions_and_namespaces_are_followed() {
        for (src, expected) in [
            (
                r#"export { read, write as put } from "exact:secrets";"#,
                vec!["put", "read"],
            ),
            (
                r#"export * from "exact:secrets";"#,
                vec!["read", "remove", "write"],
            ),
            (r#"export * as keys from "exact:secrets";"#, vec!["keys"]),
            (
                r#"import { read } from "exact:secrets"; export { read as get };"#,
                vec!["get"],
            ),
            (
                r#"import * as k from "exact:secrets"; export const { read } = k;"#,
                vec!["read"],
            ),
            (
                r#"import * as k from "exact:secrets"; export default k;"#,
                vec!["default"],
            ),
            (r#"export type { read } from "exact:secrets";"#, vec![]),
            (r#"export function read(name: string) {}"#, vec![]),
        ] {
            let out = exports(src, &[]);
            assert_eq!(out.keys().collect::<Vec<_>>(), expected, "{src}");
        }
        let out = exports(r#"export * as keys from "exact:secrets";"#, &[]);
        assert_eq!(out["keys"], Value::Module(SECRETS));

        let links: [(&str, &[_]); 2] = [
            ("./keys", &[("get", Value::Function)]),
            ("./ns", &[("store", Value::Module(SECRETS))]),
        ];
        for src in [
            r#"import { get } from "./keys"; get("a");"#,
            r#"import * as k from "./keys"; k.get("a");"#,
            r#"import { store } from "./ns"; store.read("a");"#,
            r#"import * as ns from "./ns"; const { store: { write } } = ns; write("a", "");"#,
        ] {
            assert_eq!(names(src, &links), ["a"], "{src}");
        }
        // `./keys` can also export functions that never reach the import.
        for src in [
            r#"import * as k from "./keys"; k.format("a");"#,
            r#"import * as k from "./keys"; k[name]("a");"#,
            r#"import * as k from "./keys"; const { [name]: f } = k; f("a");"#,
        ] {
            assert!(names(src, &links).is_empty(), "{src}");
        }
    }

    #[test]
    fn a_modules_own_export_hides_the_name_of_an_export_star() {
        for own in [
            "export function read(name: string) {}",
            "export const read = (name: string) => name;",
            "export class read {}",
            "export enum read { No }",
            "export namespace read { export const no = 0; }",
            r#"import { read } from "./other"; export { read };"#,
            r#"export { get as read } from "./other";"#,
            r#"export * as read from "./other";"#,
        ] {
            for src in [
                format!(r#"{own} export * from "exact:secrets";"#),
                format!(r#"export * from "exact:secrets"; {own}"#),
            ] {
                let out = exports(&src, &[]);
                assert_eq!(out.keys().collect::<Vec<_>>(), ["remove", "write"], "{src}");
            }
        }
    }
}
