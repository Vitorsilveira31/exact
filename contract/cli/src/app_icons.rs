//! Refuse a choice of an app icon that `app.json` does not list.

use crate::{
    modules::calls,
    reminders::{literal, written},
    CompileError, Manifest,
};
use contract_syntax::{Expr, File};
use exact_module_schema::local::{app_icon, provider_interface};

pub(super) fn check_manifest(file: &File, manifest: &Manifest) -> Result<(), Vec<CompileError>> {
    let mut errors = Vec::new();
    calls(file, &mut |name, args, _| {
        let sets = file.modules.iter().any(|m| {
            m.name == name
                && m.declared == app_icon::SET
                && provider_interface(&m.package) == app_icon::PACKAGE_ID
        });
        // The compiler has made one record of the call's options.
        let [Expr::Call(_, options, _)] = args else {
            return;
        };
        let Some((icon, span)) = written(options, "icon")
            .and_then(literal)
            .filter(|(icon, _)| sets && !manifest.alternate_icon_names().any(|name| name == *icon))
        else {
            return;
        };
        errors.push(CompileError {
            pass: "bake",
            id: "contract-module-declared".into(),
            message: format!("List the icon `{icon}` in `alternate_icons` of app.json, or pass the name of a listed icon."),
            span,
            file: None,
            related: Box::new([]),
        });
    });
    errors.is_empty().then_some(()).ok_or(errors)
}
