//! `requestPinWidget(kind="…")` of `@exact/device`, which offers one of the app's widgets
//! (LLP 1126.000 D16). Android takes no unknown widget, so the build knows each that is offered.
use crate::reminders::{literal, written};
use crate::{modules::calls, CompileError, Manifest};
use contract_syntax::{Expr, File, Span};
use exact_module_schema::local::{device, provider_interface};
use exact_plan::Plan;

pub(super) fn check_manifest(file: &File, manifest: &Manifest) -> Result<(), Vec<CompileError>> {
    let mut errors = Vec::new();
    calls(file, &mut |name, args, span| {
        let offers = file.modules.iter().any(|m| {
            m.name == name
                && provider_interface(&m.package) == device::PACKAGE_ID
                && m.declared == device::REQUEST_PIN_WIDGET
        });
        // The compiler has made one record of the call's options.
        if let (true, [Expr::Call(_, options, _)]) = (offers, args) {
            errors.extend(check(options, manifest, span).err());
        }
    });
    errors.is_empty().then_some(()).ok_or(errors)
}

fn check(options: &[Expr], manifest: &Manifest, call: Span) -> Result<(), CompileError> {
    let refuse = |id: &str, span, message| CompileError {
        pass: "bake",
        id: id.into(),
        message,
        span,
        file: None,
        related: Box::new([]),
    };
    let undeclared = |span, message| refuse("contract-module-declared", span, message);
    let argument = |span, message| refuse("contract-module-argument", span, message);
    let kind = named(options, "kind");
    let Some((kind, span)) = kind.and_then(literal) else {
        return Err(argument(
            kind.map_or(call, Expr::span),
            "Write `kind` as text: the `kind` of an entry of `widgets` in app.json.".into(),
        ));
    };
    let widgets = manifest.widgets();
    let widgets = widgets.map_err(|message| undeclared(span, message))?;
    let widget = widgets.iter().find(|widget| widget.kind == kind);
    let Some(widget) = widget.filter(|widget| widget.on_home_screen()) else {
        return Err(undeclared(span, format!("Add an entry with the kind `{kind}` and the family `systemSmall`, `systemMedium` or `systemLarge` to `widgets` in app.json, or pass the `kind` of one that is there.")));
    };
    let Some(choices) = written(options, "configuration") else {
        return Ok(());
    };
    if widget.configuration.is_none() {
        return Err(undeclared(choices.span(), format!("The widget `{kind}` has no choices. Remove `configuration` from the call, or add a `configuration` to the widget in app.json.")));
    }
    let Expr::List(choices, _) = choices else {
        return Ok(());
    };
    for choice in choices {
        let Expr::Call(_, fields, _) = choice else {
            continue;
        };
        let Some((name, span)) = named(fields, "name").and_then(literal) else {
            continue;
        };
        let parameters = widget.configuration.iter().flat_map(|c| &c.parameters);
        let Some(parameter) = parameters.into_iter().find(|p| p.name == name) else {
            return Err(undeclared(span, format!("The `configuration` of the widget `{kind}` in app.json has no parameter `{name}`. Add it there, or pass the `name` of one that it has.")));
        };
        let Some((value, span)) = named(fields, "value").and_then(literal) else {
            continue;
        };
        let mut known = parameter.values.iter().map(|(known, _)| known);
        if parameter.entity.is_none() && !known.any(|known| known == value) {
            return Err(undeclared(span, format!("The parameter `{name}` of the widget `{kind}` in app.json has no value `{value}`. Add it there, or pass one that it has.")));
        }
    }
    Ok(())
}

fn named<'a>(args: &'a [Expr], name: &str) -> Option<&'a Expr> {
    args.iter().find_map(|arg| match arg {
        Expr::NamedArg(given, value, _) if given == name => Some(&**value),
        _ => None,
    })
}

/// Whether the app offers a widget. `needs` names the app that this one would have to be, if its
/// build has no widgets.
pub fn offers_widgets(plan: &Plan, needs: Option<&str>) -> Result<bool, Vec<CompileError>> {
    let offers = plan.modules.iter().any(|row| {
        provider_interface(plan.str(row.package)) == device::PACKAGE_ID
            && plan.str(row.declared) == device::REQUEST_PIN_WIDGET
    });
    let Some(needs) = needs.filter(|_| offers) else {
        return Ok(offers);
    };
    let message = format!("`requestPinWidget` needs {needs}. Remove the call from this build.");
    Err(vec![crate::placed::refusal(message, Span::default())])
}
