//! Bind the arguments that belong to the document. The reader fills the last field per image.
use super::*;
use contract_syntax::{Attr, Node};

const ARGUMENTS: &str = "readerArguments";

pub(super) fn bind(
    file: &mut File,
    modules: &HashMap<String, ModuleDecl>,
    known: &Known<'_>,
    errors: &mut Vec<CompileError>,
) {
    let mut fetched = HashSet::new();
    let mut views: Vec<_> = file
        .components
        .iter_mut()
        .map(|c| c.view.as_mut_slice())
        .collect();
    while let Some(nodes) = views.pop() {
        for node in nodes {
            if let Node::Element { tag, attrs, .. } = node {
                for a in attrs
                    .iter_mut()
                    .filter(|a| tag == "iframe" && a.name == "fetch")
                {
                    match arguments(a, modules, known) {
                        Ok((name, record)) => {
                            fetched.insert(name);
                            a.value = record;
                        }
                        Err(e) => errors.extend(e),
                    }
                }
            }
            views.extend(node.child_lists_mut());
        }
    }
    for m in &mut file.modules {
        if fetched.contains(&m.name) {
            m.imported = true;
        } else if m.substitute.contains(ARGUMENTS) {
            // Only a reader needs the names. An operation that TypeScript calls ships without them.
            let mut meta: serde_json::Value =
                serde_json::from_str(&m.substitute).expect("our JSON");
            meta.as_object_mut().expect("an object").remove(ARGUMENTS);
            m.substitute = meta.to_string();
        }
    }
}

fn arguments(
    a: &mut Attr,
    modules: &HashMap<String, ModuleDecl>,
    known: &Known<'_>,
) -> Result<(String, Expr), Vec<CompileError>> {
    let guide = || {
        vec![error("contract-module-argument",
        "For `fetch=`, import a local async operation with a final string argument and a { type: string, body: bytes } result. Leave out the path, as in fetch=illustration(book).".into(), a.span)]
    };
    let Expr::Call(name, args, at) = &mut a.value else {
        return Err(guide());
    };
    let m = modules
        .get(name)
        .filter(|m| m.kind == ModuleKind::Send && m.data_only && m.package.starts_with("local/"))
        .ok_or_else(guide)?;
    let meta: serde_json::Value = serde_json::from_str(&m.substitute).map_err(|_| guide())?;
    let fields = meta[ARGUMENTS]
        .as_array()
        .filter(|v| v.len() == args.len() + 1)
        .ok_or_else(guide)?;
    args.push(Expr::Str(String::new(), *at));
    let named = fields
        .iter()
        .zip(args.drain(..))
        .map(|(field, value)| Some(Expr::NamedArg(field.as_str()?.into(), Box::new(value), *at)))
        .collect::<Option<_>>()
        .ok_or_else(guide)?;
    let record = call(m, named, *at, known)?.pop().ok_or_else(guide)?;
    Ok((name.clone(), record))
}
