//! A browser shell's frame commands by the Navigation API's and WebDriver BiDi's names (@ref
//! LLP 1020.002 D3): `navigate(id, url)`, `traverseHistory(id, delta)`, `reload(id)` or
//! `reload(id, ignoreCache=true)`, `stopLoading(id)` and `clearStorageData(id)`, each by the iframe's `id`. Bare
//! `reload()` stays the development host's reboot. And WebDriver BiDi's `captureScreenshot(id,
//! path, clip=)` (D7), which also takes the `id` of a canvas. Its `clip` is Geometry's `DOMRect`
//! (or a `DOMRectReadOnly`, whose first four fields are the same) in CSS pixels. And `<webview>`
//! `openDevTools(id)` (D11). `openFind(id)` opens the system's Find bar (LLP 1253.002 D7).
//! `replyMessage(id, text)` takes the `id` of a `FrameMessage`.
use super::{err, infer, Scope, Shapes, Ty, TypeError};
use contract_syntax::{Expr, Span};

pub(super) fn is(name: &str) -> bool {
    matches!(
        name,
        "navigate"
            | "traverseHistory"
            | "reload"
            | "stopLoading"
            | "clearStorageData"
            | "replyMessage"
            | "captureScreenshot"
            | "openDevTools"
            | "openFind"
    )
}

pub(super) fn is_dom_rect(ty: Ty) -> bool {
    matches!(ty, Ty::Record(shape) if shape == "DOMRect" || shape == "DOMRectReadOnly")
}

pub(super) fn command_args(
    name: &str,
    args: &[Expr],
    scope: &Scope,
    shapes: &Shapes,
    span: Span,
) -> Result<(), TypeError> {
    if name == "reload" && args.is_empty() {
        return Ok(());
    }
    let usage = match name {
        "navigate" => "`navigate(\"frame-id\", url)`: the iframe's `id` and the URL to load",
        "traverseHistory" => "`traverseHistory(\"frame-id\", delta)`: the iframe's `id` and how far to move through its history, -1 back, 1 forward",
        "reload" => "`reload()` reloads the app; `reload(\"frame-id\")` or `reload(\"frame-id\", ignoreCache=true)` reloads that iframe's page",
        "captureScreenshot" => "`captureScreenshot(\"element-id\", \"app:/tmp/shot.png\")` or `captureScreenshot(\"element-id\", path, clip=DOMRect(x=…, y=…, width=…, height=…))`: the `id` of an iframe or a canvas, the `app:/` file to write, and the part of it to draw, in CSS pixels",
        "clearStorageData" => "`clearStorageData(\"frame-id\")`: the iframe's `id`",
        "openDevTools" => "`openDevTools(\"frame-id\")`: the iframe's `id`",
        "openFind" => "`openFind(\"frame-id\")`: the iframe's `id`",
        "replyMessage" => "`replyMessage(e.id, text)`: the `id` of the `FrameMessage` and the text of the answer",
        _ => "`stopLoading(\"frame-id\")`: the iframe's `id`",
    };
    let wrong = |at| err("type-frame-command", usage, at);
    let (positional, named): (Vec<&Expr>, Vec<&Expr>) =
        args.iter().partition(|a| !matches!(a, Expr::NamedArg(..)));
    let wants: &[Ty] = match name {
        "navigate" | "captureScreenshot" | "replyMessage" => &[Ty::String, Ty::String],
        "traverseHistory" => &[Ty::String, Ty::Number],
        _ => &[Ty::String],
    };
    if positional.len() != wants.len() {
        return wrong(span);
    }
    for (arg, want) in positional.iter().zip(wants) {
        if want.unify(&infer(arg, scope, shapes)?).is_none() {
            return wrong(arg.span());
        }
    }
    for arg in named {
        let Expr::NamedArg(n, value, at) = arg else {
            continue;
        };
        let ok = match (name, n.as_str()) {
            ("reload", "ignoreCache") => Ty::Bool.unify(&infer(value, scope, shapes)?).is_some(),
            ("captureScreenshot", "clip") => is_dom_rect(infer(value, scope, shapes)?),
            _ => false,
        };
        if !ok {
            return wrong(*at);
        }
    }
    Ok(())
}
