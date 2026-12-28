//! The notification that shows a live activity on Android (LLP 1126.001 WP12).
use super::{activities::state_type, refusal, Declaration, Entry};
use crate::{manifest::Activity, sources, CompileError, Manifest, PreflightDiagnostic};
use contract_syntax::{scope::Kind, Expr, File, Node, Span};
use exact_plan::{Plan, TypeKind};
use std::path::Path;

/// A part of the path that a tap opens.
#[derive(Debug, Clone, PartialEq)]
pub enum PathPart {
    /// Text of the source.
    Text(String),
    /// The value of a string field of the state, which fills one segment.
    Field(String),
}

/// An activity whose fields and path have been checked.
#[derive(Debug)]
pub struct ShownActivity {
    /// The entry of app.json.
    pub activity: Activity,
    /// Empty when a tap opens the app where it is.
    pub path: Vec<PathPart>,
}

/// The live activities of the app as Android shows them, or the refusal of each part that the
/// notification cannot take from the state.
pub fn live_updates(
    app: &Path,
    manifest: &Manifest,
) -> Result<Vec<ShownActivity>, Vec<CompileError>> {
    if manifest.json["live_activities"].get(0).is_none() {
        return Ok(Vec::new());
    }
    // The app's other entries have their own checks.
    let mut manifest = manifest.clone();
    if let Some(keys) = manifest.json.as_object_mut() {
        keys.retain(|key, _| key != "widgets" && key != "watch");
    }
    let manifest = &manifest;
    let entries = super::compile_entries(app, manifest).map_err(|mut errors| {
        for error in &mut errors {
            if error.id == "lower-collection-port" {
                error.message = "an Android app with a collection cannot show a live activity yet: remove `live_activities` from app.json, or the collection".into();
            }
        }
        errors
    })?;
    let located = |all: Vec<PreflightDiagnostic>| {
        all.into_iter()
            .map(PreflightDiagnostic::compile_error)
            .collect::<Vec<_>>()
    };
    let (_, loaded) =
        sources::load_snapshot_entries(app, None, None, Some(manifest)).map_err(located)?;
    let (file, sources) = loaded?;
    let mut shown = Vec::new();
    let mut errors = Vec::new();
    for Entry {
        declaration, plan, ..
    } in entries.into_values()
    {
        let Declaration::Activity(activity) = declaration else {
            continue;
        };
        for message in mismatches(&activity, &plan) {
            let message = format!("live activity {}: {message}", activity.kind);
            errors.push(refusal("snapshot-manifest", message, Span::default()));
        }
        let name = sources.entry_name(Kind::Component, &activity.component);
        match tap(&file, name, &plan) {
            Ok(path) => shown.push(ShownActivity { activity, path }),
            Err(refused) => {
                let message = match refused {
                    Refusal::Address(_) => "a tap on the Android notification opens the first `link` of `lockScreen`: write its `href` there as a path such as `/orders`, or as `path(\"order\", id)` with string fields of the state",
                    Refusal::Choice(_) => "a tap on the Android notification opens one `link` of `lockScreen`, and this one is inside an `if`, a `match` or a `for`: choose the address in one `link` outside of it, such as `path(\"order\", id)` with string fields of the state",
                };
                let (Refusal::Address(span) | Refusal::Choice(span)) = refused;
                errors.push(sources.resolve(refusal("snapshot-value", message, span)));
            }
        }
    }
    if errors.is_empty() {
        Ok(shown)
    } else {
        Err(errors)
    }
}

/// The kind of a field, or of the value that it can leave out.
fn field_kind(plan: &Plan, name: &str) -> Option<TypeKind> {
    let mut fields = plan.type_(state_type(plan)).fields.iter();
    let field = fields.find_map(|id| {
        let field = plan.field(id);
        (plan.str(field.name) == name).then_some(field)
    })?;
    let ty = plan.type_(field.ty);
    Some(match ty.elem {
        Some(inner) if ty.kind == TypeKind::Option => plan.type_(inner).kind,
        _ => ty.kind,
    })
}

fn mismatches(activity: &Activity, plan: &Plan) -> Vec<String> {
    let Some(android) = &activity.android else {
        return Vec::new();
    };
    let mut wrong = Vec::new();
    for (key, field, kind, takes) in [
        ("title", &android.title, TypeKind::String, "a string"),
        ("text", &android.text, TypeKind::String, "a string"),
        (
            "progress",
            &android.progress,
            TypeKind::Number,
            "a number from 0 to 1",
        ),
        ("chip", &android.chip, TypeKind::String, "a string"),
        (
            "when",
            &android.when,
            TypeKind::Number,
            "a time in Unix milliseconds",
        ),
    ] {
        let Some(field) = field else { continue };
        let state = &activity.state;
        match field_kind(plan, field) {
            None => wrong.push(format!(
                "`android.{key}` names {field:?}, which is no field of `{state}`"
            )),
            Some(found) if found != kind => wrong.push(format!(
                "`android.{key}` takes {takes}, and {field:?} of `{state}` has another type"
            )),
            Some(_) => {}
        }
    }
    let progress = android.progress.as_ref();
    let preview = progress.and_then(|field| activity.preview[field].as_f64());
    if let Some(value) = preview.filter(|value| !(0.0..=1.0).contains(value)) {
        wrong.push(format!(
            "`android.progress` takes a number from 0 to 1, and the preview has {value}"
        ));
    }
    wrong
}

/// A link that a tap cannot open, and where it is.
enum Refusal {
    /// Its address needs a drawing of the component.
    Address(Span),
    /// Only some states draw it.
    Choice(Span),
}

/// The path of the first link in the `lockScreen` view. The notification draws no component, so
/// every state must draw that link.
fn tap(file: &File, root: &str, plan: &Plan) -> Result<Vec<PathPart>, Refusal> {
    let component = |name: &str| file.components.iter().find(|c| c.name == name);
    let Some(root) = component(root) else {
        return Ok(Vec::new());
    };
    let lock_screen = root.view.iter().find_map(|node| match node {
        Node::Element {
            attrs, children, ..
        } => attrs
            .iter()
            .any(|a| a.name == "slot" && matches!(&a.value, Expr::Str(s, _) if s == "lockScreen"))
            .then_some(children),
        _ => None,
    });
    match first_link(lock_screen.map_or(&[], |children| children), file, true) {
        Some(Ok(href)) => path(href, file, plan).ok_or(Refusal::Address(href.span())),
        Some(Err(refused)) => Err(refused),
        None => Ok(Vec::new()),
    }
}

/// The `href` of the first link under `nodes`, or the reason that a tap cannot open it. `always`
/// tells whether every state draws the nodes.
fn first_link<'a>(
    nodes: &'a [Node],
    file: &File,
    always: bool,
) -> Option<Result<&'a Expr, Refusal>> {
    nodes.iter().find_map(|node| {
        let inside = match node {
            Node::Element { attrs, .. } => {
                if let Some(link) = attrs.iter().find(|a| a.name == "href") {
                    let span = link.value.span();
                    return Some(always.then_some(&link.value).ok_or(Refusal::Choice(span)));
                }
                always
            }
            Node::Use { name, span, .. } => {
                let names = super::entry::reached(file, name);
                let mut parts = file.components.iter().filter(|c| names.contains(&c.name));
                if parts.any(|part| has_link(&part.view)) {
                    return Some(Err(if always {
                        Refusal::Address(*span)
                    } else {
                        Refusal::Choice(*span)
                    }));
                }
                always && places_children(name, file)
            }
            Node::Let { .. } | Node::WithStyle { .. } => always,
            _ => false,
        };
        node.child_lists()
            .find_map(|nodes| first_link(nodes, file, inside))
    })
}

/// Whether every state draws the nodes that a use of the component `name` holds.
fn places_children(name: &str, file: &File) -> bool {
    fn places(nodes: &[Node], file: &File) -> bool {
        nodes.iter().any(|node| match node {
            Node::Children { .. } => true,
            Node::Use { name, .. } if !places_children(name, file) => false,
            Node::Use { .. } | Node::Element { .. } | Node::Let { .. } | Node::WithStyle { .. } => {
                node.child_lists().any(|nodes| places(nodes, file))
            }
            _ => false,
        })
    }
    let part = file.components.iter().find(|c| c.name == name);
    part.is_some_and(|part| places(&part.view, file))
}

fn has_link(nodes: &[Node]) -> bool {
    Node::walk(nodes).any(
        |node| matches!(node, Node::Element { attrs, .. } if attrs.iter().any(|a| a.name == "href")),
    )
}

/// The parts of a literal path, or of `path("route", …)` with a value for each parameter.
fn path(href: &Expr, file: &File, plan: &Plan) -> Option<Vec<PathPart>> {
    let (route, values) = match href {
        Expr::Str(text, _) => {
            let opens = text.starts_with('/') && !text.starts_with("//");
            return opens.then(|| vec![PathPart::Text(text.clone())]);
        }
        Expr::Call(name, args, _) if name == "path" => match args.split_first()? {
            (Expr::Str(route, _), values) => (route, values),
            _ => return None,
        },
        _ => return None,
    };
    let mut rows = file.routes.iter().flat_map(|routes| &routes.rows);
    let pattern = &rows.find(|row| row.name == *route)?.pattern;
    let mut values = values.iter();
    let mut parts = Vec::new();
    let mut text = String::new();
    for segment in pattern.split('/').skip(1) {
        text.push('/');
        if !segment.starts_with(':') {
            text.push_str(segment);
            continue;
        }
        match values.next()? {
            Expr::Str(value, _) => text.push_str(&exact_route::encode_route_segment(value).ok()?),
            Expr::Ident(name, _) if field_kind(plan, name) == Some(TypeKind::String) => {
                parts.push(PathPart::Text(std::mem::take(&mut text)));
                parts.push(PathPart::Field(name.clone()));
            }
            _ => return None,
        }
    }
    if !text.is_empty() {
        parts.push(PathPart::Text(text));
    }
    // A value after the parameters belongs to a query.
    values.next().is_none().then_some(parts)
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::{json, Value};

    const STATE: &str = "place: string, status: string?, done: number, eta: number?, late: bool";

    fn shown(link: &str, android: Value) -> Result<Vec<ShownActivity>, String> {
        shown_beside("", link, android)
    }

    /// `more` holds the app's other declarations.
    fn shown_beside(more: &str, link: &str, android: Value) -> Result<Vec<ShownActivity>, String> {
        shown_among(json!({}), more, link, android)
    }

    /// `entries` holds other keys of app.json.
    fn shown_among(
        entries: Value,
        more: &str,
        link: &str,
        android: Value,
    ) -> Result<Vec<ShownActivity>, String> {
        let slots: String = ["compactLeading", "compactTrailing", "minimal"]
            .iter()
            .map(|slot| format!("    view slot=\"{slot}\":\n      text place\n"))
            .collect();
        let regions: String = ["leading", "trailing", "center", "bottom"]
            .iter()
            .map(|slot| format!("      view slot=\"{slot}\":\n        text place\n"))
            .collect();
        let props = STATE.replace(", ", "\n    ");
        let source = format!("type DeliveryState = {{ {STATE} }}\ncomponent Delivery:\n  props:\n    {props}\n  view:\n    view slot=\"lockScreen\":\n      {link}\n{slots}    view slot=\"expanded\":\n{regions}component Order:\n  props:\n    name: string\n  view:\n    link name href=\"/orders\"\ncomponent App:\n  view:\n    text \"App\"\nroutes nav:\n  home \"/\":\n    orders \"/orders/:id\"\n{more}");
        let mut manifest = json!({
            "app": {"id": "example.delivery", "name": "Delivery"},
            "host": {"android": {"notificationChannels": [
                {"id": "deliveries", "name": "Deliveries"},
                {"id": "quiet", "name": "Quiet", "importance": "min"}
            ]}},
            "live_activities": [{"kind": "delivery", "component": "Delivery", "state": "DeliveryState",
                "preview": {"place": "Kitchen", "status": null, "done": 0.2, "eta": 1766490000000_u64, "late": false},
                "android": android}]
        });
        for (key, entry) in entries.as_object().unwrap() {
            manifest[key] = entry.clone();
        }
        let files = [
            ("app.contract", &*source),
            ("app.json", &manifest.to_string()),
        ];
        let app = crate::watch::tests::App::new(&files);
        let manifest = Manifest::read(&app.0)?;
        live_updates(&app.0, &manifest).map_err(|errors| {
            let lines = errors
                .iter()
                .map(|e| format!("{}: {}", e.span.line, e.message));
            lines.collect::<Vec<_>>().join("\n")
        })
    }

    #[test]
    fn fields_of_the_right_type_fill_the_parts() {
        let parts = json!({"channel": "deliveries", "title": "place", "text": "status",
            "progress": "done", "chip": "status", "when": "eta", "visibility": "public"});
        let link = r#"link place href=path("orders", place)"#;
        let shown = shown(link, parts).unwrap();
        let android = shown[0].activity.android.as_ref().unwrap();
        assert_eq!(android.text.as_deref(), Some("status"));
        assert!(android.public);
        let path = [
            PathPart::Text("/orders/".into()),
            PathPart::Field("place".into()),
        ];
        assert_eq!(shown[0].path, path);
    }

    #[test]
    fn a_part_without_its_field_or_with_another_type_is_refused() {
        for (parts, said) in [
            (
                json!({"title": "where"}),
                "`android.title` names \"where\", which is no field of `DeliveryState`",
            ),
            (json!({"text": "done"}), "`android.text` takes a string"),
            (
                json!({"progress": "place"}),
                "`android.progress` takes a number from 0 to 1",
            ),
            (json!({"progress": "eta"}), "the preview has 1766490000000"),
            (json!({"chip": "late"}), "`android.chip` takes a string"),
            (json!({"when": "status"}), "`android.when` takes a time"),
            (
                json!({"channel": "orders"}),
                "declare \"orders\" in host.android.notificationChannels",
            ),
            (json!({"channel": "quiet"}), "the importance `low` or more"),
            (
                json!({"subtitle": "place"}),
                "Remove unknown key `subtitle`",
            ),
        ] {
            let refused = shown("text place", parts.clone()).unwrap_err();
            assert!(refused.contains(said), "{parts}: {refused}");
        }
    }

    #[test]
    fn a_tap_opens_only_a_path_that_the_state_gives() {
        for (link, path) in [
            ("text place", None),
            ("link place href=\"/orders\"", Some("/orders")),
            (
                "link place href=path(\"orders\", \"a b\")",
                Some("/orders/a%20b"),
            ),
        ] {
            let path: Vec<_> = path.into_iter().map(|p| PathPart::Text(p.into())).collect();
            assert_eq!(shown(link, json!({})).unwrap()[0].path, path, "{link}");
        }
        for link in [
            "link place href=path(\"orders\", `${done}`)",
            "link place href=`/orders/${done}`",
            "link place href=(late ? \"/late\" : \"/orders\")",
            "link place href=\"https://example.com\"",
            "Order(name=place)",
        ] {
            let refused = shown(link, json!({})).unwrap_err();
            assert!(
                refused.starts_with("11: a tap on the Android"),
                "{link}: {refused}"
            );
        }
    }

    #[test]
    fn a_link_that_only_some_states_draw_is_refused_at_its_line() {
        let block = |head: &str| format!("{head}:\n        link place href=\"/late\"");
        for head in [
            "if late",
            "if !late:\n        text place\n      else",
            "match status:\n       case none:\n         text place\n       case some(s)",
            "for word in [place, place] key=word",
        ] {
            let refused = shown(&block(head), json!({})).unwrap_err();
            let line = 12 + head.matches('\n').count();
            let start = format!("{line}: a tap on the Android notification opens one `link`");
            assert!(refused.starts_with(&start), "{head}: {refused}");
            assert!(refused.contains("choose the address in one `link` outside"));
        }
        for (within, always) in [("column", true), ("if note != \"\"", false)] {
            let card = format!("component Panel:\n  slot\n  props:\n    note: string\n  view:\n    {within}:\n      children\n");
            let link = "Panel(note=place):\n        link place href=\"/late\"";
            let found = shown_beside(&card, link, json!({}));
            if always {
                assert_eq!(found.unwrap()[0].path, [PathPart::Text("/late".into())]);
            } else {
                assert!(found.unwrap_err().starts_with("12: a tap"));
            }
        }
        // Every state draws the first link here.
        let first = format!("link place href=\"/orders\"\n      {}", block("if late"));
        let path = [PathPart::Text("/orders".into())];
        assert_eq!(shown(&first, json!({})).unwrap()[0].path, path);
    }

    #[test]
    fn a_fault_in_another_entry_is_left_to_its_own_check() {
        let entries = json!({
            "widgets": [{"kind": "next", "component": "Missing", "props": "Missing",
                "families": ["systemSmall"], "refresh": "next", "preview": {}}],
            "watch": {"source": "watch.contract", "component": "Watch"}
        });
        let shown = shown_among(entries, "", "text place", json!({"title": "place"}));
        assert_eq!(shown.unwrap().len(), 1);
    }

    #[test]
    fn an_app_with_a_collection_is_refused_by_name() {
        let kept = "type Note = { id: string, title: string }\ncollection notes: Note key id origin:\n  order (id)\n";
        let refused = shown_beside(kept, "text place", json!({})).unwrap_err();
        assert!(
            refused.contains("an Android app with a collection cannot show a live activity yet"),
            "{refused}"
        );
    }
}
