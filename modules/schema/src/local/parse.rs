//! Compile the public surface using Contract's existing type parser.
use super::*;
use contract_syntax::{parse, TypeExpr};
use serde_json::{json, Value};

fn ty(expr: &TypeExpr) -> Result<TypeRef, String> {
    Ok(match expr {
        TypeExpr::Named(n, _) => match n.as_str() {
            "bool" | "boolean" => TypeRef::Bool,
            "string" => TypeRef::String { max_bytes: None },
            "bytes" => TypeRef::Bytes { max_bytes: None },
            "number" => TypeRef::Float {
                min: None,
                max: None,
            },
            "int" => TypeRef::Int {
                min: None,
                max: None,
            },
            other => TypeRef::Named { name: other.into() },
        },
        TypeExpr::Id(entity, contract_syntax::IdCarrier::String, _) => TypeRef::Id {
            entity: entity.clone(),
        },
        TypeExpr::Id(entity, contract_syntax::IdCarrier::Number, _) => {
            return Err(format!(
                "local modules require string IDs. Use `Id<{entity}>`"
            ));
        }
        TypeExpr::Option(t, _) => TypeRef::Option {
            inner: Box::new(ty(t)?),
        },
        TypeExpr::List(t, _) => TypeRef::List {
            item: Box::new(ty(t)?),
            max_len: None,
        },
        TypeExpr::BoundedList(t, n, _) => TypeRef::List {
            item: Box::new(ty(t)?),
            max_len: Some(n.get()),
        },
        TypeExpr::Enum(..) => {
            return Err(
                r#"name the choices above `module:`, as in `enum Mode = "read" | "write"`, and use the name here"#.into(),
            )
        }
        _ => return Err("expected a scalar, named record or enum, list or option".into()),
    })
}

fn field(f: &contract_syntax::Field) -> Result<FieldDecl, String> {
    Ok(FieldDecl {
        name: f.name.clone(),
        ty: ty(&f.ty)?,
        optional: false,
        doc: String::new(),
    })
}

fn fields(text: &str) -> Result<Vec<FieldDecl>, String> {
    if text.trim().is_empty() {
        return Ok(Vec::new());
    }
    let src = format!("type Arguments = {{ {text} }}\n");
    let parsed = parse(&src).map_err(|e| e.message)?;
    let [shape] = parsed.shapes.as_slice() else {
        return Err("expected a field list".into());
    };
    let mut names = BTreeSet::new();
    shape
        .fields
        .iter()
        .map(|f| {
            if !names.insert(&f.name) {
                return Err(format!("duplicate argument {}", f.name));
            }
            field(f)
        })
        .collect()
}

fn single(text: &str) -> Result<FieldDecl, String> {
    let mut list = fields(text)?;
    if list.len() != 1 {
        return Err("expected one field".into());
    }
    Ok(list.remove(0))
}

fn result(text: &str) -> Result<TypeRef, String> {
    if text == "unit" {
        Ok(TypeRef::Unit)
    } else {
        Ok(single(&format!("result: {text}"))?.ty)
    }
}

fn signature(text: &str) -> Result<(&str, Vec<FieldDecl>, &str), String> {
    let (name, rest) = text.split_once('(').ok_or("expected name(arguments)")?;
    let (args, end) = rest.split_once(')').ok_or("missing closing parenthesis")?;
    if !is_ident(name) {
        return Err(format!(
            "invalid name {name:?}. Use an identifier starting with an ASCII letter, such as `readItem`"
        ));
    }
    Ok((name, fields(args)?, end.trim()))
}

fn stream_mode(s: &str) -> Result<StreamContract, String> {
    if s == "latest-value" {
        return Ok(StreamContract::LatestValue { window_ms: 16 });
    }
    let (mode, cap) = s
        .strip_suffix(')')
        .and_then(|s| s.split_once('('))
        .ok_or("a stream needs latest-value, lossless(n) or loss-tolerant(n)")?;
    let capacity = cap
        .parse::<u32>()
        .ok()
        .filter(|n| *n > 0)
        .ok_or("a stream needs positive capacity")?;
    match mode {
        "lossless" => Ok(StreamContract::Lossless { capacity }),
        "loss-tolerant" => Ok(StreamContract::LossTolerant { capacity }),
        _ => Err("unknown stream policy".into()),
    }
}

/// The declared enums, whose members are the wire strings.
fn enums(header: &contract_syntax::File) -> Result<Vec<EnumDecl>, String> {
    if let Some(e) = header.enums.first() {
        return Err(format!(
            r#"line {}: write the choices of `enum {1}` as strings, as in `enum {1} = "read" | "write"`"#,
            e.span.line, e.name
        ));
    }
    let vocabs = header.names.vnext().map(|v| &v.enum_vocabs);
    vocabs
        .into_iter()
        .flatten()
        .map(|(name, vocab)| {
            if let Some(default) = &vocab.default {
                return Err(format!(
                    "line {}: remove `*` before {default:?}: a module's enum has no default",
                    vocab.span.line
                ));
            }
            Ok(EnumDecl {
                name: name.clone(),
                members: vocab.values.clone(),
                doc: String::new(),
            })
        })
        .collect()
}

fn view_member(
    view: &mut ViewDecl,
    text: &str,
    defaults: &mut BTreeMap<String, Value>,
) -> Result<String, String> {
    let (kind, raw) = text
        .split_once(' ')
        .ok_or("expected prop, event or command")?;
    Ok(match kind {
        "prop" => {
            let (field, default) = raw
                .split_once('=')
                .map_or((raw, None), |(l, r)| (l, Some(r.trim())));
            let prop = single(field.trim())?;
            if let Some(literal) = default {
                let v: Value = serde_json::from_str(literal)
                    .map_err(|err| format!("invalid default: {err}"))?;
                let valid = match prop.ty {
                    TypeRef::String { .. } | TypeRef::Id { .. } => v.is_string(),
                    TypeRef::Int { .. } => v.is_i64(),
                    TypeRef::Float { .. } => v.is_number(),
                    TypeRef::Bool => v.is_boolean(),
                    TypeRef::Option { .. } => v.is_null(),
                    // `named_defaults` checks the choice once the imported types are known.
                    TypeRef::Named { .. } => v.is_string(),
                    _ => false,
                };
                if !valid {
                    return Err(format!("default has wrong type for {}", prop.name));
                }
                defaults.insert(prop.name.clone(), v);
            }
            let n = prop.name.clone();
            view.props.push(prop);
            n
        }
        "event" => {
            let (name, mut args, end) = signature(raw)?;
            if args.len() > 1 || !end.is_empty() {
                return Err("an event takes zero or one payload".into());
            }
            view.events.push(ViewEventDecl {
                name: name.into(),
                payload: args.pop().map_or(TypeRef::Unit, |arg| arg.ty),
                doc: String::new(),
            });
            name.into()
        }
        "command" => {
            let (name, args, end) = signature(raw)?;
            let (result, end) = match end.strip_prefix("->") {
                None => (TypeRef::Unit, end),
                Some(answer) => match answer.trim().rsplit_once(char::is_whitespace) {
                    Some((ty, "once")) if ty.trim() != "unit" => (result(ty.trim())?, "once"),
                    Some((ty, _)) if ty.trim() == "unit" => {
                        return Err(format!("omit `-> unit`: command {name}(…) once"));
                    }
                    _ => {
                        return Err(format!(
                            "a command that answers runs once. Write `command {name}(…) -> Type once`"
                        ));
                    }
                },
            };
            let replay = match end {
                "once" => ViewReplayPolicy::Once,
                "replay-safe" => ViewReplayPolicy::ReplaySafe,
                "coalesce-latest" => ViewReplayPolicy::CoalesceLatest,
                _ => return Err("expected once, replay-safe or coalesce-latest".into()),
            };
            view.commands.push(ViewCommandDecl {
                name: name.into(),
                args,
                result,
                replay,
                doc: String::new(),
            });
            name.into()
        }
        _ => return Err(format!("unknown view member {kind}")),
    })
}

/// Checks each default of a named type, which only an enum can have.
pub(super) fn named_defaults(unit: &Interface) -> Result<(), String> {
    for view in &unit.schema.views {
        for prop in &view.props {
            let (TypeRef::Named { name }, Some(default)) =
                (&prop.ty, unit.defaults[&view.name].get(&prop.name))
            else {
                continue;
            };
            let declared = unit.schema.enums.iter().find(|e| e.name == *name);
            if !declared.is_some_and(|e| e.members.iter().any(|m| default == m.as_str())) {
                return Err(format!(
                    "default has wrong type for {} of {}: {default} is not a choice of {name}",
                    prop.name, view.name
                ));
            }
        }
    }
    Ok(())
}

fn member(schema: &mut ModuleSchema, line: &str) -> Result<Option<String>, String> {
    let (kind, text) = line
        .split_once(' ')
        .ok_or("expected a module member with a name")?;
    let name = match kind {
        "async" | "present" | "read" => {
            let (name, args, end) = signature(text)?;
            let ret = end
                .strip_prefix("->")
                .ok_or("expected -> and a result type")?
                .trim();
            let main = kind == "present";
            schema.operations.push(OperationDecl {
                affinity: if main {
                    ExecutionAffinity::Main
                } else {
                    ExecutionAffinity::Pool
                },
                requires_foreground: main,
                read_only: kind == "read",
                requires_user_activation: main,
                ..OperationDecl::reading(name, "core", args, result(ret)?)
            });
            name
        }
        "stream" => {
            let (decl, mode) = text
                .rsplit_once(' ')
                .ok_or("stream needs a delivery policy")?;
            let (field, args) = if decl.contains('(') {
                let (name, args, end) = signature(decl)?;
                let ty = end
                    .strip_prefix(':')
                    .ok_or("expected : and a stream item type")?;
                if args.is_empty() {
                    return Err(format!(
                        "omit () for a parameterless stream: stream {name}:{ty} {mode}"
                    ));
                }
                (single(&format!("{name}:{ty}"))?, args)
            } else {
                (single(decl)?, Vec::new())
            };
            schema.streams.push(StreamDecl {
                name: field.name.clone(),
                slice: "core".into(),
                args,
                item: field.ty,
                contract: stream_mode(mode)?,
                grants: vec![],
                doc: String::new(),
            });
            return Ok(Some(field.name));
        }
        "value" => {
            let f = single(text)?;
            schema.published_values.push(PublishedValueDecl {
                name: f.name.clone(),
                slice: "core".into(),
                ty: f.ty,
                doc: String::new(),
            });
            return Ok(Some(f.name));
        }
        "view" => {
            let tag = text.strip_suffix(':').ok_or("expected view tag-name:")?;
            if !is_slug(tag) || !tag.contains('-') {
                return Err("view tags must be hyphenated slugs".into());
            }
            schema.views.push(ViewDecl {
                name: tag.into(),
                slice: "core".into(),
                props: vec![],
                commands: vec![],
                events: vec![],
                grants: vec![],
                doc: String::new(),
            });
            tag
        }
        "requires" => {
            if text == calls::PUSH && schema.package_id != calls::PACKAGE_ID {
                return Err(apple::NO_PUSH.into());
            }
            if install::group_id(text).is_none()
                && (text.is_empty() || !text.split('.').all(|s| is_slug(s) || is_ident(s)))
            {
                return Err("expected a capability name".into());
            }
            schema.slices[0]
                .grants
                .push(GrantSpec::Capability { name: text.into() });
            return Ok(None);
        }
        _ => return Err(format!("unknown module member {kind}")),
    };
    Ok(Some(name.into()))
}

pub(super) fn read(
    text: &str,
    id: &str,
) -> Result<(Interface, Vec<contract_syntax::UseDecl>), String> {
    let lines: Vec<_> = text.lines().collect();
    let start = lines
        .iter()
        .position(|l| l.trim_end() == "module:")
        .ok_or("expected a module: block")?;
    let mut prefix = lines[..start].join("\n");
    prefix.push('\n');
    for (i, line) in prefix.lines().enumerate() {
        if !(line.is_empty()
            || line.starts_with([' ', '}'])
            || line.starts_with("type ")
            || line.starts_with("enum ")
            || line.starts_with("use ")
            || line.starts_with("//"))
        {
            return Err(format!(
                "line {}: expected a type, enum or use declaration",
                i + 1
            ));
        }
    }
    // A field keeps the name of its enum here. `parse` would write the members in its place.
    let header = contract_syntax::parse_source_partial_raw(&prefix, 0).map_err(|mut refused| {
        let e = refused.errors.swap_remove(0);
        format!("line {}: {}", e.span.line, e.message)
    })?;
    let mut schema: ModuleSchema = serde_json::from_value(json!({
        "package_id":id,"kind":"app-local","version":"1",
        "slices":[{"name":"core","link_unit":format!("local_{}",id[6..].replace('-',"_"))}],
        "providers":[{"name":"default","targets":[]}]
    }))
    .map_err(|e| e.to_string())?;
    schema.enums = enums(&header)?;
    for s in header.shapes {
        schema.shapes.push(ShapeDecl {
            name: s.name,
            fields: s.fields.iter().map(field).collect::<Result<_, _>>()?,
            doc: String::new(),
        });
    }
    let mut defaults = BTreeMap::new();
    let mut push_line = None;
    let mut in_view = false;
    let mut names = BTreeSet::new();
    let mut rest = lines.iter().enumerate().skip(start + 1);
    while let Some((i, raw)) = rest.next() {
        let mut line = raw.trim_end().to_owned();
        if line.is_empty() || line.trim_start().starts_with("//") {
            continue;
        }
        // A prop has no argument list, and its default can hold a parenthesis.
        let listed = !line.trim_start().starts_with("prop ");
        while listed && line.matches('(').count() > line.matches(')').count() {
            let Some((_, next)) = rest.next() else { break };
            if !next.trim_start().starts_with("//") {
                line = format!("{line} {}", next.trim());
            }
        }
        let error = |e: String| format!("line {}: {e}", i + 1);
        let indent = line.len() - line.trim_start().len();
        let words: Vec<_> = line.split_whitespace().take(2).collect();
        if let [kind @ ("type" | "enum" | "use"), name] = words[..] {
            return Err(error(format!(
                "write `{kind} {name}` above `module:`, at the start of its line"
            )));
        }
        if indent == 4 && in_view {
            let v = schema.views.last_mut().unwrap();
            let map = defaults.entry(v.name.clone()).or_default();
            let name = view_member(v, line.trim_start(), map).map_err(error)?;
            if !names.insert(format!("{}.{name}", v.name)) {
                return Err(error(format!("duplicate view member {name}")));
            }
        } else if indent == 2 {
            let text = line.trim_start();
            in_view = text.starts_with("view ");
            if text == PUSH_REQUIREMENT {
                push_line = Some(i as u32 + 1);
            }
            if let Some(name) = member(&mut schema, text).map_err(error)? {
                if !names.insert(name.clone()) {
                    return Err(error(format!("duplicate export {name}")));
                }
            }
        } else {
            return Err(error("incorrect module indentation".into()));
        }
    }
    if names.is_empty() {
        return Err("module has no exports".into());
    }
    Ok((
        Interface {
            schema,
            push_line,
            defaults,
            origins: BTreeMap::new(),
        },
        header.uses,
    ))
}
