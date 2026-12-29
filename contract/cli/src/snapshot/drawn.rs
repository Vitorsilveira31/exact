//! What the iPhone's widget extension and the Android home screen draw (LLP 1126.000 D4, D16). The
//! general admission also serves drivers that draw more.
use super::{entry::reached, *};
use crate::{sources, Manifest, PreflightDiagnostic};
use std::{collections::BTreeMap, path::Path};

const FONTS: [&str; 8] = [
    "system-ui",
    "ui-sans-serif",
    "sans-serif",
    "ui-serif",
    "serif",
    "ui-monospace",
    "monospace",
    "ui-rounded",
];
const LEFT_OUT: &str = "the iPhone widget does not draw it; remove it";

/// The edit that replaces an element without a drawing.
fn element(tag: &str) -> Option<&'static str> {
    match tag {
        "hr" => Some("use a `view` with a height and a `background-color`"),
        _ => None,
    }
}

/// Whether the app's bundle or the system has the picture. The extension cannot open the app's
/// own files or draw SVG.
fn bundled(source: &Expr) -> bool {
    let start = |s: &str| s.starts_with("assets/") || s.starts_with("symbol:");
    let svg = |s: &str| s.to_ascii_lowercase().ends_with(".svg");
    values::choices(source, &|e| match e {
        Expr::Str(s, _) => start(s) && !svg(s),
        Expr::Template(parts, _) => {
            matches!(parts.first(), Some(TemplatePart::Text(s)) if start(s))
                && !matches!(parts.last(), Some(TemplatePart::Text(s)) if svg(s))
        }
        _ => false,
    })
}

/// Whether a length is given, and not left to the picture.
fn sized(length: &Expr) -> bool {
    values::choices(length, &|e| {
        !matches!(e, Expr::None(_)) && !matches!(e, Expr::Str(s, _) if s == "auto")
    })
}

/// Whether a widget's link opens a route: `path(…)`, or a text that starts with one `/`.
fn route(href: &Expr) -> bool {
    let path = |s: &str| s.starts_with('/') && !s.starts_with("//");
    values::choices(href, &|e| match e {
        Expr::Str(s, _) => path(s),
        Expr::Template(parts, _) => {
            matches!(parts.first(), Some(TemplatePart::Text(s)) if path(s) && s != "/")
        }
        Expr::Call(name, ..) => name == "path",
        _ => false,
    })
}

/// The edit that the attributes of a picture, a link or a progress need.
fn content<'a>(tag: &str, attrs: &[&'a Attr], first: Option<&'a Expr>) -> Option<&'static str> {
    let value = |name: &str| attrs.iter().find(|a| a.name == name).map(|a| &a.value);
    if value("href").is_some_and(|href| !route(href)) {
        return Some("a tap opens the app: write a path of one of its routes, such as `/stations`");
    }
    match tag {
        "image" if !value("src").or(first).is_some_and(bundled) => Some(
            "the iPhone widget draws pictures of `assets/`, other than SVG, and `symbol:` names",
        ),
        "image"
            if !["width", "height"]
                .iter()
                .all(|name| value(name).is_some_and(sized)) =>
        {
            Some("give the image a `width` and a `height`")
        }
        "progress" if value("value").is_none() => {
            Some("give it a `value`; the iPhone widget draws no moving progress")
        }
        _ => None,
    }
}

/// Whether `attrs` can make a text italic, if they set its `font-style`.
fn italic(attrs: &[&Attr]) -> Option<bool> {
    let rows = attrs
        .iter()
        .filter_map(|a| contract_lower::style_values(&a.name, &a.value).ok());
    rows.flatten()
        .filter(|(row, _)| row.name() == "font_style")
        .map(|(_, value)| !values::words(&value, &["normal"]))
        .reduce(|a, b| a || b)
}

/// Whether a box in `view` can make the texts in it italic.
fn italic_box(file: &File, view: &[Node]) -> bool {
    Node::walk(view).any(|node| {
        let attrs = match node {
            Node::Element { tag, attrs, .. } if !matches!(tag.as_str(), "text" | "time") => attrs,
            Node::WithStyle { attrs, .. } | Node::Section { attrs, .. } => attrs,
            _ => return false,
        };
        let variants = values::variants(file, attrs);
        variants.iter().any(|attrs| italic(attrs) == Some(true))
    })
}

/// What the iPhone draws and an Android home screen does not. `slanted` says that a box of the
/// widget can make its texts italic.
fn beyond_android(tag: &str, attrs: &[&Attr], slanted: bool) -> Option<&'static str> {
    let value = |name: &str| attrs.iter().find(|a| a.name == name).map(|a| &a.value);
    let ticks = |e: &Expr| !matches!(e, Expr::Str(s, _) if s == "relative");
    let still =
        |e: &Expr| matches!(e, Expr::Str(s, _) if !matches!(s.as_str(), "timer" | "countdown"));
    match tag {
        "time" if !value("format").is_none_or(|e| values::choices(e, &ticks)) => {
            Some("Android has no `relative` time that ticks; write `timer` or `countdown`")
        }
        "time"
            if italic(attrs).unwrap_or(slanted)
                && !value("format").is_none_or(|e| values::choices(e, &still)) =>
        {
            Some("the Android widget draws a time that ticks upright; write `font-style=\"normal\"` on it")
        }
        _ => None,
    }
}

/// The edit that a style on `tag` needs, if the extension does not draw it.
fn style(tag: &str, row: StyleId, value: &Expr, android: bool) -> Option<&'static str> {
    let name = row.name();
    let text = matches!(tag, "text" | "time");
    match name {
        _ if text && (name.starts_with("padding_") || name.starts_with("border_")) => {
            Some("put it on a `column` around the text")
        }
        _ if tag == "image"
            && (name.starts_with("padding_") || name.starts_with("border_"))
            && !name.contains("radius") =>
        {
            Some("put it on a `view` around the image")
        }
        "accent_color" => Some("the iPhone widget draws `progress` in the system's colour; a `view` with a width and a `background-color` takes your own"),
        "symbol_rendering" | "symbol_palette" => Some("the iPhone widget draws a symbol in one colour; remove it"),
        "font_family" => (!values::words(value, &FONTS)).then_some(
            "the iPhone widget has only the system's fonts: write system-ui, ui-serif, ui-rounded or ui-monospace",
        ),
        // The painter of the app's canvas draws these for Android.
        "opacity" | "background_image" | "tint_color" | "object_fit" if android => None,
        "object_fit" => (!values::words(value, &["fill", "contain", "cover"])).then_some("write fill, contain or cover"),
        "overflow_x" | "overflow_y" => (!values::words(value, &["visible"])).then_some("the iPhone widget does not cut a box; remove it"),
        "white_space" => (!values::words(value, &["normal", "nowrap"])).then_some("write normal or nowrap"),
        _ if name.starts_with("border_style_") && android => {
            (!values::words(value, &["solid", "dashed", "dotted", "none", "hidden"])).then_some("write solid, dashed or dotted")
        }
        _ if name.starts_with("border_style_") => {
            (!values::words(value, &["solid", "none", "hidden"])).then_some("the iPhone widget draws a solid border")
        }
        "opacity" | "clip_path" | "background_image" | "tint_color" | "text_indent" | "hyphens"
        | "text_box_trim" | "text_box_edge" | "text_wrap_style" | "font_stretch"
        | "font_variation_settings" | "font_optical_sizing" | "border_spacing" | "overflow_wrap" => {
            Some(LEFT_OUT)
        }
        _ => None,
    }
}

fn attributes<'a>(
    tag: &str,
    attrs: impl IntoIterator<Item = &'a Attr>,
    android: bool,
    out: &mut Vec<CompileError>,
) {
    for attr in attrs {
        let rows = contract_lower::style_values(&attr.name, &attr.value).unwrap_or_default();
        let edit = |(row, value): &(StyleId, Expr)| style(tag, *row, value, android);
        if let Some(edit) = rows.iter().find_map(edit) {
            let message = format!("`{}` on `{tag}`: {edit}", attr.name);
            out.push(refusal("snapshot-undrawn", message, attr.span));
        }
    }
}

fn component(
    file: &File,
    view: &[Node],
    android: bool,
    slanted: bool,
    out: &mut Vec<CompileError>,
) {
    for node in Node::walk(view) {
        let (tag, attrs, first, children, span) = match node {
            Node::Element {
                tag,
                attrs,
                positional,
                children,
                span,
                ..
            } => (tag, attrs, positional.first(), children, span),
            Node::WithStyle { attrs, .. } => {
                attributes("with style", attrs, android, out);
                continue;
            }
            Node::Section { attrs, .. } => {
                attributes("section", attrs, android, out);
                continue;
            }
            _ => continue,
        };
        if let Some(edit) = element(tag) {
            let message = format!("the iPhone widget does not draw `{tag}`; {edit}");
            out.push(refusal("snapshot-undrawn", message, *span));
            continue;
        }
        let nested = |n: &&Node| matches!(n, Node::Element { .. });
        if matches!(tag.as_str(), "text" | "time") {
            if let Some(Node::Element { span, .. }) = Node::walk(children).find(nested) {
                let message = "the iPhone widget draws a `text` in one style; put the pieces beside each other in a `row`";
                out.push(refusal("snapshot-undrawn", message, *span));
            }
        }
        let variants = values::variants(file, attrs);
        let edit = |attrs: &Vec<&'_ Attr>| {
            let beyond = || beyond_android(tag, attrs, slanted);
            android
                .then(beyond)
                .flatten()
                .or_else(|| content(tag, attrs, first))
        };
        if let Some(edit) = variants.iter().find_map(edit) {
            out.push(refusal(
                "snapshot-undrawn",
                format!("`{tag}`: {edit}"),
                *span,
            ));
        }
        attributes(tag, attrs, android, out);
        for class in attrs.iter().filter(|a| a.name == "class") {
            // The general admission reports a class that it cannot read.
            let names = contract_syntax::class::alternatives(&class.value).unwrap_or_default();
            for name in names.into_iter().flatten() {
                let named = file.styles.iter().filter(|s| s.name == name);
                attributes(tag, named.flat_map(|s| &s.attrs), android, out);
            }
        }
    }
}

/// Which placements a locked phone shows: those whose view says `data-privacy="public"`.
fn public(view: &[Node]) -> [bool; 8] {
    let mut shown = [false; 8];
    let regions = view.iter().flat_map(|node| match node {
        Node::Element { children, .. } => std::slice::from_ref(node).iter().chain(children),
        _ => std::slice::from_ref(node).iter().chain(&[]),
    });
    for node in regions {
        let Node::Element { attrs, .. } = node else {
            continue;
        };
        let word = |name: &str| {
            attrs.iter().find_map(|a| match &a.value {
                Expr::Str(value, _) if a.name == name => Some(value.as_str()),
                _ => None,
            })
        };
        let named = |name: &str| {
            word("slot").is_some_and(|slot| name.strip_prefix("expanded.").unwrap_or(name) == slot)
        };
        if let Some(index) = exact_plan::ACTIVITY_PLACEMENTS
            .iter()
            .position(|p| named(p))
        {
            shown[index] = word("data-privacy") == Some("public");
        }
    }
    shown
}

/// Compile the app's widgets and Live Activities, and refuse at its place in the source what the
/// iPhone's extension does not draw.
pub fn compile_drawn(
    app: &Path,
    manifest: &Manifest,
) -> Result<BTreeMap<String, Entry>, Vec<CompileError>> {
    compile_for(app, manifest, false)
}

/// Compile the widgets that the app offers for an Android home screen, and refuse at its place in
/// the source what they do not draw.
pub fn compile_android(
    app: &Path,
    manifest: &Manifest,
) -> Result<BTreeMap<String, Entry>, Vec<CompileError>> {
    let mut entries = compile_for(app, manifest, true);
    for error in entries.as_mut().err().into_iter().flatten() {
        // The two hosts share the rest of the words.
        error.message = error
            .message
            .replace("the iPhone widget", "the Android widget");
    }
    entries
}

fn compile_for(
    app: &Path,
    manifest: &Manifest,
    android: bool,
) -> Result<BTreeMap<String, Entry>, Vec<CompileError>> {
    let declared = |key: &str| manifest.json[key].get(0).is_some();
    if !declared("widgets") && (android || !declared("live_activities")) {
        return Ok(BTreeMap::new());
    }
    let mut entries = compile_entries(app, manifest)?;
    entries.retain(|_, entry| match &entry.declaration {
        Declaration::Widget(widget) => !android || widget.on_home_screen(),
        Declaration::Activity(_) => !android,
        Declaration::Watch(_) => false,
    });
    let located = |all: Vec<PreflightDiagnostic>| {
        all.into_iter()
            .map(PreflightDiagnostic::compile_error)
            .collect::<Vec<_>>()
    };
    let (_, loaded) =
        sources::load_snapshot_entries(app, None, None, Some(manifest)).map_err(located)?;
    let (file, sources) = loaded?;
    let mut errors = Vec::new();
    for (kind, entry) in &mut entries {
        let (families, component_name) = match &entry.declaration {
            Declaration::Widget(widget) => (&widget.families[..], &widget.component),
            Declaration::Activity(activity) => (&[][..], &activity.component),
            Declaration::Watch(_) => continue,
        };
        // The name of a widget's files has two digits for each letter.
        if android && kind.len() > 100 {
            let message = format!("widget {kind}: on Android a `kind` has at most 100 letters");
            errors.push(refusal("snapshot-manifest", message, Span::default()));
        }
        if !android && families.iter().any(|f| f == "accessoryCorner") {
            let message = format!(
                "widget {kind}: `accessoryCorner` is a family of the watch; move it to `watchFamilies`"
            );
            errors.push(refusal("snapshot-family", message, Span::default()));
        }
        let root = sources.entry_name(contract_syntax::scope::Kind::Component, component_name);
        let names = reached(&file, root);
        if let Some(part) = file.components.iter().find(|c| c.name == root) {
            entry.public = public(&part.view);
        }
        let parts = || file.components.iter().filter(|c| names.contains(&c.name));
        // The style can come from a component around the time's.
        let slanted = android && parts().any(|part| italic_box(&file, &part.view));
        for part in parts() {
            component(&file, &part.view, android, slanted, &mut errors);
        }
    }
    // Two widgets can share a component, and two elements a style.
    let mut seen = HashSet::new();
    errors.retain(|e| seen.insert((e.span, e.message.clone())));
    if errors.is_empty() {
        Ok(entries)
    } else {
        Err(errors.into_iter().map(|e| sources.resolve(e)).collect())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// The refusals of a widget with `view`, whose first line is line 6 of the file.
    fn refusals(view: &str) -> Vec<(u32, String)> {
        refusals_of(view, compile_drawn)
    }

    type Compile = fn(&Path, &Manifest) -> Result<BTreeMap<String, Entry>, Vec<CompileError>>;

    fn refusals_of(view: &str, compile: Compile) -> Vec<(u32, String)> {
        let view = view.replace('\n', "\n    ");
        let source = format!("component Card\n  props\n    title: string\n    at: number\n  view\n    {view}\nstyle Faint\n  opacity=0.5\nstyle Slanted\n  font-style=\"italic\"\ntype Props = {{ title: string, at: number }}\ncomponent App\n  view\n    text \"App\"\nroutes nav:\n  home \"/\":\n    train \"/trains/:id\"\n");
        let manifest = serde_json::json!({
            "app": {"id": "example.card", "name": "Card"},
            "widgets": [{"kind": "card", "families": ["systemSmall"], "component": "Card",
                "props": "Props", "refresh": "card", "preview": {"title": "Card", "at": 0}}]
        });
        let files = [
            ("app.contract", &*source),
            ("app.json", &manifest.to_string()),
        ];
        let app = crate::watch::tests::App::new(&files);
        let manifest = Manifest::read(&app.0).unwrap();
        let errors = compile(&app.0, &manifest).err().unwrap_or_default();
        errors
            .into_iter()
            .map(|e| (e.span.line, e.message))
            .collect()
    }

    #[test]
    fn the_widget_reads_props_without_opening_the_apps_collection() {
        let source = r#"type Note = { id: string, title: string }
collection notes: Note key id origin:
  order (id)
component App:
  view:
    list virtualized=true height=384 estimated-item-height=48:
      for n in notes:
        text n.title
type Props = { title: string }
component Card:
  props:
    title: string
  view:
    text title
"#;
        let manifest = serde_json::json!({
            "app": {"id": "example.card", "name": "Card"},
            "widgets": [{"kind": "card", "families": ["systemSmall"], "component": "Card",
                "props": "Props", "refresh": "card", "preview": {"title": "Card"}}]
        });
        for (view, allowed) in [("title", true), ("notes.length", false)] {
            let source = source.replace("text title", &format!("text {view}"));
            let app = crate::watch::tests::App::new(&[
                ("app.contract", &source),
                ("app.json", &manifest.to_string()),
            ]);
            let manifest = Manifest::read(&app.0).unwrap();
            let result = compile_drawn(&app.0, &manifest);
            assert_eq!(result.is_ok(), allowed, "{:?}", result.err());
        }
    }

    #[test]
    fn what_the_extension_draws_is_admitted() {
        for view in [
            "column gap=8 padding=6 border=\"1px solid red\" border-radius=8 background-color=\"light-dark(white, black)\"\n  text title font-weight=600 font-family=\"ui-rounded\" line-clamp=2",
            "time datetime=at format=\"countdown\" font-variant-numeric=\"tabular-nums\"",
            "link title href=path(\"train\", title)",
            "link href=`/trains/${title}` aria-label=\"Train\"\n  image \"symbol:sf/train\" width=20 height=20 color=\"red\"\n  image (at > 0 ? \"assets/a.png\" : `assets/${title}.png`) width=20 height=20",
            "image \"assets/a.png\" width=20 height=20 border-radius=\"50%\"",
            "progress value=at max=2",
            "text title font-family=(at > 0 ? \"system-ui\" : \"ui-rounded\")",
        ] {
            assert_eq!(refusals(view), [], "{view}");
        }
    }

    #[test]
    fn what_the_extension_does_not_draw_is_refused_at_its_line() {
        for (view, line, said) in [
            (
                "column\n  video \"clip.mp4\"",
                7,
                "`video` has no snapshot drawing",
            ),
            ("column\n  progress", 7, "give it a `value`"),
            (
                "progress value=1 max=2 accent-color=\"red\"",
                6,
                "in the system's colour",
            ),
            (
                "image \"assets/a.svg\" width=20 height=20",
                6,
                "other than SVG",
            ),
            (
                "image `assets/${title}.svg` width=20 height=20",
                6,
                "other than SVG",
            ),
            (
                "image \"assets/a.png\" width=20 height=20 border=\"1px solid red\"",
                6,
                "put it on a `view` around the image",
            ),
            (
                "image \"symbol:sf/train\" width=\"auto\" height=20",
                6,
                "a `width` and a `height`",
            ),
            (
                "image \"app:/a.png\" width=20 height=20",
                6,
                "pictures of `assets/`",
            ),
            (
                "image \"symbol:sf/train\" width=20",
                6,
                "a `width` and a `height`",
            ),
            (
                "link title href=\"https://example.com\"",
                6,
                "one of its routes",
            ),
            (
                "column\n  text title\n    text \"bold\" font-weight=700",
                8,
                "in a `row`",
            ),
            ("text title class=Faint", 8, "`opacity` on `text`"),
            (
                "image \"assets/a.png\" width=20 height=20 -exact-tint-color=\"red\"",
                6,
                "remove it",
            ),
            (
                "text title padding=4",
                6,
                "put it on a `column` around the text",
            ),
            ("text title font-family=\"Papyrus\"", 6, "system's fonts"),
            (
                "with style(font-family=\"Papyrus\")\n  text title",
                6,
                "system's fonts",
            ),
            (
                "column overflow=\"hidden\"\n  text title",
                6,
                "does not cut a box",
            ),
        ] {
            let found = refusals(view);
            assert!(
                matches!(&found[..], [(at, message)] if *at == line && message.contains(said)),
                "{view}: {found:?}"
            );
        }
    }

    #[test]
    fn android_refuses_at_its_line_what_only_the_iphone_draws() {
        for view in [
            "column gap=8 padding=6 border-radius=8 background-color=\"light-dark(white, black)\"\n  text title font-weight=600 font-style=\"italic\" line-clamp=2",
            "time datetime=at format=\"countdown\" font-variant-numeric=\"tabular-nums\"",
            "link href=`/trains/${title}` aria-label=\"Train\"\n  image \"assets/a.png\" width=20 height=20 border-radius=\"50%\" -exact-tint-color=\"red\"",
            "column border=\"2px dashed red\" border-radius=\"8px 0\" opacity=0.5\n  text title class=Faint letter-spacing=2",
            "view background-image=\"radial-gradient(red, transparent), linear-gradient(light-dark(white, black), blue)\" height=20",
            "progress value=at max=2 height=4",
            "image \"assets/a.png\" width=20 height=20 object-fit=\"scale-down\"",
            "image (at > 0 ? \"assets/a.png\" : \"symbol:sf/train\") width=20 height=20 color=\"red\"",
            "column font-style=\"italic\"\n  text title\n  time datetime=at format=\"date-medium\"\n  time datetime=at format=\"timer\" font-style=\"normal\"",
        ] {
            assert_eq!(refusals_of(view, compile_android), [], "{view}");
        }
        for (view, line, said) in [
            (
                "column\n  video \"clip.mp4\"",
                7,
                "`video` has no snapshot drawing",
            ),
            ("column\n  hr", 7, "the Android widget does not draw `hr`"),
            ("column\n  progress", 7, "give it a `value`"),
            (
                "column\n  view background-image=\"conic-gradient(red, blue)\" height=20",
                7,
                "use a nonrepeating linear-gradient or radial-gradient",
            ),
            (
                "column border=\"3px double red\"\n  text title",
                6,
                "border",
            ),
            (
                "column\n  view clip-path=\"circle(50%)\" height=20",
                7,
                "`clip-path` on `view`",
            ),
            (
                "image \"assets/a.png\" width=20 height=20 object-fit=\"none\"",
                6,
                "use object-fit: fill, contain, cover or scale-down",
            ),
            (
                "text title border=\"1px solid red\"",
                6,
                "put it on a `column` around the text",
            ),
            (
                "time datetime=at format=\"relative\"",
                6,
                "write `timer` or `countdown`",
            ),
            (
                "time datetime=at format=\"timer\" font-style=\"italic\"",
                6,
                "upright",
            ),
            (
                "column font-style=\"italic\"\n  time datetime=at format=\"countdown\"",
                7,
                "write `font-style=\"normal\"` on it",
            ),
            (
                "with style(font-style=(at > 0 ? \"italic\" : \"normal\"))\n  time datetime=at format=\"countdown\"",
                7,
                "upright",
            ),
            (
                "column class=Slanted\n  time datetime=at format=\"countdown\"",
                7,
                "upright",
            ),
            (
                "text title font-family=\"Papyrus\"",
                6,
                "the Android widget has only the system's fonts",
            ),
        ] {
            let found = refusals_of(view, compile_android);
            assert!(
                matches!(&found[..], [(at, message)] if *at == line && message.contains(said)),
                "{view}: {found:?}"
            );
        }
    }
}
