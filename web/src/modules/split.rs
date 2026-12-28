//! Publishes a provider that keeps its lazy imports in files of their own. The page checks the
//! integrity of each file before it runs, also of the files that another one imports.
use super::*;
use crate::chunk_api::inline_digest;
use oxc_ast::{
    ast::{Expression, Statement},
    AstKind,
};
use oxc_span::{GetSpan, Span};

/// The file of the bundler's output that holds the provider's exports.
pub(super) const ENTRY: &str = "index.mjs";
/// The generated file that loads the others.
const LAZY: &str = "lazy.mjs";

/// Whether the publisher wrote this script of a provider itself.
pub(crate) fn generated(path: &str) -> bool {
    path.rsplit('/').next() == Some(LAZY)
}

/// The loader of one pinned file and, for a split provider, that of several.
pub(crate) fn pinned(split: bool) -> String {
    select_template(include_str!("pinned.js"), "split", split)
}

/// What a file imports from the others, by the place of each in its text.
#[derive(Default)]
pub(super) struct Links {
    fixed: Vec<(Span, String)>,
    lazy: Vec<(Span, String)>,
    comments: Vec<Span>,
    /// The file exports only what a CommonJS module exports, as `default`.
    common: bool,
}

impl Links {
    pub fn any(&self) -> bool {
        !self.fixed.is_empty() || !self.lazy.is_empty()
    }
}

/// Gives a file that imports itself lazily an import of its own output. The bundler writes
/// `Promise.resolve().then(() => require_name())` there and never defines `require_name`.
pub(super) fn own_imports(
    graph: &Value,
    files: &mut BTreeMap<String, String>,
) -> Result<(), String> {
    let inputs = graph["inputs"]
        .as_object()
        .ok_or("missing provider inputs")?;
    let itself = |path: &str| {
        let imports = inputs[path]["imports"].as_array().into_iter().flatten();
        imports
            .clone()
            .any(|i| i["path"] == path && i["kind"] == "dynamic-import")
    };
    if !inputs.keys().any(|path| itself(path)) {
        return Ok(());
    }
    // Such a file is an entry of the bundle, so one output holds its exports.
    let outputs = graph["outputs"]
        .as_object()
        .ok_or("missing provider output")?;
    let output = |source: &str| {
        let mut outputs = outputs.iter();
        let (path, _) = outputs.find(|(_, out)| out["entryPoint"] == source)?;
        path.rsplit('/').next()
    };
    for text in files.values_mut() {
        let alloc = oxc_allocator::Allocator::default();
        let program = oxc_parser::Parser::new(&alloc, text, oxc_span::SourceType::mjs())
            .parse()
            .program;
        let comments: Vec<_> = program.comments.iter().map(|c| c.span).collect();
        let semantic = oxc_semantic::SemanticBuilder::new()
            .with_build_nodes(true)
            .build(&program)
            .semantic;
        let scoping = semantic.scoping();
        let mut edits = Vec::new();
        for (name, references) in scoping.root_unresolved_references() {
            if !name.starts_with("require_") {
                continue;
            }
            let written = format!("Promise.resolve().then(() => {name}())");
            for &id in references {
                let nodes = semantic.nodes();
                let mut calls = nodes
                    .ancestor_kinds(scoping.get_reference(id).node_id())
                    .filter(|kind| matches!(kind, AstKind::CallExpression(_)));
                let Some(span) = calls.nth(1).map(|call| call.span()) else {
                    continue;
                };
                if span.source_text(text) != written {
                    continue;
                }
                let source = source(graph, text, &comments, span.start);
                if let Some(output) = source.filter(|s| itself(s)).and_then(output) {
                    edits.push((span, format!("import(\"./{output}\")")));
                }
            }
        }
        edits.sort_by_key(|(span, _)| std::cmp::Reverse(span.start));
        let mut edited = text.clone();
        for (span, with) in edits {
            edited.replace_range(span.start as usize..span.end as usize, &with);
        }
        *text = edited;
    }
    Ok(())
}

/// Reads the files that the entry reaches. The bundler also writes files for lazy imports in code that
/// it drops. Returns `None` if a file imports something outside the bundle.
pub(super) fn links(files: &BTreeMap<String, String>) -> Option<BTreeMap<String, Links>> {
    let mut reached = BTreeMap::new();
    let mut next = vec![ENTRY.to_owned()];
    while let Some(name) = next.pop() {
        if reached.contains_key(&name) {
            continue;
        }
        let text = files.get(&name)?;
        let alloc = oxc_allocator::Allocator::default();
        let parsed = oxc_parser::Parser::new(&alloc, text, oxc_span::SourceType::mjs()).parse();
        let mut links = Links::default();
        for (from, requests) in &parsed.module_record.requested_modules {
            let from = from.strip_prefix("./")?;
            let spans = requests.iter().map(|request| (request.span, from.into()));
            links.fixed.extend(spans);
        }
        links.fixed.sort_by_key(|(span, _)| span.start);
        for import in &parsed.module_record.dynamic_imports {
            let from = import.module_request.source_text(text);
            let from = from.strip_prefix("\"./")?.strip_suffix('"')?;
            links.lazy.push((import.span, from.into()));
        }
        links.comments = parsed.program.comments.iter().map(|c| c.span).collect();
        links.common = parsed.program.body.iter().any(is_common);
        let found = links.fixed.iter().chain(&links.lazy);
        next.extend(found.map(|(_, from)| from.clone()));
        reached.insert(name, links);
    }
    Some(reached)
}

/// Whether this is `export default require_name()`, which the bundler writes only for a CommonJS
/// module. It gives the default export of an ES module a name first.
fn is_common(statement: &Statement) -> bool {
    let Statement::ExportDefaultDeclaration(export) = statement else {
        return false;
    };
    let Some(Expression::CallExpression(call)) = export.declaration.as_expression() else {
        return false;
    };
    matches!(&call.callee, Expression::Identifier(id) if id.name.starts_with("require_"))
}

/// Files with their integrity, in the order in which they run. No file imports another one of its
/// batch, so a browser can fetch those together.
pub(super) type Batches = Vec<Vec<(String, String)>>;

/// Splits files in the order in which they run. `row` gives a file its published name and integrity.
fn batches(
    links: &BTreeMap<String, Links>,
    order: &[&str],
    row: impl Fn(&str) -> (String, String),
) -> Batches {
    let mut batches: Vec<Vec<&str>> = Vec::new();
    for file in order {
        let needs = |other: &&str| {
            let links = &links[*file];
            *other == LAZY && !links.lazy.is_empty() || links.fixed.iter().any(|(_, f)| f == other)
        };
        match batches.last_mut() {
            Some(batch) if !batch.iter().any(needs) => batch.push(file),
            _ => batches.push(vec![file]),
        }
    }
    let rows = |batch: Vec<&str>| batch.into_iter().map(&row).collect();
    batches.into_iter().map(rows).collect()
}

/// Whether Node's rules for an ES module apply to what a source file imports. The bundler reads them
/// from the file's extension and from the nearest `package.json`.
fn follows_node(app: &Path, source: &str) -> bool {
    if source.ends_with(".mjs") || source.ends_with(".mts") {
        return true;
    }
    if source.ends_with(".cjs") || source.ends_with(".cts") {
        return false;
    }
    let source = app.join(source);
    let nearest = source.ancestors().skip(1).find_map(|dir| {
        let text = std::fs::read(dir.join("package.json")).ok()?;
        serde_json::from_slice::<Value>(&text).ok()
    });
    nearest.is_some_and(|package| package["type"] == "module")
}

/// The source file of the code at `at`. The bundler writes a comment with its path before it.
fn source<'a>(graph: &Value, text: &'a str, comments: &[Span], at: u32) -> Option<&'a str> {
    let before = comments.iter().rev().filter(|span| span.start < at);
    let mut paths = before.filter_map(|span| span.source_text(text).strip_prefix("// "));
    paths.find(|path| graph["inputs"].get(path).is_some())
}

/// Appends `file` after the files that it imports, in the order in which a browser runs them.
fn collect<'a>(links: &'a BTreeMap<String, Links>, file: &'a str, into: &mut Vec<&'a str>) {
    if into.contains(&file) {
        return;
    }
    for (_, from) in &links[file].fixed {
        collect(links, from, into);
    }
    into.push(file);
}

/// Publishes the files in a directory named by their contents, after `finish` has given them their
/// final text. Returns the files that the page loads to open the provider, the entry last.
pub(super) fn publish(
    slug: &str,
    app: &Path,
    graph: &Value,
    files: &BTreeMap<String, String>,
    finish: impl Fn(&mut BTreeMap<String, String>) -> Result<(), String>,
    assets: &mut BTreeMap<String, Vec<u8>>,
) -> Result<Batches, String> {
    let links = &links(files).ok_or("missing provider file")?;
    let mut opening = Vec::new();
    collect(links, ENTRY, &mut opening);
    // The bundler names a chunk by contents that hold a temporary path, so number the chunks
    // instead. The name of the directory covers their contents.
    let mut order = opening.clone();
    let mut at = 0;
    while let Some(file) = order.get(at) {
        for (_, from) in &links[*file].lazy {
            collect(links, from, &mut order);
        }
        at += 1;
    }
    let names: BTreeMap<_, _> = order
        .iter()
        .filter(|file| **file != ENTRY)
        .enumerate()
        .map(|(i, file)| (*file, format!("chunk-{}.mjs", i + 1)))
        .chain([(ENTRY, ENTRY.to_owned())])
        .collect();

    // No file may use the loader's name for something else.
    let mut import = "__exactImport".to_owned();
    while files.values().any(|text| text.contains(&import)) {
        import.push('_');
    }
    let mut published = BTreeMap::new();
    for file in &order {
        let Links {
            fixed,
            lazy,
            comments,
            ..
        } = &links[*file];
        let fixed = fixed.iter().map(|(span, from)| {
            let name = quote(&format!("./{}", names[from.as_str()]));
            (*span, name)
        });
        let calls = lazy.iter().map(|(span, from)| {
            let mut call = format!("{import}({}", quote(&names[from.as_str()]));
            if links[from].common {
                let source = source(graph, &files[*file], comments, span.start);
                let node = source.is_some_and(|source| follows_node(app, source));
                call += &format!(", {node}");
            }
            (*span, call + ")")
        });
        let mut edits: Vec<_> = fixed.chain(calls).collect();
        edits.sort_by_key(|(span, _)| std::cmp::Reverse(span.start));
        let mut text = files[*file].clone();
        for (span, with) in edits {
            text.replace_range(span.start as usize..span.end as usize, &with);
        }
        if !lazy.is_empty() {
            // At the end, since the text can start with a `#!` line.
            text.push_str(&format!(
                "\nimport {{ __exactImport as {import} }} from \"./{LAZY}\";\n"
            ));
        }
        published.insert(names[file].clone(), text);
    }

    finish(&mut published)?;
    let integrity = |text: &str| format!("sha256-{}", inline_digest(text.as_bytes()));
    let mut needs = BTreeMap::new();
    for (_, file) in links.values().flat_map(|links| &links.lazy) {
        let mut files = Vec::new();
        collect(links, file, &mut files);
        files.retain(|need| need == file || !opening.contains(need));
        let files = batches(links, &files, |file| {
            let name = names[file].clone();
            let integrity = integrity(&published[&name]);
            (name, integrity)
        });
        needs.insert(&names[file.as_str()], files);
    }
    let table = serde_json::json!(needs).to_string();
    let mut lazy = links.values().flat_map(|links| &links.lazy);
    let common = lazy.any(|(_, file)| links[file].common);
    let loader =
        select_template(include_str!("lazy.js"), "common", common).replace("/*files*/{}", &table);
    let loader = pinned(true).replace("export ", "") + &loader;

    let mut loader = BTreeMap::from([(LAZY.to_owned(), loader)]);
    finish(&mut loader)?;
    published.append(&mut loader);
    let digest = digest(
        published
            .iter()
            .map(|(name, text)| (&**name, text.as_bytes())),
    );
    let path = |name: &str| format!("exact-pkg/local/{slug}/{digest}/{name}");
    opening.insert(0, LAZY);
    let opening = batches(links, &opening, |file| {
        let name = names.get(file).map_or(LAZY, |name| name);
        (path(name), integrity(&published[name]))
    });
    for (name, text) in published {
        assets.insert(path(&name), text.into_bytes());
    }
    Ok(opening)
}

#[cfg(test)]
#[test]
fn an_import_follows_node_by_its_extension_or_package() {
    let app = tempfile::tempdir().unwrap();
    let app = app.path();
    std::fs::write(app.join("package.json"), "{}").unwrap();
    std::fs::create_dir(app.join("web")).unwrap();
    assert!(follows_node(app, "web/index.mjs"));
    assert!(!follows_node(app, "web/index.ts"));
    std::fs::write(app.join("web/package.json"), r#"{"type":"module"}"#).unwrap();
    assert!(follows_node(app, "web/index.ts"));
    assert!(!follows_node(app, "web/index.cjs"));
}
