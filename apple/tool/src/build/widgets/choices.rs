//! The intent of a widget with a `configuration`, whose parameters are the rows of the Edit
//! Widget sheet (LLP 1126.000 D12).
use super::declared::literal;
use contract::{Configuration, EntityKind, Widget};
use std::fmt::Write as _;

/// iOS saves the generated identifiers. Encode each non-alphanumeric byte, including the
/// escape character, so names stay distinct even when Swift considers two strings equal.
pub(super) fn name(text: &str) -> String {
    let mut name = String::new();
    for byte in text.bytes() {
        if byte.is_ascii_alphanumeric() {
            name.push(byte as char);
        } else {
            let _ = write!(name, "_{byte:02x}");
        }
    }
    name
}

pub(super) fn intent(widget: &Widget) -> String {
    format!("Choices_{}", name(&widget.kind))
}

/// What the app needs to read the choices of the placed `widgets` (LLP 1126.000 D15).
pub(in crate::build) fn placed(widgets: &[&Widget], kinds: &[EntityKind]) -> String {
    let mut swift = "import AppIntents\nimport WidgetKit\n".to_owned();
    let offered = |kind: &&EntityKind| widgets.iter().any(|widget| widget.offers(&kind.kind));
    for kind in kinds.iter().filter(offered) {
        swift += &entity(kind, widgets);
    }
    let mut read = String::new();
    for widget in widgets {
        let configuration = widget.configuration.as_ref();
        swift += &configuration.map_or_else(String::new, |rows| self::swift(widget, rows, kinds));
        let _ = writeln!(
            read,
            "    ({}, {{ $0.widgetConfigurationIntent(of: {}.self)?.choices }}),",
            literal(&widget.kind),
            intent(widget)
        );
    }
    swift
        + &format!(
            "typealias ReadChoices = @Sendable (WidgetInfo) -> [(String, String?)]?\n\
             @available(iOS 17.0, *)\n\
             func placedKinds() -> [(String, ReadChoices)] {{\n\x20 [\n{read}\x20 ]\n}}\n"
        )
}

/// The `AppEntity` of a kind of `intents.entities`, whose query lists the rows that the app saved.
/// A row within a chosen one is listed for that one, in each widget that offers both kinds.
pub(super) fn entity(kind: &EntityKind, widgets: &[&Widget]) -> String {
    let row = name(&kind.kind);
    let parents = widgets.iter().filter_map(|widget| {
        let outer = kind.within.as_deref()?;
        let rows = &widget.configuration.as_ref()?.parameters;
        let outer = rows
            .iter()
            .find(|row| row.entity.as_deref() == Some(outer))?;
        widget
            .offers(&kind.kind)
            .then(|| (intent(widget), &outer.name))
    });
    let (mut dependencies, mut chosen) = (String::new(), Vec::new());
    for (index, (intent, field)) in parents.enumerate() {
        let _ = writeln!(
            dependencies,
            "  @IntentParameterDependency<{intent}>(\\.$choice_{field}) var parent{index}"
        );
        chosen.push(format!("parent{index}?.choice_{field}.id"));
    }
    let parent = if chosen.is_empty() {
        "nil".into()
    } else {
        chosen.join(" ?? ")
    };
    let (kind, title) = (literal(&kind.kind), literal(&kind.title));
    format!(
        "@available(iOS 17.0, *)\nstruct Row_{row}: WidgetRow {{\n\
         \x20 static let typeDisplayRepresentation: TypeDisplayRepresentation = {title}\n\
         \x20 static let defaultQuery = Rows_{row}()\n\
         \x20 static func kind() -> String {{ {kind} }}\n\
         \x20 static func name() -> String {{ {title} }}\n\
         \x20 let id: String\n  let title: String\n\
         \x20 let detail: String?\n\
         \x20 var displayRepresentation: DisplayRepresentation {{ rowTitle(title, detail) }}\n\
         }}\n\
         @available(iOS 17.0, *)\nstruct Rows_{row}: EntityStringQuery {{\n{dependencies}\
         \x20 private var parent: String? {{ {parent} }}\n\
         \x20 func entities(for ids: [String]) async throws -> [Row_{row}] {{ Row_{row}.chosen(ids) }}\n\
         \x20 func entities(matching text: String) async throws -> [Row_{row}] {{\n\
         \x20   Row_{row}.offered(text, within: parent)\n\
         \x20 }}\n\
         \x20 func suggestedEntities() async throws -> [Row_{row}] {{ Row_{row}.offered(within: parent) }}\n\
         }}\n"
    )
}

/// The intent of `widget`, with an `AppEnum` or an `AppEntity` for each parameter.
pub(super) fn swift(
    widget: &Widget,
    configuration: &Configuration,
    kinds: &[EntityKind],
) -> String {
    let kind = name(&widget.kind);
    let (mut enums, mut rows, mut chosen) = (String::new(), String::new(), String::new());
    let mut selections = String::new();
    for parameter in &configuration.parameters {
        let (field, title) = (&parameter.name, literal(&parameter.title));
        if let Some(entity) = &parameter.entity {
            let row = name(entity);
            let _ = writeln!(
                rows,
                "  @Parameter(title: {title}) var choice_{field}: Row_{row}?"
            );
            let within = kinds.iter().find(|kind| kind.kind == *entity);
            let within = within.and_then(|kind| kind.within.as_ref());
            let mut outer = configuration.parameters.iter();
            let outer = outer.find(|row| row.entity.is_some() && row.entity.as_ref() == within);
            let id = format!("choice_{field}?.id");
            let id = outer.map_or(id.clone(), |outer| {
                // An unchosen parent leaves the list open. A rejected choice invalidates its children.
                let parent = &outer.name;
                format!("choice_{parent} == nil ? {id} : kept_{parent}.flatMap {{ Row_{row}.kept({id}, within: $0) }}")
            });
            let _ = writeln!(selections, "    let kept_{field} = {id}");
            let _ = writeln!(chosen, "      (\"{field}\", kept_{field}),");
            continue;
        }
        let (mut cases, mut titles) = (String::new(), String::new());
        let mut values = String::new();
        for (value, title) in &parameter.values {
            let case = name(value);
            let _ = writeln!(cases, "  case v{case}");
            let _ = writeln!(values, "    case .v{case}: {}", literal(value));
            let _ = writeln!(titles, "    .v{case}: {},", literal(title));
        }
        let _ = write!(
            enums,
            "@available(iOS 17.0, *)\nenum Choice_{kind}_{field}: String, AppEnum {{\n{cases}\
             \x20 var value: String {{ switch self {{\n{values}  }} }}\n\
             \x20 static let typeDisplayRepresentation: TypeDisplayRepresentation = {title}\n\
             \x20 static let caseDisplayRepresentations: [Self: DisplayRepresentation] = [\n{titles}  ]\n\
             }}\n"
        );
        let default = name(&parameter.default);
        let _ = writeln!(
            rows,
            "  @Parameter(title: {title}, default: .v{default}) var choice_{field}: Choice_{kind}_{field}?"
        );
        let _ = writeln!(
            chosen,
            "      (\"{field}\", choice_{field}?.value ?? Choice_{kind}_{field}.v{default}.value),"
        );
    }
    let title = &configuration.title;
    let description = configuration.description.as_ref().unwrap_or(title);
    format!(
        "{enums}@available(iOS 17.0, *)\nstruct {}: WidgetConfigurationIntent, WidgetChoices {{\n\
         \x20 static let title: LocalizedStringResource = {}\n\
         \x20 static let description = IntentDescription({})\n{rows}\
         \x20 var choices: [(String, String?)] {{\n{selections}    return [\n{chosen}    ]\n  }}\n\
         }}\n",
        intent(widget),
        literal(title),
        literal(description),
    )
}
