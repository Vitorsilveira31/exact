//! The pictures, symbols and drawings a package carries (LLP 1271.003).
use crate::Refusal;
use exact_core_plan::AdmissionSite;
use exact_plan::{BindingKind, EventKind, NodesId, Plan};
use exact_schema::{NodeType, PropId};
use exact_vector::record::{self, Cap, Join, Paint};
use serde::{Deserialize, Serialize};
use std::collections::BTreeMap;
use std::path::Path;

const MIB: usize = 1 << 20;

/// Encoded pictures by source, and compiled drawings by symbol name or by node.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Art {
    pub pictures: BTreeMap<String, Vec<u8>>,
    pub symbols: BTreeMap<String, Vec<u8>>,
    pub vectors: BTreeMap<u32, Vec<u8>>,
    /// The HTML that each `iframe` names, by the number of its declaration.
    pub documents: BTreeMap<u32, Vec<u8>>,
    /// The declared font files by source.
    pub fonts: BTreeMap<String, Vec<u8>>,
}

/// The length of each part, in the order that the bytes follow the plan.
#[derive(Debug, Default, Deserialize, PartialEq, Serialize)]
pub(crate) struct Index {
    pictures: Vec<(String, usize)>,
    symbols: Vec<(String, usize)>,
    vectors: Vec<(u32, usize)>,
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    documents: Vec<(u32, usize)>,
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    fonts: Vec<(String, usize)>,
}

fn lengths<K: Clone>(parts: &BTreeMap<K, Vec<u8>>) -> Vec<(K, usize)> {
    parts.iter().map(|(k, v)| (k.clone(), v.len())).collect()
}

fn split<K: Ord>(index: Vec<(K, usize)>, body: &mut &[u8]) -> Option<BTreeMap<K, Vec<u8>>> {
    let part = |(key, len)| {
        let (bytes, rest) = body.split_at_checked(len)?;
        *body = rest;
        Some((key, bytes.to_vec()))
    };
    index.into_iter().map(part).collect()
}

impl Art {
    pub(crate) fn index(&self) -> Index {
        Index {
            pictures: lengths(&self.pictures),
            symbols: lengths(&self.symbols),
            vectors: lengths(&self.vectors),
            documents: lengths(&self.documents),
            fonts: lengths(&self.fonts),
        }
    }

    pub(crate) fn write(&self, out: &mut Vec<u8>) {
        let pictures = self.pictures.values().chain(self.symbols.values());
        let drawings = self.vectors.values().chain(self.documents.values());
        for bytes in pictures.chain(drawings).chain(self.fonts.values()) {
            out.extend_from_slice(bytes);
        }
    }

    pub(crate) fn read(index: Index, mut body: &[u8]) -> Option<Self> {
        let art = Self {
            pictures: split(index.pictures, &mut body)?,
            symbols: split(index.symbols, &mut body)?,
            vectors: split(index.vectors, &mut body)?,
            documents: split(index.documents, &mut body)?,
            fonts: split(index.fonts, &mut body)?,
        };
        body.is_empty().then_some(art)
    }

    /// Read every file and compile every drawing the plan names, or say what is wrong and where.
    pub fn collect(root: &Path, plan: &Plan) -> Result<Self, Vec<Refusal>> {
        let mut art = Self::default();
        let mut refusals = Vec::new();
        let mut left = 16 * MIB;
        for (index, node) in plan.nodes.iter().enumerate() {
            for id in node.bindings.iter() {
                let binding = plan.binding(id);
                if binding.kind != BindingKind::Prop || binding.id != PropId::ImageSource as u16 {
                    continue;
                }
                let domain = exact_linux_api::image_sources(plan, &node, &binding);
                for source in exact_linux_api::packaged_sources(plan, domain) {
                    // The app writes the file at run time.
                    if source.starts_with("app:/data/")
                        && (!plan.modules.is_empty() || exact_core_plan::has_app_sources(plan))
                    {
                        continue;
                    }
                    if let Err(message) = art.add(root, &source, &mut left) {
                        refusals.push(Refusal {
                            message: format!("`{source}`: {message}"),
                            sites: vec![AdmissionSite::NodeBinding(NodesId(index as u32), id)],
                        });
                    }
                }
            }
        }
        // A picture also shown by an image has already met the display limits.
        #[cfg(feature = "modules")]
        {
            let mut remaining = 64 * MIB;
            for source in copy_sources(plan) {
                if art.pictures.contains_key(source) {
                    continue;
                }
                match picture_file(root, source, remaining) {
                    Ok(Some(bytes)) => {
                        if let Err(reason) = exact_linux_api::copied_raster(&bytes) {
                            refusals.push(
                                format!("`{source}`: writeImage failed with {reason}.").into(),
                            );
                        } else {
                            remaining -= bytes.len();
                            art.pictures.insert(source.into(), bytes);
                        }
                    }
                    Ok(None) => {}
                    Err(message) => refusals.push(format!("`{source}`: {message}").into()),
                }
            }
        }
        if plan
            .nodes
            .iter()
            .any(|n| n.node_type == NodeType::Svg as u8)
        {
            let desktop = exact_vector::Catalogue::Desktop;
            let (records, errors) = exact_vector::lower::lower_catalogue(plan, None, desktop);
            for error in errors {
                let node = NodesId(error.site);
                refusals.push(Refusal {
                    message: format!("{}. {}", error.what, error.fix),
                    sites: vec![match error.binding {
                        Some(binding) => AdmissionSite::NodeBinding(node, binding),
                        None => AdmissionSite::Node(node),
                    }],
                });
            }
            for item in records {
                match item.encode() {
                    Ok(bytes) => {
                        art.vectors.insert(item.site, bytes);
                    }
                    Err(message) => refusals.push(Refusal {
                        message,
                        sites: vec![AdmissionSite::Node(NodesId(item.site))],
                    }),
                }
            }
        }
        let events = &[EventKind::Load, EventKind::Message, EventKind::Close];
        let web = Some(exact_core_link::reader::Web {
            allows: &[],
            moves: true,
        });
        match exact_core_link::reader::documents(plan, root, false, "Windows", events, web) {
            Ok(documents) => {
                for (declaration, html) in documents {
                    // WebView2 takes 2 MiB, and the text it takes has two bytes for each letter.
                    if html.len() > 1_000_000 {
                        let message = "Windows shows an HTML file of at most 1 MB in an `iframe`.";
                        refusals.push(message.to_owned().into());
                    }
                    art.documents.insert(declaration as u32, html.into_bytes());
                }
            }
            Err(message) => refusals.push(message.into()),
        }
        for face in &plan.faces {
            let source = plan.str(face.source);
            if !art.fonts.contains_key(source) {
                match font(root, source) {
                    Ok(bytes) => {
                        art.fonts.insert(source.into(), bytes);
                    }
                    Err(message) => refusals.push(format!("`{source}`: {message}").into()),
                }
            }
        }
        match refusals.is_empty() {
            true => Ok(art),
            false => Err(refusals),
        }
    }

    fn add(&mut self, root: &Path, source: &str, left: &mut usize) -> Result<(), String> {
        if let Some(name) = source.strip_prefix("symbol:") {
            if !self.symbols.contains_key(name) {
                self.symbols.insert(name.into(), symbol(name)?);
            }
            return Ok(());
        }
        if source.is_empty()
            || exact_linux_api::read_url(source)
            || self.pictures.contains_key(source)
        {
            return Ok(());
        }
        if !source.starts_with("assets/") {
            return Err(
                "Windows shows a picture from the app's assets folder, by HTTPS or numeric loopback HTTP, or from `app:/data/` in an app that calls TypeScript or a native module."
                    .into(),
            );
        }
        let bytes =
            picture_file(root, source, *left)?.ok_or("cannot read this picture: file not found")?;
        exact_linux_api::still(&bytes, (0, 0))
            .map_err(|e| format!("Windows cannot show this picture: {e}."))?;
        *left -= bytes.len();
        self.pictures.insert(source.into(), bytes);
        Ok(())
    }
}

#[cfg(feature = "modules")]
fn copy_sources(plan: &Plan) -> std::collections::BTreeSet<&str> {
    use exact_core_plan::clipboard_identity::{PACKAGE_ID, WRITE_IMAGE};
    use exact_plan::bytecode::stack::{Detail, Input, StackTypes};
    use exact_plan::Opcode;
    use std::collections::BTreeSet;
    let names: BTreeSet<_> = plan
        .modules
        .iter()
        .filter(|row| {
            plan.str(row.package).strip_prefix("local/") == Some(PACKAGE_ID)
                && plan.str(row.declared) == WRITE_IMAGE
        })
        .map(|row| plan.sources[row.source.0 as usize].name.0 as u64)
        .collect();
    let mut paths = BTreeSet::new();
    if names.is_empty() {
        return paths;
    }
    for action in plan.actions.iter() {
        // A module send takes one record. For writeImage its sole field is source.
        let mut types = StackTypes::<0>::default();
        let mut sources = Vec::new();
        let mut record = None;
        types.trace(
            plan,
            &plan.code_at(action.body),
            |step| {
                if step.op == Opcode::LoadParam {
                    let param = action.params.iter().nth(step.args[0] as usize)?;
                    return Some(Input::Declared(plan.param(param).ty));
                }
                exact_core_link::loaded_input(plan, None, step)
            },
            |step, stack| {
                if step.op == Opcode::Send && names.contains(&step.args[1]) {
                    sources.extend(record);
                }
                record = if step.op == Opcode::Record {
                    stack.last().map(|(_, detail)| *detail)
                } else {
                    None
                };
            },
        );
        let mut seen = BTreeSet::new();
        while let Some(source) = sources.pop() {
            match source {
                Detail::Choice(i) if seen.insert(i) => {
                    let (left, right) = types.choice(i);
                    sources.extend([left, right]);
                }
                Detail::Literal(id) => {
                    let path = plan.str(id).trim_start_matches("./");
                    if path.starts_with("assets/") && exact_plan::is_portable_asset_path(path) {
                        paths.insert(path);
                    }
                }
                _ => {}
            }
        }
    }
    paths
}

/// A missing copy source fails when the app asks for it. A displayed image must exist.
fn picture_file(root: &Path, source: &str, remaining: usize) -> Result<Option<Vec<u8>>, String> {
    use std::io::Read;
    let root = root.canonicalize().map_err(|e| e.to_string())?;
    let file = source.split('/').fold(root, |path, s| path.join(s));
    match file.canonicalize() {
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => return Ok(None),
        Err(e) => return Err(format!("cannot read this picture: {e}")),
        Ok(real) if real != file => {
            return Err("write the picture's exact path below the project folder.".into())
        }
        Ok(_) => {}
    }
    let mut bytes = Vec::new();
    std::fs::File::open(file)
        .and_then(|f| f.take(remaining as u64 + 1).read_to_end(&mut bytes))
        .map_err(|e| e.to_string())?;
    if bytes.len() > remaining {
        return Err(
            "the app exceeds its picture budget (16 MiB for display, 64 MiB for writeImage)."
                .into(),
        );
    }
    Ok(Some(bytes))
}

/// Resolve the path again when packing. A link can change after compilation.
fn font(root: &Path, source: &str) -> Result<Vec<u8>, String> {
    let failed = |e| format!("cannot read this font: {e}");
    let remedy = "use a font under the app's assets/ directory.";
    if !source.starts_with("assets/") || !exact_plan::is_portable_asset_path(source) {
        return Err(remedy.into());
    }
    let root = root.canonicalize().map_err(failed)?;
    let file = root.join(source).canonicalize().map_err(failed)?;
    if !file.starts_with(&root) {
        return Err(remedy.into());
    }
    if std::fs::metadata(&file).map_err(failed)?.len() > 32 * MIB as u64 {
        return Err("Windows takes up to 32 MiB a font.".into());
    }
    let bytes = std::fs::read(file).map_err(failed)?;
    match bytes.first_chunk() {
        Some(b"\0\x01\0\0" | b"OTTO" | b"true") => Ok(bytes),
        _ => Err("this file is not a TrueType or OpenType font.".into()),
    }
}

/// A symbol in this platform's shape where the table has one.
fn symbol(name: &str) -> Result<Vec<u8>, String> {
    let art = exact_schema::symbol_path_in(name, exact_schema::SymbolSet::Fluent)
        .ok_or("no portable drawing has this symbol name. Use a portable symbol or text.")?;
    let mut glyph = exact_vector::lower::template(art.view_box, art.d, art.even_odd)?;
    if !art.filled {
        for shape in glyph.nodes.iter_mut().filter_map(|n| n.shape.as_mut()) {
            shape.fill = Paint::None;
            shape.stroke = Paint::Current;
            shape.width = 2.0;
            shape.cap = Cap::Round;
            shape.join = Join::Round;
        }
    }
    record::try_encode(&glyph)
}
