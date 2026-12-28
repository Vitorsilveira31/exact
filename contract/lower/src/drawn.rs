//! The one look of each control that Exact draws itself (LLP 1172.023.007 D7, LLP 1172.020 E12).
//! The rows go before the author's, so a class or an element's own row wins, and what is written
//! about a box holds for the control.

use contract_syntax::{Attr, Expr, Span};

type Rows = &'static [(&'static str, &'static str)];

/// The app's choice of the renderer that draws the same on every platform.
pub(crate) fn chosen(manifest: Option<&serde_json::Value>) -> bool {
    manifest.is_some_and(|m| m["renderer"] == "uniform")
}

const BUTTON: Rows = &[
    ("display", "flex"),
    ("align-items", "center"),
    ("justify-content", "center"),
    ("box-sizing", "border-box"),
    ("gap", "6px"),
    ("line-height", "20px"),
    ("font-weight", "500"),
];

/// By `-exact-control-size`; a button without one is `medium`.
const SIZES: [(&str, Rows); 4] = [
    (
        "mini",
        &[
            ("font-size", "12px"),
            ("padding", "2px 8px"),
            ("border-radius", "6px"),
        ],
    ),
    (
        "small",
        &[
            ("font-size", "13px"),
            ("padding", "4px 10px"),
            ("border-radius", "8px"),
        ],
    ),
    (
        "large",
        &[
            ("font-size", "17px"),
            ("padding", "14px 20px"),
            ("border-radius", "14px"),
        ],
    ),
    (
        "medium",
        &[
            ("font-size", "15px"),
            ("padding", "8px 14px"),
            ("border-radius", "10px"),
        ],
    ),
];

/// `buttonStyle` by the look its row in the schema names.
const LOOKS: [(&str, Rows); 4] = [
    (
        "text",
        &[
            ("color", INK),
            (":disabled color", FAINT),
            (":active background-color", WASH),
            (":hover background-color", WASH),
        ],
    ),
    (
        "fill",
        &[
            ("color", "light-dark(#ffffff, #1b1b1f)"),
            ("background-color", INK),
            (":disabled color", FAINT),
            (":disabled background-color", WASH),
            (":active background-color", "light-dark(#4a4a52, #c6c6cc)"),
            (":hover background-color", "light-dark(#33333a, #dcdce0)"),
        ],
    ),
    (
        "soft",
        &[
            ("color", INK),
            ("background-color", "light-dark(#1b1b1f24, #f4f4f633)"),
            (":disabled color", FAINT),
            (
                ":active background-color",
                "light-dark(#1b1b1f42, #f4f4f657)",
            ),
            (
                ":hover background-color",
                "light-dark(#1b1b1f30, #f4f4f640)",
            ),
        ],
    ),
    (
        "ua",
        &[
            ("color", INK),
            ("background-color", WASH),
            (":disabled color", FAINT),
            (
                ":active background-color",
                "light-dark(#1b1b1f2e, #f4f4f640)",
            ),
            (
                ":hover background-color",
                "light-dark(#1b1b1f1c, #f4f4f62b)",
            ),
        ],
    ),
];

const INK: &str = "light-dark(#1b1b1f, #f4f4f6)";
const FAINT: &str = "light-dark(#1b1b1f66, #f4f4f666)";
const WASH: &str = "light-dark(#1b1b1f12, #f4f4f61f)";

/// What an author can say of a platform's button that is one of the rows here.
pub(crate) const FACE: [&str; 3] = ["buttonStyle", "-exact-control-size", "-exact-corner-style"];

/// The rows of a button whose look is not the author's own.
pub(crate) fn button(attrs: &[&Attr], span: Span) -> Vec<Attr> {
    let said = |name| {
        let mut said = attrs.iter().rev().filter(|a| a.name == name);
        said.find_map(|a| match &a.value {
            Expr::Str(value, _) => Some(&**value),
            _ => None,
        })
    };
    let look = said("buttonStyle").and_then(exact_kernel_style::generated::button_style);
    let look = match look.map_or("ua", |style| style.look) {
        "glass" => "ua",
        "glass-fill" => "fill",
        look => look,
    };
    let rows = |sheet: &'static [(&str, Rows)], name| {
        let named = sheet.iter().find(|(n, _)| Some(*n) == name);
        named.unwrap_or(&sheet[sheet.len() - 1]).1
    };
    let corner = match said("-exact-corner-style") {
        Some("small") => Some("6px"),
        Some("medium") => Some("10px"),
        Some("large") => Some("16px"),
        Some("capsule" | "circle") => Some("999px"),
        _ => None,
    };
    BUTTON
        .iter()
        .chain(rows(&SIZES, said("-exact-control-size")))
        .chain(rows(&LOOKS, Some(look)))
        .copied()
        .chain(corner.map(|radius| ("border-radius", radius)))
        .map(|(name, value)| Attr {
            name: name.into(),
            value: match value.parse() {
                Ok(number) => Expr::Number(number, span),
                Err(_) => Expr::Str(value.into(), span),
            },
            span,
            written: crate::IMPLIED,
        })
        .collect()
}
