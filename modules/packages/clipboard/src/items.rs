use super::*;

const LIMIT: usize = 256;
const INVALID: &str = "INVALID_ITEMS";
const LARGE: &str = "PAYLOAD_TOO_LARGE";

pub(super) fn shape() -> ShapeDecl {
    ShapeDecl {
        name: "ClipboardItem".into(),
        fields: [
            ("text", "Public plain text."),
            ("type", "Private x-exact/ type."),
            ("data", "Session-private payload."),
        ]
        .into_iter()
        .map(|(name, doc)| FieldDecl {
            name: name.into(),
            ty: TypeRef::String {
                max_bytes: Some(MAX_READ_BYTES as _),
            },
            optional: false,
            doc: doc.into(),
        })
        .collect(),
        doc: "One copied item.".into(),
    }
}

pub(super) fn write() -> OperationDecl {
    OperationDecl {
        name: WRITE_ITEMS.into(),
        slice: ITEMS.into(),
        affinity: ExecutionAffinity::Pool,
        sync_from_owner: false,
        args: vec![FieldDecl {
            name: ITEMS.into(),
            ty: TypeRef::List {
                item: Box::new(TypeRef::Named {
                    name: "ClipboardItem".into(),
                }),
                max_len: Some(LIMIT as _),
            },
            optional: false,
            doc: "Items in paste order.".into(),
        }],
        result: TypeRef::Bool,
        errors: vec![
            INVALID.into(),
            LARGE.into(),
            "PASTEBOARD_WRITE_FAILED".into(),
        ],
        resources: vec![ResourceKey::new(PACKAGE_ID, "pasteboard")],
        coordinators: vec![],
        contention: ContentionPolicy::Queue,
        retain_lease_across_callbacks: false,
        callbacks: vec![],
        durable: None,
        grants: vec![GrantSpec::Capability {
            name: "clipboard.write".into(),
        }],
        read_only: false,
        requires_user_activation: true,
        requires_foreground: true,
        doc: "Copy ordered items and expose only their text to other sessions.".into(),
    }
}

pub(super) fn copy(value: Option<&Json>) -> Result<Json, String> {
    let items = value
        .and_then(Json::as_array)
        .filter(|v| !v.is_empty())
        .ok_or(INVALID)?;
    if items.len() > LIMIT
        || items.iter().any(|item| {
            ["text", "type", "data"].iter().any(|field| {
                item[field]
                    .as_str()
                    .is_some_and(|s| s.len() > MAX_READ_BYTES)
            })
        })
    {
        return Err("invalidArgument".into());
    }
    let mut remaining = MAX_READ_BYTES;
    for item in items {
        let field = |key: &str| item[key].as_str().ok_or(INVALID);
        let (text, kind, data) = (field("text")?, field("type")?, field("data")?);
        remaining = remaining
            .checked_sub(text.len() + kind.len() + data.len())
            .ok_or(LARGE)?;
        let name = kind.strip_prefix("x-exact/").ok_or(INVALID)?;
        if text.trim().is_empty()
            || name.is_empty()
            || !name
                .bytes()
                .all(|b| b.is_ascii_alphanumeric() || b"-._+".contains(&b))
        {
            return Err(INVALID.into());
        }
    }
    Ok(json!({"text":items[0]["text"], "html":null, "items":items}))
}
