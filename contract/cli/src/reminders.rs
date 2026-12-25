//! A reminder's literal `channelId` names a channel that `app.json` declares.

use crate::{modules::calls, CompileError, Manifest};
use contract_syntax::{Expr, File, TemplatePart};
use exact_module_schema::local::{provider_interface, NOTIFICATIONS};

/// The channel that a reminder without `channelId` posts on.
const DEFAULT: &str = "default";

pub(super) fn check_manifest(file: &File, manifest: &Manifest) -> Result<(), Vec<CompileError>> {
    let mut errors = Vec::new();
    calls(file, &mut |name, args| {
        let reminds = file
            .modules
            .iter()
            .any(|m| m.name == name && provider_interface(&m.package) == NOTIFICATIONS);
        let Some((id, span)) = channel(args).filter(|_| reminds) else {
            return;
        };
        if id == DEFAULT || manifest.channel_ids().any(|declared| declared == id) {
            return;
        }
        errors.push(CompileError {
            pass: "bake",
            id: "contract-module-declared".into(),
            message: format!(
                "Declare the channel `{id}` in `host.android.notificationChannels` of app.json, or pass the id of a declared channel."
            ),
            span,
            file: None,
            related: Box::new([]),
        });
    });
    errors.is_empty().then_some(()).ok_or(errors)
}

/// The literal `channelId` in the record that the compiler made of a call's options.
fn channel(args: &[Expr]) -> Option<(&str, contract_syntax::Span)> {
    let [Expr::Call(_, options, _)] = args else {
        return None;
    };
    options.iter().find_map(|option| match option {
        Expr::NamedArg(name, value, _) if name == "channelId" => match &**value {
            Expr::Some(id, _) => match &**id {
                Expr::Str(id, span) => Some((id.as_str(), *span)),
                Expr::Template(parts, span) => match parts.as_slice() {
                    [TemplatePart::Text(id)] => Some((id.as_str(), *span)),
                    _ => None,
                },
                _ => None,
            },
            _ => None,
        },
        _ => None,
    })
}
