//! Select and validate the local transfer presenter from the decoded plan.
use super::*;
use exact_plan::EventKind::*;

fn local_type(name: &str) -> bool {
    name.strip_prefix("x-exact/").is_some_and(|suffix| {
        !suffix.is_empty()
            && suffix
                .bytes()
                .all(|b| b.is_ascii_alphanumeric() || b"-._+".contains(&b))
    })
}

/// Why no presenter with transfers fits the app.
pub(super) fn refusal(p: &Plan) -> &'static str {
    if interactions(p, false).motion {
        "A Linux window with gestures, transitions, animations or transforms cannot drag. Remove them from the Linux entry, or remove the drag sources and drop targets."
    } else {
        "A Linux window cannot drag in an app with a collection, a document store, native modules, Rust queries, live activities, signed updates, server regions or a game. Remove the drag sources and drop targets from the Linux entry, and move the item with a button."
    }
}

/// The packager writes `fs.read` lines, and only for the presenter that opens app files.
pub(super) fn check_reads(app: &App, p: &Plan) -> Result<(), String> {
    use exact_grants::{Grant, GrantSet};
    #[cfg(feature = "script")]
    let opens = app.provider(p) == Provider::DataTransfer(DataWindow::ScriptHttp);
    #[cfg(not(feature = "script"))]
    let opens = false;
    if !opens
        || !p
            .bindings
            .iter()
            .any(|b| exact_core_plan::BindingKey::is_prop(&b, PropId::TransferFiles))
    {
        return Err(format::DRAG_READS.into());
    }
    let grants = GrantSet::parse(&app.drag_reads)
        .map_err(|e| format!("damaged `fs.read` lines of a Linux drag: {e}"))?;
    if grants
        .iter()
        .any(|grant| !matches!(grant, Grant::FsRead(_)))
    {
        return Err("A Linux drag takes only `fs.read` lines".into());
    }
    Ok(())
}

pub(super) fn validate(p: &Plan) -> Result<(), String> {
    use PropId::*;
    let mut offer = false;
    let mut local = false;
    for node in p.nodes.iter() {
        let kind = NodeType::from_wire(node.node_type);
        let prop = |key: PropId| {
            node.bindings
                .iter()
                .map(|i| p.binding(i))
                .find(|b| b.kind == BindingKind::Prop && b.id == key as u16)
        };
        let handles = |event| node.handlers.iter().any(|i| p.handler(i).event == event);
        for key in [TransferType, DropAccept] {
            if let Some(b) = prop(key) {
                if !exact_core_plan::literal_value(p, &b)
                    .is_some_and(|v| v.as_str().is_some_and(local_type))
                {
                    return Err(match key {
                        DropAccept => DROP_REPAIR.into(),
                        _ => "On Linux, a transfer type is one literal type of your app, such as `x-exact/card`".into(),
                    });
                }
            }
        }
        if prop(Springload).is_some()
            && (kind != Some(NodeType::Pressable) || prop(Href).is_none() || p.router.is_none())
        {
            return Err("Linux spring loading needs a link and an app router".into());
        }
        let draggable = prop(Draggable).is_some();
        let shape = prop(LiftInset).is_some();
        let background = prop(LiftBackground);
        if shape != prop(LiftRadius).is_some() || ((shape || background.is_some()) && !draggable) {
            return Err("Linux lift styles need a draggable link and both shape lengths".into());
        }
        if let Some(b) = background {
            if !exact_core_plan::literal_value(p, &b).is_some_and(|v| {
                v.as_str()
                    .and_then(exact_core_plan::native_tables::LiftBackground::parse)
                    .is_some()
            }) {
                return Err("Use a literal lift background role, auto or transparent".into());
            }
        }
        let text = prop(TransferText);
        let html = prop(TransferHtml);
        let pictures = prop(TransferPictures).is_some();
        let files = prop(TransferFiles).is_some();
        let names = prop(TransferNames).is_some();
        let typed = prop(TransferType).is_some();
        let data = prop(TransferData).is_some();
        let effect = prop(TransferEffect);
        let card =
            text.is_some() || html.is_some() || pictures || typed || data || effect.is_some();
        // A typed item without a public form never leaves the session.
        let private = typed && data && text.is_none() && html.is_none() && !pictures;
        if draggable || card || files || names || handles(Dragstart) || handles(Dragend) {
            if kind != Some(NodeType::Pressable) || prop(Href).is_none() || !draggable {
                return Err("Linux drag sources need a draggable link".into());
            }
            if files || names {
                if card || !(files && names) {
                    return Err("Linux photo collections require only files and names".into());
                }
            } else {
                if effect.is_some() && !private {
                    return Err("On Linux only an item without public data can move".into());
                }
                if !private && (text.is_none() || (pictures && html.is_none()) || typed != data) {
                    return Err("Linux cards require text, HTML for pictures and paired local type and data".into());
                }
                for b in [text, html].into_iter().flatten() {
                    if exact_core_plan::literal_value(p, &b)
                        .is_some_and(|v| v.as_str().is_none_or(|s| s.contains('\0')))
                    {
                        return Err("Linux drag text and HTML must be strings without NUL".into());
                    }
                }
            }
            offer = true;
        }
        let accepts = prop(DropAccept).is_some();
        local |= accepts || handles(Dragenter) || handles(Dragover) || handles(Dragleave);
        if accepts != handles(Drop) || (!accepts && prop(DropReject).is_some()) {
            return Err("Linux drop targets need dropAccept and a drop handler".into());
        }
        if (accepts || handles(Dragenter) || handles(Dragover) || handles(Dragleave))
            && !matches!(
                kind,
                Some(NodeType::View | NodeType::Pressable | NodeType::ScrollView | NodeType::List)
            )
        {
            return Err("Linux drop listeners need a container, link, scroll view or list".into());
        }
    }
    if local && !offer {
        return Err("Linux local drop targets need a drag source in the same app".into());
    }
    Ok(())
}
