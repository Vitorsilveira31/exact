//! Pin a provider and its static and lazy dependencies in one publication asset.
use super::*;
use exact_module_schema::{local, FieldDecl, ModuleSchema, Target, TypeRef};
use sha2::{Digest, Sha256};
use std::{fs, process::Command};

/// The module that gives a provider the address of a file in the app's `modules/web`.
const MODULES: &str = "exact:modules";
/// The bundler keeps this name at each call, whatever the provider calls its import.
const MODULE_URL: &str = "__exactModuleURL";

/// The address is relative to the provider's own, so both come from one build under any base path.
/// `mark` stands for the content-hashed directory while the provider is bundled.
fn modules_source(mark: &str) -> String {
    format!(
        r#"const {MODULE_URL} = name => {{
  const directory = new URL("../../../{mark}", import.meta.url).href;
  const url = new URL(name.replace(/[%?#]/g, encodeURIComponent), directory).href;
  if (!url.startsWith(directory)) throw new Error("moduleURL(" + JSON.stringify(name) + ") is outside modules/web");
  return url;
}};
export {{ {MODULE_URL} as moduleURL }};
"#
    )
}

/// Publishes `modules/web` for a provider that imports `moduleURL`, checks the names it spells out
/// and returns the directory of the files.
fn link_modules(
    app: &Path,
    file: &str,
    program: &oxc_ast::ast::Program<'_>,
    assets: &mut BTreeMap<String, Vec<u8>>,
) -> Result<String, Refused> {
    use oxc_ast::{ast::Expression, AstKind};
    let mut published = BTreeMap::new();
    if app.join("modules/web").is_dir() {
        bundle_app_web_dir(app, &mut published)?;
    }
    let names: Vec<_> = published
        .keys()
        .map(|path| path[APP_FILES.len()..].to_owned())
        .collect();
    let semantic = oxc_semantic::SemanticBuilder::new()
        .with_build_nodes(true)
        .build(program)
        .semantic;
    for node in semantic.nodes().iter() {
        let AstKind::CallExpression(call) = node.kind() else {
            continue;
        };
        if !matches!(&call.callee, Expression::Identifier(id) if id.name == MODULE_URL) {
            continue;
        }
        let name = match call.arguments.first().and_then(|a| a.as_expression()) {
            Some(Expression::StringLiteral(text)) => Some(text.value),
            Some(Expression::TemplateLiteral(text)) if text.expressions.is_empty() => {
                text.quasis[0].value.cooked
            }
            _ => None,
        };
        let Some(name) = name.and_then(|name| name.as_str()) else {
            continue;
        };
        if !names.iter().any(|known| known == name) {
            let known = if names.is_empty() {
                "That directory has no files".into()
            } else {
                format!("Use one of {}", names.join(", "))
            };
            return Err(format!(
                "{file}: moduleURL({}) names no file in modules/web. {known}",
                quote(name)
            )
            .into());
        }
    }
    for (path, bytes) in published {
        // The entry of an account app differs from its source.
        assets.entry(path).or_insert(bytes);
    }
    Ok(addressed_directory(assets, APP_FILES).1)
}

pub(super) struct Bundle {
    pub path: String,
    pub needs_activation: bool,
    /// The provider can start a worker of `modules/web`.
    pub workers: bool,
}

pub(super) fn bundle(
    plan: &Plan,
    app: &Path,
    pkg: &str,
    views: &mut BTreeMap<String, (String, String)>,
    assets: &mut BTreeMap<String, Vec<u8>>,
    grants: &mut BTreeSet<String>,
) -> Result<Bundle, Refused> {
    let standard_map = pkg == local::MAPS_PROVIDER;
    let layers = standard_map && local::maps::has_layers(plan);
    let (slug, schema) = if standard_map {
        ("maps", local::maps::projected(layers))
    } else {
        (local::slug(pkg)?, local::load(app, pkg, Target::Web)?)
    };
    local::check_operation_modes(plan, &schema)?;
    for grant in &schema.slices[0].grants {
        if let exact_module_schema::GrantSpec::Capability { name } = grant {
            grants.insert(name.clone());
        }
    }
    let app = app.canonicalize().map_err(|e| e.to_string())?;
    let in_package = |e| Refused::build(e, |e| format!("{pkg}: {e}"));
    let tools = crate::app_data::types::required(&app).map_err(in_package)?;
    let dir = tempfile::tempdir().map_err(|e| e.to_string())?;
    let meta = dir.path().join("graph.json");
    let output = dir.path().join("index.mjs");
    let modules = dir.path().join("modules.mjs");
    // This directory's random name occurs in no source of the app.
    let mark = dir.path().file_name().unwrap().to_string_lossy();
    let mut command = Command::new(tools.bundler());
    let file = if standard_map {
        // Resolve the SDK inside the app without writing a provider into its source tree.
        let input = dir.path().join("maps.mjs");
        fs::write(&input, local::maps::web(layers)).map_err(|e| e.to_string())?;
        command.stdin(fs::File::open(input).map_err(|e| e.to_string())?);
        format!("{} (run npm install maplibre-gl in the app)", local::MAPS)
    } else {
        let entry = &schema.slices[0]
            .adapter_sources(Target::Web)
            .ok_or("missing web provider")?[0];
        let file = format!("modules/{slug}/{entry}");
        fs::write(&modules, modules_source(&format!("{mark}/"))).map_err(|e| e.to_string())?;
        command
            .arg(format!("./{file}"))
            .arg(format!("--alias:{MODULES}={}", modules.display()));
        file
    };
    let result = command
        .current_dir(&app)
        .env_remove("NODE_PATH")
        .args([
            "--bundle",
            "--format=esm",
            "--platform=browser",
            "--target=es2020",
            "--charset=utf8",
            "--log-level=error",
            "--tsconfig-raw={}",
        ])
        .arg(format!("--metafile={}", meta.display()))
        .arg(format!("--outfile={}", output.display()))
        .output()
        .map_err(|e| exact_js_ts_build::cannot_start(tools.bundler(), e))?;
    if !result.status.success() {
        return Err(format!("{file}: {}", String::from_utf8_lossy(&result.stderr)).into());
    }
    let meta: Value = serde_json::from_slice(&fs::read(meta).map_err(|e| e.to_string())?)
        .map_err(|e| e.to_string())?;
    let mut generated = None;
    // The bundler names the files of a linked module by their real place.
    let module = app.join("modules").join(slug).canonicalize();
    let module = module.ok().filter(|_| !standard_map);
    for name in meta["inputs"]
        .as_object()
        .ok_or("missing provider inputs")?
        .keys()
    {
        if standard_map && name == "<stdin>" {
            continue;
        }
        let path = app.join(name).canonicalize().map_err(|e| e.to_string())?;
        if modules.canonicalize().is_ok_and(|modules| modules == path) {
            generated = Some(name);
            continue;
        }
        if !path.starts_with(&app) && !module.as_ref().is_some_and(|dir| path.starts_with(dir)) {
            return Err(format!("{file}: dependency {name} is outside the app").into());
        }
    }
    let outputs = meta["outputs"]
        .as_object()
        .ok_or("missing provider output")?;
    if outputs.len() != 1 {
        return Err(format!("{file}: package styles and assets separately").into());
    }
    let out = outputs.values().next().unwrap();
    let exports = out["exports"]
        .as_array()
        .ok_or("missing provider exports")?;
    let has = |name: &str| exports.iter().any(|v| v.as_str() == Some(name));
    if !has("implementation") {
        for name in schema
            .operations
            .iter()
            .map(|op| &op.name)
            .chain(schema.streams.iter().map(|op| &op.name))
            .chain(schema.published_values.iter().map(|op| &op.name))
        {
            if !has(name) {
                return Err(
                    format!("{file}: missing export {} or implementation(context)", name).into(),
                );
            }
        }
    }
    if !schema.views.is_empty() && !has("roster") {
        return Err(format!("{file}: export a roster for the declared views").into());
    }
    for view in &schema.views {
        if let Some(row) = views.get_mut(&local::view_tag(pkg, &view.name)) {
            row.1.clone_from(&view.name);
        }
    }
    let bytes = fs::read_to_string(output).map_err(|e| e.to_string())?;
    let alloc = oxc_allocator::Allocator::default();
    let parsed = oxc_parser::Parser::new(&alloc, &bytes, oxc_span::SourceType::mjs()).parse();
    if !parsed.module_record.requested_modules.is_empty()
        || !parsed.module_record.dynamic_imports.is_empty()
    {
        return Err(format!("{file}: use static paths to bundle every imported dependency").into());
    }
    if has("__exact") {
        return Err(format!("{file}: __exact is reserved for generated bindings").into());
    }
    let mut workers = false;
    let bytes = if let Some(name) = generated {
        let directory = link_modules(&app, &file, &parsed.program, assets)?;
        workers = assets.keys().any(|name| name.starts_with(APP_FILES));
        // The bundler names an input in a comment, and in a string if a script loads it with
        // `import()`. The helper's path is new in each build.
        let text: String = bytes
            .split_inclusive('\n')
            .filter(|line| !(line.starts_with("//") && line.contains(&*mark)))
            .collect();
        let text = text.replace(name, MODULES);
        let address = format!("\"../../../{mark}/\"");
        let text = text.replace(&address, &format!("\"../../../{directory}\""));
        if text.contains(&*mark) {
            return Err(format!("{file}: the bundle names a temporary directory").into());
        }
        text
    } else {
        bytes
    };
    let api = provider_api(&schema);
    let bytes = format!("{bytes}\nexport const __exact = {api};\n");
    let digest = Sha256::digest(bytes.as_bytes());
    let name = format!("exact-pkg/local/{slug}/{digest:x}.mjs");
    assets.insert(name.clone(), bytes.into_bytes());
    Ok(Bundle {
        path: name,
        needs_activation: schema
            .operations
            .iter()
            .any(|op| op.requires_user_activation),
        workers,
    })
}

// Contract has already checked the entity. Use the browser's string codec
// even when the ID is nested in a list or option.
fn wire_type(ty: &TypeRef) -> TypeRef {
    let mut wire = ty.clone();
    let mut leaf = &mut wire;
    while let TypeRef::Option { inner } | TypeRef::List { item: inner, .. } = leaf {
        leaf = inner;
    }
    if matches!(leaf, TypeRef::Id { .. }) {
        *leaf = TypeRef::String { max_bytes: None };
    }
    wire
}

pub(super) fn provider_api(schema: &ModuleSchema) -> Value {
    fn fields(fields: &[FieldDecl]) -> BTreeMap<&str, TypeRef> {
        fields
            .iter()
            .map(|f| (f.name.as_str(), wire_type(&f.ty)))
            .collect()
    }
    let mut api = serde_json::json!({"ops":{},"events":{},"commands":{},"streams":{},"props":{},"values":{},"types":{},"grants":schema.slices[0].grants});
    for op in &schema.operations {
        api["ops"][&op.name] = serde_json::json!([
            fields(&op.args),
            wire_type(&op.result),
            op.requires_user_activation
        ]);
    }
    for shape in &schema.shapes {
        api["types"][&shape.name] = serde_json::json!(fields(&shape.fields));
    }
    for st in &schema.streams {
        api["streams"][&st.name] = serde_json::json!([wire_type(&st.item), st.contract]);
    }
    for value in &schema.published_values {
        api["values"][&value.name] = serde_json::json!(wire_type(&value.ty));
    }
    for view in &schema.views {
        api["props"][&view.name] = serde_json::json!(fields(&view.props));
        for event in &view.events {
            api["events"][&view.name][&event.name] = serde_json::json!(wire_type(&event.payload));
        }
        for command in &view.commands {
            api["commands"][&view.name][&command.name] = serde_json::json!(fields(&command.args));
        }
    }
    api
}

/// Families and scalar page observers pass their identity inputs to dispatch.
/// A page request instead evaluates the expressions with the current cursor.
pub(crate) fn request(plan: &Plan, row: &ResourcesRow, indexed: bool) -> Result<String, String> {
    let args = crate::app_data::esm::request_arguments(plan, row, indexed)?;
    let call = plan
        .facts
        .modules
        .call(plan, plan.str(row.source), &args)?
        .ok_or("missing provider binding")?;
    Ok(format!("moduleRequest({call})"))
}

pub(crate) fn resource_row(plan: &Plan, row: &ResourcesRow) -> Result<String, String> {
    use crate::resource::sources;
    if sources::keyed(plan) && (plan.resource_pages.is_empty() || !row.each.is_empty()) {
        return sources::keyed_row(plan, row);
    }
    let initial = sources::resource(plan, row)?;
    let gates = sources::gates(plan, row)?;
    let gate = crate::mutation::resource_gate(&gates, &initial);
    let paged = !plan.resource_pages.is_empty();
    let (inputs, parameter) = if !paged {
        (String::new(), "()")
    } else {
        (
            format!("inputs:()=>[{}],", sources::arguments(plan, row)?),
            "args",
        )
    };
    let request = request(plan, row, paged)?;
    let decode = crate::resource::decode(plan, row.ty, "v", Some(plan.str(row.name)))?;
    Ok(format!(
        "{{value:{initial},pending:false,failed:false,failure:null,active:null,gate:{gate},{inputs}request:{parameter}=>{request},decode:v=>{decode},source:{},origin:'module'}}",
        quote(plan.str(row.source))
    ))
}

fn shape(plan: &Plan, id: exact_plan::TypesId, depth: usize) -> Result<Value, String> {
    use exact_plan::TypeKind::*;
    crate::diagnostic::reject_if(depth > 64, "view event type nests deeper than 64")?;
    let ty = plan.type_(id);
    Ok(match ty.kind {
        Unit => Value::Null,
        Number => "number".into(),
        Bool => "boolean".into(),
        String if !ty.fields.is_empty() => serde_json::json!([
            "enum",
            ty.fields
                .iter()
                .map(|id| plan.str(plan.field(id).name))
                .collect::<Vec<_>>()
        ]),
        String => "string".into(),
        List | Option => {
            let child = shape(plan, ty.elem.ok_or("missing element type")?, depth + 1)?;
            if ty.kind == List {
                serde_json::json!(["list", child, plan.list_maximum(id)])
            } else {
                serde_json::json!(["option", child])
            }
        }
        Record => {
            let fields = ty
                .fields
                .iter()
                .map(|id| {
                    let field = plan.field(id);
                    Ok((plan.str(field.name), shape(plan, field.ty, depth + 1)?))
                })
                .collect::<Result<Vec<_>, std::string::String>>()?;
            serde_json::json!(["record", fields])
        }
    })
}

pub(crate) fn handler(
    plan: &Plan,
    h: &exact_plan::HandlersRow,
    press: String,
) -> Result<String, String> {
    let Some((name, bound)) = plan.view_event(h) else {
        return Ok(press);
    };
    let params = plan
        .action(h.action)
        .params
        .iter()
        .skip(bound.len as usize)
        .map(|id| shape(plan, plan.param(id).ty, 0))
        .collect::<Result<Vec<_>, _>>()?;
    let schema = crate::sanitize::escape_inline_script(&serde_json::json!(params).to_string());
    Ok(format!(
        "Object.assign({press},{{moduleEvent:{},moduleArgs:{schema}}})",
        quote(name)
    ))
}
