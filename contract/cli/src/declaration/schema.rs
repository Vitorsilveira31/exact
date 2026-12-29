//! Compiler input exported from a module schema.

use contract_syntax::ast::vnext::EnumVocab;
use contract_syntax::{FieldDefault, FieldLiteral, File, ModuleKind, Span};
use exact_module_schema::local::{shader, webview, BROWSER_PROVIDER};
use serde_json::{json, Value};
use std::collections::BTreeMap;

pub(super) fn read(json: &Value, digest: &str, span: Span, file: &mut File) -> Result<(), String> {
    if json["schemaVersion"] != 1 {
        return Err("module-schema declaration must have `schemaVersion: 1`".into());
    }
    let package = json["name"].as_str().ok_or("declaration missing `name`")?;
    let local = package.starts_with("local/");
    // A caller can leave an optional field of a record out.
    for (shape, fields) in super::object(&json["shapes"]) {
        for (field, _) in super::object(fields)
            .iter()
            .filter(|(_, f)| f["optional"] == true)
        {
            let absent = FieldDefault {
                literal: FieldLiteral::None,
                optional: true,
                span,
            };
            let defaults = &mut file.names.vnext_mut().field_defaults;
            defaults.insert((shape.clone(), field.clone()), absent);
        }
    }
    let enums: BTreeMap<String, Vec<String>> = match &json["enums"] {
        Value::Null => BTreeMap::new(),
        rows => serde_json::from_value(rows.clone()).map_err(|e| e.to_string())?,
    };
    for (name, members) in &enums {
        let vocab = EnumVocab {
            values: members.clone(),
            default: None,
            span,
        };
        let enums = &mut file.names.vnext_mut().enum_vocabs;
        enums.insert(name.clone(), vocab);
    }
    let enums = enums
        .iter()
        .map(|(name, members)| (name.as_str(), members.as_slice()))
        .collect();
    let network = |grants: &Value| {
        grants.as_array().is_some_and(|rows| {
            rows.iter().any(|g| {
                let name = g["name"]
                    .as_str()
                    .or_else(|| g["capability"].as_str())
                    .unwrap_or_default();
                name.starts_with("net.")
                    || name == "device.local-network"
                    || g["kind"] == "url-origin"
            })
        })
    };
    let local_provider = local
        && !["slices", "views", "streams"]
            .iter()
            .flat_map(|group| super::object(&json[*group]).values())
            .any(|row| network(&row["grants"]))
        && !json["operations"]
            .as_array()
            .into_iter()
            .flatten()
            .any(|op| network(&op["grants"]));
    let mut add = |entry: &Value, slice: &str| -> Result<(), String> {
        let mut module = super::module(entry, package, json, span)?;
        if local {
            module.extension = package.to_owned();
            module.local_read = local_provider
                && module.kind == ModuleKind::Source
                && !module.live
                && entry["substitute"]["publishedValue"] != true;
        }
        module.request = format!("schema:{slice}:{digest}");
        let command = &entry["substitute"]["viewCommand"];
        module.command_view = command["tag"].as_str().map(str::to_owned);
        if module.kind == ModuleKind::Event
            || (package == webview::PACKAGE_ID && slice == webview::BROWSER)
        {
            module.extension.clone_from(&module.request);
        }
        file.modules.push(module);
        Ok(())
    };
    for event in json["events"].as_array().into_iter().flatten() {
        let slice = event["slice"].as_str().ok_or("event missing `slice`")?;
        if event["event"].as_str().is_none() || json["slices"].get(slice).is_none() {
            return Err("give the event a name and a declared slice".into());
        }
        add(event, slice)?;
    }
    for op in json["operations"].as_array().into_iter().flatten() {
        let name = op["name"].as_str().ok_or("operation missing `name`")?;
        let slice = op["slice"].as_str().ok_or("operation missing `slice`")?;
        let options = &op["options"];
        let kind = if op["readOnly"] == true {
            "source"
        } else {
            "send"
        };
        let mut entry = json!({
            (kind): name, "options": options, "answers": op["answers"],
            "substitute": { "schemaWire": options, "schemaShapes": json["shapes"] },
        });
        if local
            && op["readerArguments"].is_array()
            && !super::object(options)
                .values()
                .any(|v| super::carries_bytes(v, json, &mut Vec::new()))
        {
            entry["substitute"]["readerArguments"] = op["readerArguments"].clone();
        }
        add(&entry, slice)?;
    }
    if package == shader::PACKAGE_ID {
        let slice = json["views"][shader::SURFACE]["slice"].as_str();
        let slice = slice.ok_or("view missing `slice`")?;
        let entry = json!({ "send": shader::SURFACE, "options": {}, "answers": null });
        add(&entry, slice)?;
        file.modules.last_mut().expect("just added").kind = ModuleKind::Surface;
        return Ok(());
    }
    let browser = package == webview::PACKAGE_ID;
    if local || browser {
        for (view, value) in super::object(&json["views"]) {
            let slice = value["slice"].as_str().ok_or("view missing `slice`")?;
            if !crate::preflight::admits_source(package, "views", view) {
                continue;
            }
            let provider = if browser { BROWSER_PROVIDER } else { package };
            let tag = exact_module_schema::local::view_tag(provider, view);
            for command in value["commands"].as_array().into_iter().flatten() {
                let cmd: exact_module_schema::ViewCommandDecl =
                    serde_json::from_value(command.clone()).map_err(|e| e.to_string())?;
                let mut options = json!({"target": {"type":"string", "wire":{"kind":"string"}, "optional":false}});
                for field in &cmd.args {
                    if field.name == "target" {
                        return Err(format!(
                            "`{view}.{}` reserves `target` for the view id",
                            cmd.name
                        ));
                    }
                    let ty = exact_module_schema::export::type_string(&field.ty, &enums)?;
                    options[&field.name] =
                        json!({"type": ty, "wire": field.ty, "optional":field.optional});
                }
                let answers = match cmd.answers() {
                    true => exact_module_schema::export::type_string(&cmd.result, &enums)?.into(),
                    false => Value::Null,
                };
                let entry = json!({
                    "send": format!("{view}.{}",cmd.name), "options": options, "answers": answers,
                    "substitute": {
                        "schemaWire": options, "schemaShapes": json["shapes"],
                        "viewCommand": {"tag": tag, "command": cmd.name, "replay": cmd.replay}
                    }
                });
                add(&entry, slice)?;
            }
        }
    }
    for (group, field) in [("streams", "item"), ("publishedValues", "type")] {
        for (name, export) in super::object(&json[group]) {
            if !crate::preflight::admits_source(package, group, name) {
                continue;
            }
            let wire = serde_json::from_value(export[field].clone()).map_err(|e| e.to_string())?;
            let ty = exact_module_schema::export::type_string(&wire, &enums)?;
            let slice = export["slice"].as_str().ok_or("source missing `slice`")?;
            let options = export.get("options").cloned().unwrap_or_else(|| json!({}));
            let mut descriptor = json!({"schemaWire": options, "schemaShapes":json["shapes"]});
            if group == "streams" {
                descriptor["stream"] = export["contract"].clone();
                if !local {
                    descriptor["streamItem"] = export[field].clone();
                }
            } else {
                descriptor["publishedValue"] = true.into();
            }
            let entry = json!({
                "source": name, "answers": ty, "live": group == "streams",
                "options": options, "substitute": descriptor,
            });
            add(&entry, slice)?;
        }
    }
    Ok(())
}

#[test]
fn restoration_checks_network_grants_on_the_whole_provider() {
    for group in ["slices", "views", "streams"] {
        let mut schema = json!({
            "schemaVersion": 1, "name": "local/reader",
            "operations": [{"name":"lookup", "slice":"reader", "options":{}, "answers":"number", "readOnly":true}],
        });
        schema[group]["other"] = json!({
            "slice":"reader", "item":{"kind":"float"}, "contract":{"kind":"latest-value"},
            "grants":[{"kind":"capability","name":"net.fetch"}]
        });
        let mut file = File::default();
        read(&schema, "", Span::at(1, 0, 0, 0), &mut file).unwrap();
        assert!(!file.modules[0].local_read, "{group}");
    }
}
