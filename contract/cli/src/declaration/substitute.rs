//! What a name's plan record carries: its substitute, options and permissions.

use super::*;

/// A name's declared substitute, and what the runner's admission reads
/// beside it, as the plan carries it (LLP 1133.002 §6, D14; LLP 1133.009
/// D10): what the agent's runner answers with no implementation bound; the
/// interface's `permission` and `grants`, the lines the app writes one of
/// (D6); `implementation` where the interface is its own substitute
/// (`"substitute": "implementation"`, LLP 1133.006 D8); and the name's own
/// `origin`, `foreground` and the `when` that conditions them, its grant
/// lines (`nameGrants`: a list, or a line per argument, `"*"` for every
/// call), the answer's
/// `handles`, the option a polled source's period is (`poll`), and its path
/// options (`paths`), each option's `bounds`, a polled source's batch
/// (`samples`), the canvas input a send `feeds`, and a send made inside the
/// press (`gesture`). An `origin` of `"person"` refuses a tool or a wake
/// `PERMISSION_DENIED`, `person-required`, in every state (LLP 1133.010 D12).
pub(super) fn substitute(entry: &Value, interface: &Value) -> Result<String, String> {
    let name = entry["source"]
        .as_str()
        .or(entry["send"].as_str())
        .unwrap_or_default();
    let mut out = match &entry["substitute"] {
        Value::Null => Map::new(),
        Value::Object(map) => map.clone(),
        other => return Err(format!("a `substitute` is an object, not `{other}`")),
    };
    // An interface's `authenticator` is the entry a data capability calls in
    // process, with the store's operations' substitute (LLP 1133.010 D13, §7):
    // the runner reads it from any name of the interface. Its `agent` names
    // the words a drive may prefer for its implementation's agent path alone
    // (LLP 1133.012 §9: `speech-recognition.heard`), each with its type.
    // Its `images`, an `img` source scheme the package serves (LLP 1133.019
    // D11 item 1), is read by picture admission from any name too. Its
    // `tables` are what a `fill` reads by a field (`{"table", "by"}`: a
    // gamepad's labels by its family, LLP 1133.022 D2). Its `devices` says
    // how the substitute keeps a module of plugged-in devices (LLP 1133.037
    // §11: the agent word that lists them, the handle kind, whether an open
    // is exclusive, the record's fields and the targets with none).
    for field in [
        "permission",
        "grants",
        "authenticator",
        "agent",
        "images",
        "tables",
        "devices",
    ] {
        if !interface[field].is_null() {
            out.insert(field.into(), interface[field].clone());
        }
    }
    if let Some(images) = interface["images"].as_object() {
        images_checked(images)?;
    }
    agent_words(&interface["agent"])?;
    // A send that shows the person a choice (`choose`, LLP 1133.019 §10;
    // a sheet, LLP 1133.018 D13 item 4): its ticket, the agent word its
    // typed answer sets if it names one, its taps besides `cancel`, whether
    // it takes a typed answer, and the option that lets it take several ids.
    if let Some(choose) = out.get("choose") {
        let word_ok = choose["word"].is_null()
            || (choose["word"].as_str()).is_some_and(|w| !interface["agent"][w].is_null());
        let choices_ok = choose["choices"].is_null()
            || (choose["choices"].as_array())
                .is_some_and(|c| c.iter().all(|c| c.is_string() && c != "cancel"));
        let many_ok = choose["many"].is_null()
            || (choose["many"].as_str()).is_some_and(|o| !object(&entry["options"])[o].is_null());
        let typed_ok = choose["typed"].is_null() || choose["typed"].is_boolean();
        // The targets whose platform shows the sheet (LLP 1133.015 D17:
        // restoring asks on Apple alone); elsewhere the call goes on with no ticket.
        let targets_ok = choose["targets"].is_null()
            || (choose["targets"].as_array()).is_some_and(|t| t.iter().all(Value::is_string));
        // A tap its status rules out (LLP 1133.028 §7): one of its `choices`,
        // by a status source's field.
        let listed =
            |c: &str| (choose["choices"].as_array()).is_some_and(|l| l.iter().any(|x| x == c));
        let unless_ok = choose["unless"].is_null()
            || object(&choose["unless"]).iter().all(|(c, rule)| {
                listed(c) && rule["status"].is_string() && rule["field"].is_string()
            }) && choose["unless"].is_object();
        if !choose["ticket"].is_string()
            || !word_ok
            || !choices_ok
            || !many_ok
            || !typed_ok
            || !unless_ok
            || !targets_ok
        {
            return Err(format!(
                "`{name}`'s `choose` names its ticket, and may name one of the interface's `agent` words, its `choices` besides cancel, whether it is `typed`, the option that allows `many`, the choices its status rules out (`unless`), and the `targets` that show it"
            ));
        }
    }
    if let Value::Array(permissions) = &interface["permission"] {
        let (permission, by, any) = permission_of(entry, name, permissions)?;
        match permission {
            Some(p) => out.insert("permission".into(), p),
            None => out.remove("permission"),
        };
        if !by.is_empty() {
            out.insert("permissionBy".into(), Value::Object(by));
        }
        if !any.is_empty() {
            out.insert("permissionAny".into(), Value::Array(any));
        }
        // Every permission the interface declares, which a status source
        // shared by two answers both of (LLP 1133.019 D5: `state` and
        // `addState`), and a ticket or `prefer permission` finds by name.
        out.insert("permissionList".into(), Value::Array(permissions.clone()));
    }
    match &interface["substitute"] {
        Value::Null => {}
        Value::String(s) if s == "implementation" => {
            out.insert("implementation".into(), Value::Bool(true));
        }
        // The runner keeps the interface's declared lists where its
        // implementation is bound, and hands them over (LLP 1133.033 §13).
        Value::String(s) if s == "runner" => {
            out.insert("runner".into(), Value::Bool(true));
        }
        // An arrival the agent's words stand for (LLP 1133.035 D16 item 1):
        // the names a tag in the field settles, raises and ends, read by
        // the runner from any name of the interface.
        Value::Object(forms)
            if forms.len() == 1
                && forms["arrival"].as_object().is_some_and(|a| {
                    ["field", "from", "status", "scan", "write", "lock", "reading", "readingerror"]
                        .iter()
                        .all(|k| a.get(*k).is_some_and(Value::is_string))
                }) =>
        {
            out.insert("arrival".into(), forms["arrival"].clone());
        }
        other => {
            return Err(format!(
                "an interface's `substitute` is \"implementation\", \"runner\" or {{\"arrival\": {{\"field\", \"from\", \"status\", \"scan\", \"write\", \"lock\", \"reading\", \"readingerror\"}}}}, not `{other}`"
            ))
        }
    }
    let check = |ok: bool, what: &str| match ok {
        true => Ok(()),
        false => Err(format!("`{name}`'s {what}")),
    };
    // Each path option, by name, with the access admission checks (LLP
    // 1133.009 D10 item 4).
    let mut paths = Map::new();
    for (option, ty) in object(&entry["options"]) {
        if ty["type"] != "path" {
            continue;
        }
        check(
            matches!(ty["access"].as_str(), Some("read" | "write")),
            &format!("path option `{option}` has an `access` of \"read\" or \"write\""),
        )?;
        paths.insert(option.clone(), ty.clone());
    }
    // An option of a keyed shape (or a list of them) whose keys take a path:
    // each item's string at those keys is one (LLP 1133.006 D8 item 3).
    for (option, ty) in object(&entry["options"]) {
        let Some(keys) = ty
            .as_str()
            .and_then(|t| keyed(&interface["shapes"][bare(t).0]))
        else {
            continue;
        };
        let at: Vec<(&String, &Value)> = keys.iter().filter(|(_, t)| t["type"] == "path").collect();
        if let Some((key, first)) = at.first() {
            check(
                matches!(first["access"].as_str(), Some("read" | "write"))
                    && at.iter().all(|(_, t)| t["access"] == first["access"]),
                &format!(
                    "path key `{key}` has an `access` of \"read\" or \"write\", one for every key"
                ),
            )?;
            let keys: Vec<Value> = at.iter().map(|(k, _)| Value::from(k.as_str())).collect();
            paths.insert(
                option.clone(),
                serde_json::json!({ "type": "path", "access": first["access"], "keys": keys }),
            );
        }
    }
    if !paths.is_empty() {
        out.insert("paths".into(), Value::Object(paths));
    }
    // The fields of an option's records that name a URL or an app file,
    // `{"type", "admit": {field: "net.fetch"|"fs.read"|"fs.write"}}`: each
    // record's are admitted as a fetch's URL and a path option are (LLP
    // 1133.017 D3, a transfer's requests).
    let mut admits = Map::new();
    for (option, ty) in object(&entry["options"]) {
        let Some(fields) = ty.get("admit") else {
            continue;
        };
        let ok = fields.as_object().is_some_and(|f| {
            f.values()
                .all(|c| matches!(c.as_str(), Some("net.fetch" | "fs.read" | "fs.write")))
        });
        check(
            ok,
            &format!("option `{option}`'s `admit` maps fields to \"net.fetch\", \"fs.read\" or \"fs.write\""),
        )?;
        admits.insert(option.clone(), fields.clone());
    }
    if !admits.is_empty() {
        out.insert("admits".into(), Value::Object(admits));
    }
    // The options that name a handle: a read whose every one is empty names
    // no object, and a poll does not ask it again (LLP 1133.009 D10 item 7).
    let handles: Vec<Value> = (object(&entry["options"]).iter())
        .filter(|(_, ty)| ty.as_str().is_some_and(|t| t.trim().starts_with("handle<")))
        .map(|(option, _)| Value::String(option.clone()))
        .collect();
    if !handles.is_empty() {
        out.insert("handleOptions".into(), Value::Array(handles));
    }
    // Each option's bounds and default (`{"type", "min", "max", "default"}`):
    // the bake refuses a literal outside them, admission clamps a computed
    // one, and an omitted one takes the default (LLP 1133.013 D12 item 2).
    let mut bounds = Map::new();
    for (option, ty) in object(&entry["options"]) {
        if !ty.is_object() || ty["type"] == "path" {
            continue;
        }
        let mut b = Map::new();
        for key in ["min", "max", "default"] {
            if let Some(v) = ty.get(key) {
                check(
                    v.is_number(),
                    &format!("option `{option}`'s `{key}` is a number"),
                )?;
                b.insert(key.into(), v.clone());
            }
        }
        if let (Some(min), Some(max)) = (ty["min"].as_f64(), ty["max"].as_f64()) {
            check(
                min <= max,
                &format!("option `{option}`'s `min` ({min}) must not exceed its `max` ({max})"),
            )?;
        }
        bounds.insert(option.clone(), Value::Object(b));
    }
    if !bounds.is_empty() {
        out.insert("bounds".into(), Value::Object(bounds));
    }
    // The options that name a canvas's surface (LLP 1133.013 D12 item 3).
    let surfaces: Vec<Value> = (object(&entry["options"]).iter())
        .filter(|(_, ty)| ty.as_str().is_some_and(|t| t.trim() == "surface"))
        .map(|(option, _)| Value::String(option.clone()))
        .collect();
    if !surfaces.is_empty() {
        out.insert("surfaceOptions".into(), Value::Array(surfaces));
    }
    // The options that take a CSS colour (LLP 1133.022 D10 item 2).
    let colors: Vec<Value> = (object(&entry["options"]).iter())
        .filter(|(_, ty)| ty.as_str().is_some_and(|t| bare(t).0 == "color"))
        .map(|(option, _)| Value::String(option.clone()))
        .collect();
    if !colors.is_empty() {
        out.insert("colorOptions".into(), Value::Array(colors));
    }
    // Where a call writes a shape's name (LLP 1133.016 D15 item 4), which
    // the bake writes as its JSON Schema: an option, or a field of the
    // records an option takes (`tools[].inputSchema`); and the option a
    // typed answer follows.
    let names = shape_names(entry, interface);
    if !names.is_empty() {
        out.insert("shapeNames".into(), Value::Array(names));
    }
    if let Some(by) = entry["answers"]["shape"].as_str() {
        check(
            names_option(entry, by),
            &format!("typed answer follows `{by}`, one of its shape-name options"),
        )?;
        out.insert("answersBy".into(), Value::String(by.to_owned()));
    }
    let option = |name: &Value| {
        name.as_str()
            .is_some_and(|o| !object(&entry["options"])[o].is_null())
    };
    // The options, and whether the answer, that are WebAuthn's dictionaries
    // passed whole: the Rust binding takes `serde_json::Value` for them.
    let json_options: Vec<Value> = (object(&entry["options"]).iter())
        .filter(|(_, ty)| is_json(ty))
        .map(|(option, _)| Value::String(option.clone()))
        .collect();
    if !json_options.is_empty() || is_json(&entry["answers"]) {
        let json =
            serde_json::json!({ "options": json_options, "answers": is_json(&entry["answers"]) });
        out.insert("json".into(), json);
    }
    if entry["contract"] == false {
        out.insert("dataOnly".into(), Value::Bool(true));
    }
    // The options the bake requires a literal for (LLP 1133.026 D19 item 4:
    // a `read` list the Android manifest derives each permission from).
    let literal: Vec<Value> = (object(&entry["options"]).iter())
        .filter(|(_, ty)| ty["literal"] == true)
        .map(|(option, _)| Value::String(option.clone()))
        .collect();
    if !literal.is_empty() {
        out.insert("literal".into(), Value::Array(literal));
    }
    // The options whose literals are the app's declarations, a list of
    // records each named by its `declares` field (LLP 1133.004 stage 2: the
    // actions a notification category shows, registered at launch).
    let declares: Map<String, Value> = (object(&entry["options"]).iter())
        .filter(|(_, ty)| ty["literal"] == true)
        .filter_map(|(option, ty)| Some((option.clone(), ty["declares"].as_str()?.into())))
        .collect();
    if !declares.is_empty() {
        out.insert("declares".into(), Value::Object(declares));
    }
    // The options that name a handler, each a string literal (LLP 1133.034 D5).
    let handlers: Vec<Value> = (object(&entry["options"]).iter())
        .filter(|(_, ty)| ty.as_str().is_some_and(|t| bare(t).0 == "handler"))
        .map(|(option, _)| Value::String(option.clone()))
        .collect();
    if !handlers.is_empty() {
        out.insert("handlerOptions".into(), Value::Array(handlers));
    }
    if let Value::Array(permissions) = &interface["permission"] {
        permission_templates(entry, name, permissions, &mut out)?;
    }
    for (field, value) in object(entry) {
        match field.as_str() {
            // `{"whenAny": [options], "is": "app"}` holds a call to `app`
            // only when it gives one of those options (LLP 1133.012 D12
            // item 5): a recognition of a track is a capture start, of a
            // file not.
            // `{"none": ["tool", "wake"]}`: refused while any of those is
            // among the call's possible causes (LLP 1133.035 D16 item 6).
            "origin" => check(
                matches!(value.as_str(), Some("app" | "person"))
                    || (value["is"] == "app"
                        && value["whenAny"].as_array().is_some_and(|any| {
                            (any.iter()).all(|o| {
                                o.as_str()
                                    .is_some_and(|o| !object(&entry["options"])[o].is_null())
                            })
                        }))
                    || (value.as_object().is_some_and(|o| o.len() == 1)
                        && value["none"].as_array().is_some_and(|none| {
                            !none.is_empty()
                                && none.iter().all(|w| {
                                    matches!(w.as_str(), Some("device" | "wake" | "tool"))
                                })
                        })),
                "`origin` is \"app\", \"person\", {\"whenAny\": [its options], \"is\": \"app\"}, or {\"none\": [\"device\", \"wake\" or \"tool\"]}",
            )?,
            "foreground" => check(value.is_boolean(), "`foreground` is true or false")?,
            // A `foreground` name admitted while hidden when the app holds a
            // call, on iOS and Android (LLP 1133.033 D10).
            "inCall" => check(value.is_boolean(), "`inCall` is true or false")?,
            // A reader whose origin may not start the name joins a group the
            // app's own readers run (LLP 1133.036 D3).
            "join" => check(value.is_boolean(), "`join` is true or false")?,
            // A source whose answers are the person's own data, which no
            // tool's result may read (LLP 1133.026 D7, D19 item 6).
            "person" => check(value.is_boolean(), "`person` is true or false")?,
            "when" => check(value.is_object(), "`when` is an object of argument values")?,
            "grants" => check(
                value.is_array()
                    || (value.as_object()).is_some_and(|by| by.values().all(argument_grant)),
                "`grants` is a list of lines, or a line per argument: a line, a list of them, or {\"line\", \"matches\": \"target\"} with the code it `refuse`s and what an `omitted` argument stands for (\"page\")",
            )?,
            "withhold" => check(
                (value.as_array()).is_some_and(|paths| paths.iter().all(Value::is_string)),
                "`withhold` is a list of the answer's field paths",
            )?,
            "handles" => check(value.is_object(), "`handles` names each id field's kind")?,
            // A polled source's batch (LLP 1133.013 D12 item 1): the options
            // that bound it and set its rate, on a polled source.
            "samples" => check(
                value.is_object()
                    && ["bound", "frequency"]
                        .iter()
                        .all(|k| value[k].is_null() || option(&value[k]))
                    && !entry["poll"].is_null(),
                "`samples` is an object naming its own options, on a polled source",
            )?,
            // A send that feeds a canvas's input (D12 item 3).
            "feeds" => check(
                value.is_object() && option(&value["surface"]) && option(&value["sensor"]),
                "`feeds` names its surface and sensor options",
            )?,
            // A send made inside the press that asks it (D12 item 5).
            "gesture" => check(value.is_boolean(), "`gesture` is true or false")?,
            // The grant lines a request is satisfied by, narrowest first: a
            // permission decision grants the first the app declares (LLP
            // 1133.018 D13 item 3).
            "asks" => check(
                (value.as_array())
                    .is_some_and(|l| !l.is_empty() && l.iter().all(Value::is_string)),
                "`asks` lists the grant lines that satisfy it, narrowest first",
            )?,
            // A module name that writes the person's store under its line,
            // which derives the line's write permission where a platform
            // splits it (Android's `WRITE_CALENDAR`, D11).
            "writes" => check(value.is_boolean(), "`writes` is true or false")?,
            // What an app that uses the name declares to its platform beside
            // its grant line's own (LLP 1133.026 D19 item 4), by target
            // (`ios`: a usage key, written with the line's purpose;
            // `android`: a permission): a list, derived by the name's use,
            // or per option, a permission for each literal value the app
            // writes, or one for a flag it sets.
            "derives" => check(
                (value.as_object()).is_some_and(|by| {
                    by.iter().all(|(target, d)| {
                        matches!(target.as_str(), "ios" | "android")
                            && (d.as_array().is_some_and(|l| l.iter().all(Value::is_string))
                                || d.as_object().is_some_and(|o| {
                                    o.values().all(|v| {
                                        v.is_string()
                                            || v.as_object().is_some_and(|m| {
                                                m.values().all(Value::is_string)
                                            })
                                    })
                                }))
                    })
                }),
                "`derives` names, for `ios` or `android`, a list of what the name's use declares, or per option a permission for each value or the flag",
            )?,
            // A read of the app's own item, let through under another grant
            // line on the targets named (LLP 1133.019 D11 item 4).
            "owned" => check(
                (value.as_object()).is_some_and(|o| o.values().all(Value::is_string)),
                "`owned` names a grant line for each target",
            )?,
            "poll" => {
                let option = value.as_str().or(value["option"].as_str());
                let default = &value["default"];
                // `while`: the answer's field and the values for which the
                // poll goes on (LLP 1133.016 D15 item 3).
                let during = &value["while"];
                let during_ok = during.is_null()
                    || during.as_object().is_some_and(|w| {
                        w.values().all(|v| {
                            v.as_array()
                                .is_some_and(|vs| vs.iter().all(Value::is_string))
                        })
                    });
                check(
                    option.is_some_and(|o| !object(&entry["options"])[o].is_null())
                        && (default.is_null() || default.is_number())
                        && during_ok,
                    "`poll` names one of its options, or is {\"option\", \"default\", \"while\"}: a default period, and the answer's values it goes on for",
                )?
            }
            // The implementation lays the agent's preferred value over its
            // own answer, since what it does next depends on it (LLP
            // 1133.016 §9: a download started while `downloadable`).
            "overlays" => check(
                value == "implementation",
                "`overlays` is \"implementation\"",
            )?,
            // A send that may start a download (LLP 1133.016 D5, D10): the
            // availability it starts one in, and what the call needs then.
            "download" => check(
                value["when"].is_string(),
                "`download` names the availability `when` it starts one",
            )?,
            // The field path in a call's options that names data sources its
            // implementation may run (`invoke`, LLP 1133.016 D15 item 1); and
            // the handle option whose handlers a call's own handles take.
            "handlers" => check(value.is_string(), "`handlers` is a field path")?,
            // A live source whose last fresh answer seeds the next launch's
            // first frame (LLP 1133.015 D4, LLP 1027 D4).
            "kept" => check(
                value.is_boolean() && entry["live"] == true && !entry["source"].is_null(),
                "`kept` is true or false, on a live source",
            )?,
            // The handler options a pending call may call back through
            // `invoke`, each marked `final` when, once called, it holds the
            // call against its cancel (LLP 1133.034 D16 item 1).
            "callbacks" => check(
                (value.as_object()).is_some_and(|by| {
                    by.iter().all(|(option, spec)| {
                        (object(&entry["options"])[option].as_str())
                            .is_some_and(|t| bare(t).0 == "handler")
                            && spec.is_object()
                            && (spec["final"].is_null() || spec["final"].is_boolean())
                    })
                }),
                "`callbacks` names its handler options, each `{}` or `{\"final\": true}`",
            )?,
            // The package view whose press the web's call adopts (D16 item 7).
            "adopts" => check(
                value.as_str().is_some_and(|v| !interface["views"][v].is_null()),
                "`adopts` names one of the interface's views",
            )?,
            // The dictionaries of each payment method, by `supportedMethods`
            // (D16 item 4): the keys of its `data` and of a modifier's, the
            // grant line it needs, the targets that have it, the keys that
            // exclude one another, and the keys refused with a code.
            "methods" => check(
                (value.as_object()).is_some_and(|by| {
                    by.values().all(|m| {
                        let names = |k: &str| {
                            m[k].is_null()
                                || (m[k].as_array()).is_some_and(|l| l.iter().all(Value::is_string))
                        };
                        names("data")
                            && names("modifier")
                            && names("targets")
                            && names("exclusive")
                            && m["grant"].is_string()
                            && (m["refuse"].is_null() || m["refuse"].is_object())
                    })
                }),
                "`methods` gives each method's `grant`, and lists its `data`, `modifier`, `targets` and `exclusive` keys",
            )?,
            // A send's positional parameters, each one of its options in
            // order, and the group of sends whose calls land in the order
            // they were made (LLP 1133.006 D8 item 1, D2): the binding's.
            "params" => {
                check(
                    (value.as_array()).is_some_and(|p| p.iter().all(option))
                        && object(&entry["options"]).len() == value.as_array().map_or(0, Vec::len),
                    "`params` lists every one of its options, in order",
                )?;
                continue;
            }
            "sequence" => {
                check(value.is_string(), "`sequence` names the group its calls are ordered in")?;
                continue;
            }
            "handlersFrom" => check(
                value.as_str().is_some_and(|o| {
                    (object(&entry["options"])[o].as_str())
                        .is_some_and(|t| t.trim().starts_with("handle<"))
                }),
                "`handlersFrom` names one of its handle options",
            )?,
            _ => continue,
        }
        let key = if field == "grants" {
            "nameGrants"
        } else {
            field
        };
        out.insert(key.into(), value.clone());
    }
    Ok(Value::Object(out).to_string())
}

/// One argument's grant: a line (or any of a list) the app writes when the
/// argument is given, or a line whose target must be the argument's value
/// (`{"line": "auth.passkey", "matches": "target"}`, LLP 1133.011 D6), with
/// the code a refusal answers (`refuse`) and what an omitted argument stands
/// for (`"omitted": "page"`: the page's host on the web; none elsewhere). A
/// path through a list (`methodData[].data.merchantIdentifier`) matches each
/// element whose fields are `when`'s (LLP 1133.034 D13).
fn argument_grant(spec: &Value) -> bool {
    match spec {
        Value::String(_) => true,
        Value::Array(lines) => lines.iter().all(Value::is_string),
        Value::Object(o) => {
            o.get("line").is_some_and(Value::is_string)
                && o.get("matches").is_none_or(|m| m == "target")
                && o.get("refuse").is_none_or(Value::is_string)
                && o.get("omitted").is_none_or(|m| m == "page")
                && o.get("when").is_none_or(Value::is_object)
                && (o.keys()).all(|k| {
                    matches!(
                        k.as_str(),
                        "line" | "matches" | "refuse" | "omitted" | "when"
                    )
                })
        }
        _ => false,
    }
}

/// The permission a name asks, where an interface declares several, each
/// with the grant lines it covers (`"grants"`; LLP 1133.008 D6, LLP 1133.009
/// D3: `camera` and `microphone`). A status source asks its own; a name
/// whose grants are a line per argument asks, per argument, the permission
/// of that argument's line (`permissionBy`; the runtime asks the ones the
/// call's arguments need), and the first as its default; a name with a list
/// of lines asks the permission that covers them; a name with no lines asks
/// none. A name may say which it asks (`"permission"`): one by its name,
/// none (`false`), or `"narrowest"`, the first of its grant lines' that the
/// app declares (`permissionAny`, in the order of its `grants`; LLP
/// 1133.019 D4: an add asks add-only access where the app has that line).
#[allow(clippy::type_complexity)]
fn permission_of(
    entry: &Value,
    name: &str,
    permissions: &[Value],
) -> Result<(Option<Value>, Map<String, Value>, Vec<Value>), String> {
    let lines = |v: &Value| -> Vec<String> {
        match v {
            Value::String(l) => vec![l.clone()],
            Value::Array(ls) => ls
                .iter()
                .filter_map(|l| l.as_str().map(str::to_owned))
                .collect(),
            _ => Vec::new(),
        }
    };
    let covering = |line: &Value| -> Result<Value, String> {
        let wanted = lines(line);
        (permissions.iter())
            .find(|p| lines(&p["grants"]).iter().any(|g| wanted.contains(g)))
            .cloned()
            .ok_or_else(|| {
                format!(
                    "`{name}`'s grant {} is covered by no declared `permission`",
                    wanted.join(" or ")
                )
            })
    };
    if let Some(own) = permissions.iter().find(|p| p["status"] == name) {
        return Ok((Some(own.clone()), Map::new(), Vec::new()));
    }
    match &entry["permission"] {
        Value::Null => {}
        // An admission word, as with one permission: the name asks the
        // permission that covers its grant lines (LLP 1133.030 D12 item 1).
        Value::String(s) if matches!(s.as_str(), "asks" | "request" | "none") => {}
        Value::Bool(false) => return Ok((None, Map::new(), Vec::new())),
        Value::String(s) if s == "narrowest" => {
            let mut any = Vec::new();
            for line in lines(&entry["grants"]) {
                let p = covering(&Value::String(line))?;
                if !any.contains(&p) {
                    any.push(p);
                }
            }
            if any.is_empty() {
                return Err(format!(
                    "`{name}` asks the narrowest permission of no grant lines"
                ));
            }
            return Ok((any.first().cloned(), Map::new(), any));
        }
        Value::String(named) => {
            let p = (permissions.iter())
                .find(|p| p["name"] == named.as_str())
                .ok_or_else(|| {
                    format!("`{name}` asks permission `{named}`, which is not declared")
                })?;
            return Ok((Some(p.clone()), Map::new(), Vec::new()));
        }
        other => {
            let want = "a permission's name, \"narrowest\" or false";
            return Err(format!("`{name}`'s `permission` is {want}, not `{other}`"));
        }
    }
    match &entry["grants"] {
        Value::Object(by_argument) => {
            let mut by = Map::new();
            for (argument, line) in by_argument {
                by.insert(argument.clone(), covering(line)?);
            }
            Ok((by.values().next().cloned(), by, Vec::new()))
        }
        Value::Null => Ok((None, Map::new(), Vec::new())),
        line => Ok((Some(covering(line)?), Map::new(), Vec::new())),
    }
}

/// A name whose permission is chosen by an argument's value (LLP 1133.026
/// D19 item 1): `"permissionBy": {"type": "health.{}"}` asks `health.steps`
/// of `type="steps"`, a platform's word (`apple.quantityType`) before the
/// shared option it beats; `"permissionEach": {"read": "health.{}"}` asks
/// the permission of every listed value, and of every flag the call sets,
/// in one ticket. Each becomes a list of `[option, template]` pairs,
/// `permissionValue` and `permissionEach`, in the order the runtime tries
/// them. A template names a declared permission once `{}` is filled, or
/// one a `<prefix>.*` permission stands for.
fn permission_templates(
    entry: &Value,
    name: &str,
    permissions: &[Value],
    out: &mut Map<String, Value>,
) -> Result<(), String> {
    let declared = |p: &str| {
        (permissions.iter()).any(|d| {
            d["name"].as_str().is_some_and(|n| {
                n == p || n.strip_suffix('*').is_some_and(|pre| p.starts_with(pre))
            })
        })
    };
    for (field, key) in [
        ("permissionBy", "permissionValue"),
        ("permissionEach", "permissionEach"),
    ] {
        let Some(by) = entry[field].as_object() else {
            if !entry[field].is_null() {
                return Err(format!(
                    "`{name}`'s `{field}` maps options to permission names"
                ));
            }
            continue;
        };
        let mut pairs: Vec<(&String, &str)> = Vec::new();
        for (option, template) in by {
            let Some(template) = template.as_str() else {
                return Err(format!(
                    "`{name}`'s `{field}.{option}` is a permission name, `{{}}` for the value"
                ));
            };
            // Each value an enum option can take must name a declared permission.
            let ty = object(&entry["options"])
                .get(option.as_str())
                .cloned()
                .unwrap_or_default();
            let ty = ty
                .as_str()
                .or(ty["type"].as_str())
                .unwrap_or_default()
                .to_owned();
            let members: Vec<String> = match bare(&ty)
                .0
                .strip_prefix("enum<")
                .and_then(|t| t.strip_suffix('>'))
            {
                Some(m) => m.split('|').map(str::to_owned).collect(),
                None => vec!["x".to_owned()],
            };
            if let Some(missing) = members
                .iter()
                .map(|m| template.replace("{}", m))
                .find(|p| !declared(p))
            {
                return Err(format!(
                    "`{name}`'s `{field}.{option}` asks `{missing}`, which is not declared"
                ));
            }
            pairs.push((option, template));
        }
        // A platform's word beats the shared option it stands beside (D10);
        // a list's flags are asked after its values.
        let by_value = key == "permissionValue";
        pairs.sort_by_key(|(option, _)| option.contains('.') != by_value);
        let list = pairs
            .into_iter()
            .map(|(o, t)| serde_json::json!([o, t]))
            .collect();
        out.insert(key.into(), Value::Array(list));
    }
    Ok(())
}
