use super::*;

#[test]
fn each_entry_becomes_a_widget_of_the_bundle() {
    let row = |kind: String| {
        json!({"kind": kind, "component": "Card", "props": "Props", "refresh": "card",
            "families": ["systemSmall", "accessoryRectangular"], "preview": {}})
    };
    let mut rows: Vec<_> = (1..12).map(|i| row(format!("card-{i}"))).collect();
    rows[0]["title"] = r#"Say "hi" \(now)"#.into();
    let manifest = contract::Manifest {
        json: json!({"widgets": rows}),
        ..Default::default()
    };
    let widgets = manifest.widgets().unwrap();
    let swift = bundle(&widgets.iter().collect::<Vec<_>>(), &[], "");
    assert!(!swift.contains("AppIntents"));
    for part in [
        r#"StaticConfiguration(kind: "card-1", provider: WidgetProvider(kind: "card-1"))"#,
        r#".declared("Say \"hi\" \\(now)", "Card 1", [.systemSmall, .accessoryRectangular])"#,
        r#".declared("Card 11", "Card 11", "#,
        "private struct Group1: WidgetBundle {\n  var body: some Widget {\n    Widget10()\n  }\n}\n",
        "@main struct ExactWidgets: WidgetBundle {\n  var body: some Widget {\n    Group0().body\n    Group1().body\n  }\n}\n",
    ] {
        assert!(swift.contains(part), "{part}\n{swift}");
    }
}

fn plan_widget() -> Value {
    json!({"kind": "plan-card", "title": "Daily plan", "component": "Card", "props": "Props",
    "refresh": "card", "families": ["systemSmall"], "preview": {"title": "Preview"},
    "configuration": {"title": "Plan", "parameters": [{
        "name": "categories", "type": "enum", "title": "Categories", "default": "three",
        "values": [{"value":"automatic","title":"Automatic"}, {"value":"one","title":"1"},
                   {"value":"three","title":"3"}, {"value":"seven","title":"7"}]
    }]}})
}

#[test]
fn a_configured_widget_offers_its_choices_alongside_static_widgets() {
    let mut plain = plan_widget();
    plain["kind"] = "plain".into();
    plain.as_object_mut().unwrap().remove("configuration");
    let mut other = plan_widget();
    other["kind"] = "plan_card".into();
    other["configuration"]["parameters"][0]["values"] = json!([
        {"value": "three", "title": "3"}, {"value": "é", "title": "É"},
        {"value": "e\u{301}", "title": r#"Say "hi" \(now)"#}
    ]);
    let manifest = contract::Manifest {
        json: json!({"widgets": [plan_widget(), other, plain]}),
        ..Default::default()
    };
    let mut widgets = manifest.widgets().unwrap();
    for _ in 0..2 {
        let swift = bundle(&widgets.iter().collect::<Vec<_>>(), &[], "");
        for part in [
            r#"AppIntentConfiguration(kind: "plan-card", intent: Choices_plan_2dcard.self"#,
            r#"AppIntentConfiguration(kind: "plan_card", intent: Choices_plan_5fcard.self"#,
            r#"StaticConfiguration(kind: "plain""#,
            "default: .vthree) var choice_categories: Choice_plan_2dcard_categories?",
            ".vseven: \"7\"",
            "case .v_c3_a9: \"é\"",
            r#".ve_cc_81: "Say \"hi\" \\(now)""#,
        ] {
            assert!(swift.contains(part), "{part}\n{swift}");
        }
        widgets.reverse();
        for widget in &mut widgets {
            if let Some(config) = &mut widget.configuration {
                config.parameters[0].values.reverse();
            }
        }
    }
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "builds an iOS simulator app and extracts its widget intent"]
fn edit_widget_has_the_declared_parameter() -> Result<()> {
    let app = tempfile::tempdir()?;
    let source = app.path().join("app.contract");
    fs::write(
        &source,
        r#"type Props = { title: string }
type Entry = { date: number, props: Props }
type Options = { categories: string, country: string?, city: string? }
type Row = { id: string, title: string, within: string }
type Placement = { family: string, categories: string, country: string?, city: string? }
type Placed = { readAt: number?, placements: Placement[] }
component App:
  resource placed = placedWidgets(kind="plan-card") as shape Placed
  state title = "Plan"
  derive countries = [Row(id="no", title="Norway", within="")]
  derive cities = [Row(id="oslo", title="Oslo", within="no")]
  derive card = [Entry(date=0, props=Props(title=title))]
  view:
    column hatch="marker":
      text (placed.readAt == none ? "Waiting" : "Read")
      text placed.placements.map(p => p.family + " " + p.categories).join(", ")
      text placed.placements.map(p => p.city ?? "No city").join(", ")
component Card:
  inject:
    snapshot_configuration: Options
  props:
    title: string
  view:
    column:
      text title
      text snapshot_configuration.categories
      text (snapshot_configuration.city ?? "Choose a city")
"#,
    )?;
    let mut widget = plan_widget();
    let mut rows = weather().json;
    let parameters = &mut rows["widgets"][2]["configuration"]["parameters"];
    widget["configuration"]["parameters"]
        .as_array_mut()
        .unwrap()
        .append(parameters.as_array_mut().unwrap());
    rows["intents"]["entities"]["city"]["search"] = false.into();
    let mut unread = widget.clone();
    unread["kind"] = "other".into();
    unread["configuration"]["parameters"][1]["entity"] = "region".into();
    unread["configuration"]["parameters"][2]["entity"] = "town".into();
    rows["intents"]["entities"]["region"] = json!({"title":"Region","rows":"countries"});
    rows["intents"]["entities"]["town"] = json!({"title":"Town","rows":"cities","within":"region"});
    let manifest = json!({"app": {"id": "org.example.dailyplan", "name": "Daily Plan"},
        "hatches": {"marker":["ios"]}, "intents": rows["intents"], "widgets": [widget, unread]});
    fs::write(app.path().join("app.json"), manifest.to_string())?;
    let modules = app.path().join("modules/apple");
    fs::create_dir_all(&modules)?;
    fs::write(
        modules.join("Local.swift"),
        r#"import UIKit
final class MarkerModule: ExactModule, ExactHatchProvider {
  func updateHatch(_ name: String, view: UIView, data: [String: String]) {}
}
let exactModule: ExactModule.Type = MarkerModule.self
"#,
    )?;
    let product = build_path(Options::development(true), "daily-plan", &source, true)?;
    let data = fs::read(
        product
            .bundle
            .join("Metadata.appintents/extract.actionsdata"),
    )?;
    let app_intents: Value = serde_json::from_slice(&data)?;
    let extension = product.bundle.join(EXTENSION);
    let data = fs::read(extension.join("Metadata.appintents/extract.actionsdata"))?;
    let intents: Value = serde_json::from_slice(&data)?;
    let generated =
        fs::read_to_string(product.bundle.parent().unwrap().join("PlacedWidgets.swift"))?;
    for name in ["Choices_other", "Row_region", "Row_town"] {
        assert!(intents.to_string().contains(name), "{name}");
        assert!(!generated.contains(name), "{name}");
        assert!(!app_intents.to_string().contains(name), "{name}");
    }
    let parameters = &intents["actions"]["Choices_plan_2dcard"]["parameters"];
    assert_eq!(parameters[1]["name"], "choice_country", "{intents}");
    assert_eq!(parameters[2]["name"], "choice_city", "{intents}");
    for (parameter, kind) in [(&parameters[1], "country"), (&parameters[2], "city")] {
        let entity = format!("Row_{kind}");
        let query = format!("Rows_{kind}");
        assert_eq!(
            parameter["valueType"]["entity"]["wrapper"]["typeName"],
            entity
        );
        assert_eq!(
            intents["entities"][&entity]["defaultQueryIdentifier"],
            format!("ExactWidgets.{query}")
        );
        assert_eq!(intents["queries"][&query]["entityType"], entity);
    }
    // Xcode records the dependency key path in the extractor's input only.
    let values = product
        .bundle
        .parent()
        .unwrap()
        .join("widget.swiftconstvalues");
    let types: Vec<Value> = serde_json::from_slice(&fs::read(values)?)?;
    let city = types
        .iter()
        .find(|t| t["typeName"] == "ExactWidgets.Rows_city")
        .unwrap();
    assert!(
        city["properties"]
            .as_array()
            .unwrap()
            .iter()
            .any(|property| {
                let init = &property["value"];
                init["type"]
                    == "AppIntents.IntentParameterDependency<ExactWidgets.Choices_plan_2dcard>"
                    && init["arguments"][0]["value"]["path"] == "$choice_country"
            }),
        "{city}"
    );
    let row = &parameters[0];
    assert_eq!(
        parameters,
        &app_intents["actions"]["Choices_plan_2dcard"]["parameters"]
    );
    assert_eq!(row["name"], "choice_categories", "{intents}");
    assert_eq!(row["title"]["key"], "Categories");
    let cases = app_intents["enums"][0]["cases"].as_array().unwrap();
    let titles: Vec<_> = cases
        .iter()
        .map(|item| {
            item["displayRepresentation"]["title"]["key"]
                .as_str()
                .unwrap()
        })
        .collect();
    assert_eq!(titles, ["Automatic", "1", "3", "7"]);
    Ok(())
}

fn weather() -> contract::Manifest {
    let row = |kind: &str, rows: &[(&str, &str)]| {
        let rows = rows.iter().map(|(name, entity)| {
            json!({"name": name, "type": "entity", "title": "Row", "entity": entity})
        });
        json!({"kind": kind, "component": "Card", "props": "Props", "refresh": "card",
            "families": ["systemSmall"], "preview": {},
            "configuration": {"title": "Card", "parameters": rows.collect::<Vec<_>>()}})
    };
    contract::Manifest {
        json: json!({
            "intents": {"entities": {
                "country": {"title": "Country", "rows": "countries"},
                "city": {"title": "City", "rows": "cities", "within": "country"}}},
            "widgets": [
                row("now", &[("land", "country"), ("city", "city")]),
                row("later", &[("place", "city")]),
                row("week", &[("country", "country"), ("city", "city")])]
        }),
        ..Default::default()
    }
}

/// The rows of a kind with a parent follow the row that the person chose for that parent.
#[test]
fn a_kind_of_rows_is_listed_within_the_chosen_one_in_each_widget() {
    let manifest = weather();
    let widgets = manifest.widgets().unwrap();
    let kinds = manifest.entity_kinds(&widgets).unwrap();
    let swift = bundle(&widgets.iter().collect::<Vec<_>>(), &kinds, "");
    for part in [
        "\
struct Rows_city: EntityStringQuery {
  @IntentParameterDependency<Choices_now>(\\.$choice_land) var parent0
  @IntentParameterDependency<Choices_week>(\\.$choice_country) var parent1
  private var parent: String? { parent0?.choice_land.id ?? parent1?.choice_country.id }
",
        "\
struct Rows_country: EntityStringQuery {
  private var parent: String? { nil }
",
        "  @Parameter(title: \"Row\") var choice_city: Row_city?\n",
        "    let kept_city = choice_land == nil ? choice_city?.id : kept_land.flatMap { Row_city.kept(choice_city?.id, within: $0) }\n",
        "    let kept_place = choice_place?.id\n",
    ] {
        assert!(swift.contains(part), "{part}\n{swift}");
    }
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compiles the generated queries and reads the rows on an iPhone simulator"]
fn a_city_that_moves_no_longer_matches_the_chosen_country() -> Result<()> {
    let mut manifest = weather();
    let entities = &mut manifest.json["intents"]["entities"];
    entities["region"] = json!({"title":"Region","rows":"regions"});
    entities["country"]["within"] = "region".into();
    manifest.json["widgets"][2]["configuration"]["parameters"]
        .as_array_mut()
        .unwrap()
        .insert(
            0,
            json!({"name":"region","type":"entity","title":"Region","entity":"region"}),
        );
    let widgets = manifest.widgets()?;
    let kinds = manifest.entity_kinds(&widgets)?;
    let refs = widgets.iter().collect::<Vec<_>>();
    let mut source =
        String::from("import AppIntents\nimport WidgetKit\nprotocol WidgetChoices {}\n");
    for kind in &kinds {
        source += &choices::entity(kind, &refs);
    }
    for widget in &widgets {
        source += &choices::swift(widget, widget.configuration.as_ref().unwrap(), &kinds);
    }
    // The command-line probe has no App Group.
    source += r##"
let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
func widgetFolder() -> URL? { folder }
@main struct Probe {
  static func main() async throws {
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
    defer { try? FileManager.default.removeItem(at: folder) }
    let file = folder.appendingPathComponent("city.rows")
    let cities = #"[{"id":"a","title":"Oslo","within":"no"},{"id":"b","title":"Rome","within":"it"},{"id":"c","title":"Other","within":"e\u0301"}]"#
    try Data(cities.utf8).write(to: file)
    let ids = ["a", "absent"]
    let resolved = try await Rows_city().entities(for: ids)
    for rows in [Row_city.chosen(ids), resolved] {
      precondition(rows.map(\.id) == ids)
      precondition(rows.map(\.title) == ["Oslo", "City"])
    }
    let norway = Row_city.offered(within: "no")
    precondition(norway.map(\.id) == ["a"])
    precondition(Row_city.offered("Rome", within: "no").isEmpty)
    precondition(Row_city.offered(within: "é").isEmpty)
    var intent = Choices_now()
    intent.choice_city = norway[0]
    precondition(intent.choices[1].1 == "a")
    intent.choice_land = Row_country(id: "no", title: "Norway", detail: nil)
    precondition(intent.choices[1].1 == "a")
    var week = Choices_week()
    week.choice_region = Row_region(id: "north", title: "North", detail: nil)
    week.choice_country = intent.choice_land
    week.choice_city = norway[0]
    let countries = folder.appendingPathComponent("country.rows")
    let country = #"[{"id":"no","title":"Norway","within":"north"}]"#
    try Data(country.utf8).write(to: countries)
    precondition(week.choices.map(\.1) == ["north", "no", "a"])
    try Data(country.replacingOccurrences(of: "north", with: "south").utf8).write(to: countries)
    precondition(week.choices.map(\.1) == ["north", nil, nil])
    try Data(cities.replacingOccurrences(of: "no", with: "it").utf8).write(to: file)
    precondition(intent.choices[1].1 == nil)
    try Data("[]".utf8).write(to: file)
    precondition(intent.choices[1].1 == "a")
    let names = #"[{"id":"\u00e9","title":"Rennes","description":"Bretagne","within":"fr"},{"id":"e\u0301","title":"Lyon","description":"Rhône","within":"fr"}]"#
    try Data(names.utf8).write(to: file)
    let request = ["e\u{301}", "missing", "é", "e\u{301}"]
    precondition(Row_city.chosen([]).isEmpty)
    precondition(Row_city.chosen([request[0]]).map(\.title) == ["Lyon"])
    precondition(Row_city.chosen(["missing"]).map(\.title) == ["City"])
    precondition(Row_city.offered("lyon", within: "fr").map(\.title) == ["Lyon"])
    let chosen = try await Rows_city().entities(for: request)
    precondition(chosen.map { Data($0.id.utf8) } == request.map { Data($0.utf8) })
    precondition(chosen.map(\.title) == ["Lyon", "City", "Rennes", "Lyon"])
    precondition(Row_city.offered("RHONE", within: "fr").map(\.title) == ["Lyon"])
    precondition(Row_city.offered("RHONE", within: "it").isEmpty)
    print("passed")
  }
}
"##;
    let work = tempfile::tempdir()?;
    let main = work.path().join("Probe.swift");
    let probe = work.path().join("Probe");
    fs::write(&main, source)?;
    let args = strings(&[
        "--sdk",
        "iphonesimulator",
        "swiftc",
        "-swift-version",
        "6",
        "-target",
        "arm64-apple-ios17.0-simulator",
        "apple/widget/WidgetRows.swift",
        main.to_str().unwrap(),
        "-o",
        probe.to_str().unwrap(),
    ]);
    crate::run_swift(&args, work.path())?;
    let simulator = crate::simulator::Simulator::named_for_automation("widget-rows")?;
    let output = simulator.run_probe(&probe)?;
    assert_eq!(
        String::from_utf8_lossy(&output.stdout).trim(),
        "passed",
        "{output:?}"
    );
    Ok(())
}

/// Each view that the check admits, with what the extension draws of it.
const CARD: &str = r##"component Card
  inject
    snapshot_configuration: Choices
  props
    title: string
  view
    with style(color="light-dark(#112233, #445566)")
      column width="100%" height="100%" padding=8 gap=2 border="2px solid red" background-color="light-dark(white, black)" position="relative"
        view position="absolute" right=0 top=0 width=10 height=10 border-radius=5 background-color="#0000ff"
        text title role="heading" aria-level=2
        text "Seen" font-size=20 font-weight=700 title="A tooltip" color="-exact-secondary-label"
        text "Gone" display="none"
        text "Decoration" aria-hidden=true font-size=10 line-height=12px
        text "One two three four five six" width=60 font-size=10 line-height=12px
        row width=0
          text "One two" font-size=10 line-height=12px
        link "Open" href="/-exact-press/1?from=widget" font-size=10 line-height=12px
        row gap=4
          image "symbol:sf/train" width=20 height=10 color="#ff0000"
          image "assets/kettle.png" width=20 height=10 object-fit="cover" alt="A kettle"
          progress value=3 max=4 width=40
        if snapshot_configuration.note != "off"
          text snapshot_configuration.note font-size=10 line-height=12px
type Choices = { note: enum<"off", "°C"> }
type CardProps = { title: string }
type Fast = { left: number, note: string? }
component FastActivity
  props
    left: number
    note: string?
  view
    view slot="lockScreen" data-privacy="public" background-color="#102030"
      row gap=4
        text (note ?? "none") font-size=10 line-height=12px
        progress value=left max=4 width=40
    view slot="compactLeading"
      image "symbol:sf/flame" width=16 height=16
    view slot="compactTrailing"
      link `${left} h` href="/fast" font-size=10 line-height=12px
    view slot="minimal"
      text "m"
    view slot="expanded"
      view slot="leading"
        button name="stop" value=(note ?? "none") font-size=10 line-height=12px
          text "Stop"
      view slot="trailing"
        text "t"
      view slot="center"
        text "c"
      view slot="bottom" data-privacy="public" background-color="#405060"
        text "b" font-size=10 line-height=12px
component App
  view
    text "App"
"##;

fn card() -> (tempfile::TempDir, Entries) {
    let app = tempfile::tempdir().unwrap();
    let manifest = json!({
        "app": {"id": "example.card", "name": "Card"},
        "data": ["privacy"],
        "widgets": [{"kind": "card", "families": ["systemSmall"], "component": "Card",
            "props": "CardProps", "refresh": "card", "preview": {"title": "Kettle"},
            "configuration": {"title": "Card", "parameters": [{"name": "note", "type": "enum",
                "title": "Note", "values": [{"value": "off", "title": "None"},
                    {"value": "°C", "title": "Unit"}]}]}}],
        "live_activities": [{"kind": "fast", "component": "FastActivity", "state": "Fast",
            "press": "answer", "preview": {"left": 3, "note": null}}]
    });
    fs::write(app.path().join("app.contract"), CARD).unwrap();
    fs::write(app.path().join("app.json"), manifest.to_string()).unwrap();
    let manifest = contract::Manifest::read(app.path()).unwrap();
    let entries = entries(app.path(), &manifest).unwrap_or_else(|e| panic!("{e}"));
    (app, entries)
}

#[test]
fn an_unused_activity_adds_nothing_to_a_widget_bundle() {
    let (app, _) = card();
    let mut manifest = contract::Manifest::read(app.path()).unwrap();
    let plan = contract::compile("component App\n  view\n    text \"App\"\n").unwrap();
    let names = digests(app.path(), &manifest, &plan).unwrap();
    assert_eq!(names.len(), 1, "{names:?}");
    assert!(names[0].starts_with("host.ios.v1.widget:card#"));

    let action = BuildAction::LinkPath {
        core: true,
        out: None,
    };
    let mut selected = core_product::Selected::of(&action);
    selected.select_companions(&action, &manifest).unwrap();
    let mut sources = Vec::new();
    selected
        .link_companions(
            app.path(),
            &manifest,
            &plan,
            &mut String::new(),
            &mut sources,
        )
        .unwrap();
    assert!(sources.iter().any(|path| path.ends_with("Values.swift")));
    assert!(!sources.iter().any(|path| path.ends_with("Placed.swift")));
    assert!(selected.placed_widgets.is_none());

    manifest.json.as_object_mut().unwrap().remove("widgets");
    let selected = crate::build::activities::for_plan(&manifest, &plan, false);
    assert!(!crate::build::images::declared(&selected));
    assert!(entries(app.path(), &selected).unwrap().is_empty());
}

/// An update brings nothing of a widget (LLP 1126.000 D13).
#[test]
fn a_widget_has_another_digest_when_an_update_would_leave_it_behind() {
    let digest = |edit: (&str, &str)| {
        let app = tempfile::tempdir().unwrap();
        let contract = r#"type Props = { title: string }
type Entry = { date: number, props: Props }
type Time = { epochAtZero: number }
type Pot = { id: string, title: string }
type Choice = { pot: string? }
component App
  resource clock = exactTime() as shape Time
  resource other = exactTime() as shape Time
  derive card = [Entry(date=clock.epochAtZero, props=Props(title="Tea"))]
  derive pots = clock.epochAtZero > 0 ? [Pot(id="1", title="Red pot")] : []
  view
    text `Kettle ${other.epochAtZero}`
component Card
  inject
    snapshot_configuration: Choice
  props
    title: string
  view
    column
      text title font-size=20
      text (snapshot_configuration.pot ?? "Any pot")
"#;
        let manifest = json!({
            "app": {"id": "example.card", "name": "Card"},
            "widgets": [{"kind": "card", "title": "Tea", "families": ["systemSmall"],
                "component": "Card", "props": "Props", "refresh": "card",
                "preview": {"title": "Tea"}, "configuration": {"title": "Card", "parameters": [
                    {"name": "pot", "type": "entity", "title": "Pot", "entity": "pot"}]}}],
            "intents": {"entities": {"pot": {"title": "Pot", "rows": "pots"},
                "cup": {"title": "Cup"}}}
        });
        for (name, text) in [
            ("app.contract", contract.to_owned()),
            ("app.json", manifest.to_string()),
        ] {
            fs::write(app.path().join(name), text.replace(edit.0, edit.1)).unwrap();
        }
        let manifest = contract::Manifest::read(app.path()).unwrap();
        let plan = contract::compile_path(&app.path().join("app.contract")).unwrap();
        let digests = digests(app.path(), &manifest, &plan).unwrap_or_else(|e| panic!("{e}"));
        assert_eq!(digests.len(), 1);
        digests[0].clone()
    };
    let installed = digest(("", ""));
    assert!(
        installed.starts_with("host.ios.v1.widget:card#"),
        "{installed}"
    );
    for edit in [
        // What only the app shows, and a value that the app computes.
        ("`Kettle ", "`The kettle is on "),
        ("props=Props(title=\"Tea\")", "props=Props(title=\"Milk\")"),
        ("Red pot", "Blue pot"),
        // A kind that the widget does not offer.
        (r#"{"title":"Cup"}"#, r#"{"title":"Mug"}"#),
    ] {
        assert_eq!(digest(edit), installed, "{edit:?}");
    }
    for edit in [
        ("font-size=20", "font-size=24"),
        ("text title", "text `${title}!`"),
        (r#""title":"Tea""#, r#""title":"Milk""#),
        ("date=clock.", "date=other."),
        ("pots = clock.", "pots = other."),
        (
            r#""rows":"pots","title":"Pot""#,
            r#""rows":"pots","title":"Kettle""#,
        ),
    ] {
        assert_ne!(digest(edit), installed, "{edit:?}");
    }
}

#[test]
fn a_session_opens_the_packaged_plan() {
    let (_app, entries) = card();
    for entry in ["card", "fast"].map(|kind| &entries[kind]) {
        assert!(exact_plan::Plan::decode(&entry.plan.encode()).is_err());
        exact_plan::Plan::decode(&plan(entry)).unwrap();
    }
}

/// A locked phone hides each placement that does not say `data-privacy="public"`.
#[test]
fn the_extension_knows_the_shape_and_the_public_placements_of_an_activity() {
    let (_app, entries) = card();
    let table = activities(&entries);
    let shape = contract::snapshot::shape_digest(&entries["fast"].plan);
    assert!(table.contains(&shape), "{table}");
    let shown = "shown: [true, false, false, false, false, false, false, true]";
    assert!(table.contains(shown), "{table}");
    assert!(bundle(&[], &[], &table).contains("some Widget {\n    ActivityWidget()\n  }"));
}

#[cfg(target_os = "macos")]
const PROBE: &str = r##"
import UIKit
@main struct Probe {
  static func main() {
    let plan = try! Data(contentsOf: URL(fileURLWithPath: "\(plans)/fast.plan"))
    let drawing = ActivityDrawing(plan: plan, state: #"{"note":"Eat","left":1}"#,
      place: 0, textSize: 17, date: Date(), viewport: false)
    let measured = drawing.items(CGSize(width: 140, height: 200))!
    let painted = drawing.items(measured[0].frame.size)!
    measured.withUnsafeBufferPointer { first in
      painted.withUnsafeBufferPointer { second in
        precondition(first.baseAddress == second.baseAddress)
      }
    }
    precondition(drawing.items(CGSize(width: 190, height: 200))![0].frame.width == 190)
    draw("card", nil, nil)
    var intent = Choices_card()
    intent.choice_note = .v_c2_b0C
    draw("card", nil, nil, WidgetSelection(intent.choices))
    for place in [0, 1, 2, 4, 7] { draw("fast", #"{"note":"Eat","left":1}"#, place) }
    draw("fast", #"{"left":1}"#, 0)
  }
  static func draw(
    _ kind: String, _ props: String?, _ place: Int?, _ choices: WidgetSelection = WidgetSelection()
  ) {
    do {
      let plan = try Data(contentsOf: URL(fileURLWithPath: "\(plans)/\(kind).plan"))
      let size = CGSize(width: 140, height: 200)
      print("\(kind) \(place ?? 0)")
      for item in try widgetFrame(
        plan: plan, props: props, choices: choices, size: size, body: 17, date: Date(), place: place)
      {
        let frame = item.frame
        var line = "\(Int(frame.minX)),\(Int(frame.minY)) \(Int(frame.width))x\(Int(frame.height))"
        if let paint = item.paint {
          line += " ground \(String(paint.background_light, radix: 16)) border \(paint.top)"
        }
        if let text = item.paragraph {
          let font = text.font
          let light = String(text.colour?.light ?? 0, radix: 16)
          line += " \(text.text) \(Int(font.size))/\(font.weight) \(light)"
        }
        if let link = item.link { line += " opens \(link)" }
        if let press = item.target.press { line += " presses \(press.name) with \(press.value)" }
        if let picture = item.picture {
          let light = String(picture.style?.light ?? 0, radix: 16)
          line += " \(picture.symbol ? "symbol" : "picture") \(picture.source) \(light)"
          line += " fit \(picture.style?.fit ?? 0) '\(item.name)'"
        }
        if let progress = item.progress { line += " done \(progress)" }
        print(line + (item.heading ? " heading" : "") + (item.hidden ? " hidden" : ""))
      }
    } catch {
      print("error: \(error)")
    }
  }
}
"##;

#[cfg(target_os = "macos")]
#[test]
#[ignore = "daily: compiles the extension's Swift and lays a widget out on an iOS simulator"]
fn the_extension_lays_out_what_the_check_admits() {
    let (app, entries) = card();
    let work = app.path().join("out");
    let sdk = crate::run(
        "xcrun",
        &strings(&["--sdk", "iphonesimulator", "--show-sdk-path"]),
    )
    .unwrap();
    let triple = "arm64-apple-ios17.0-simulator";
    let (mut args, _) =
        module(&work, &entries, &[], "iphonesimulator", sdk.trim(), triple).unwrap();
    // The probe starts instead of the extension.
    let declared = work.join("Declared.swift");
    let swift = fs::read_to_string(&declared).unwrap();
    fs::write(&declared, swift.replace("@main ", "")).unwrap();
    for (kind, entry) in &entries {
        fs::write(work.join(format!("{kind}.plan")), plan(entry)).unwrap();
    }
    let main = work.join("Probe.swift");
    fs::write(&main, format!("{PROBE}let plans = {work:?}\n")).unwrap();
    let probe = work.join("Probe");
    args.push(main.display().to_string());
    args.push(session(true, true).unwrap().display().to_string());
    args.extend(strings(&["-emit-executable", "-o"]));
    args.push(probe.display().to_string());
    crate::run_swift(&args, &work).unwrap();
    let simulator = crate::simulator::Simulator::named_for_automation("widgets").unwrap();
    let output = simulator.run_probe(&probe).unwrap();
    let drawn = String::from_utf8_lossy(&output.stdout);
    let card = |note: &str| {
        format!(
            "\
card 0
0,0 160x220 ground ffffffff border 2.0
10,10 140x28 Kettle 22/400 112233ff heading
10,40 140x23 Seen 20/700 3c3c4399
10,65 140x12 Decoration 10/0 112233ff hidden
10,79 60x36 One two three four five six 10/0 112233ff
10,117 0x24
10,117 20x24 One two 10/0 112233ff
10,143 140x12 opens exact3:///-exact-press/1?from=widget
10,143 140x12 Open 10/0 112233ff
{note}148,2 10x10 ground ffff border 0.0
10,157 140x17
34,157 20x10 picture assets/kettle.png 0 fit 3 'A kettle'
58,157 40x17 done 0.75
10,157 20x10 symbol train ff0000ff fit 0 ''
"
        )
    };
    let activities = "\
fast 0
0,0 140x17 ground 102030ff border 0.0
0,0 140x17
0,0 16x17 Eat 10/0 0
20,0 40x17 done 0.25
fast 1
0,0 16x16
0,0 16x16 symbol flame 0 fit 0 ''
fast 2
0,0 14x12
0,0 14x12 opens exact3:///fast
0,0 14x12 1 h 10/0 88ffff
fast 4
0,0 23x12
0,0 23x12 presses stop with Eat
0,0 23x12 Stop 10/0 0
fast 7
0,0 140x12 ground 405060ff border 0.0
0,0 140x12 b 10/0 0
fast 0
error: the state has another shape
";
    let chosen = card("10,176 140x12 °C 10/0 112233ff\n");
    assert_eq!(
        drawn,
        format!("{}{chosen}{activities}", card("")),
        "{output:?}"
    );
}

#[test]
fn an_origin_omits_activities_even_when_it_reads_them() {
    let (app, _) = card();
    let mut manifest = contract::Manifest::read(app.path()).unwrap();
    manifest.json.as_object_mut().unwrap().remove("widgets");
    let plan = contract::compile(
        r#"type Facts = { linked: bool }
component App:
  resource facts = exactActivities() as shape Facts
  view:
    text `${facts.linked}`
"#,
    )
    .unwrap();
    assert!(exact_core_plan::uses_activities(&plan));
    let selected = crate::build::activities::for_plan(&manifest, &plan, true);
    assert!(!crate::build::images::declared(&selected));
    assert!(digests(app.path(), &selected, &plan).unwrap().is_empty());
}

#[test]
fn drawer_widget_cannot_read_placements() {
    let (app, _) = card();
    let manifest = contract::Manifest::read(app.path()).unwrap();
    fs::create_dir(app.path().join("data")).unwrap();
    fs::write(app.path().join("data/Cargo.toml"), "").unwrap();
    let plan = contract::compile(
        r##"type Placement = { family: string }
type Placed = { readAt: number?, placements: Placement[] }
component App:
  resource placed = placedWidgets(kind="card") as shape Placed
  view:
    column:
      text "${placed.placements.length}"
      canvas surface=rectangle(32, "#d02020") width=32 height=32
"##,
    )
    .unwrap();
    let action = BuildAction::LinkSimulatorApp;
    let mut selected = core_product::Selected::of(&action);
    selected.select_companions(&action, &manifest).unwrap();
    let error = selected
        .link_companions(
            app.path(),
            &manifest,
            &plan,
            &mut String::new(),
            &mut Vec::new(),
        )
        .unwrap_err();
    assert!(
        error.to_string().contains(contract::PLACED_ON_IOS),
        "{error}"
    );
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "links both simulator products"]
fn local_widget_writers() -> Result<()> {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    let source = app.join("app.contract");
    let manifest = json!({"app":{"name":"Shelf","id":"org.example.shelf"},
        "host":{"ios":{"minimumOS":"17.0"}},
        "widgets":[{"kind":"reading","families":["systemSmall"],"component":"Reading",
        "props":"Props","refresh":"values","preview":{"title":"empty"}}]});
    fs::write(app.join("app.json"), manifest.to_string())?;
    for (name, declarations, view, writer) in [
        ("local-widget", "type Note = { id: string, title: string, updatedAt: number }\ncollection notes: Note key id origin:\n  order (updatedAt desc)",
        "list virtualized=true height=384 estimated-item-height=48:\n        for n in notes:\n          text n.title", "_exact_origin_view_widget_values"),
        ("drawer-widget", "", r##"canvas surface=rectangle(32, "#d02020") width=32 height=32"##, "_exact_session_widget_values"),
    ] {
        if declarations.is_empty() {
            crate::tests::link_directory(crate::root().join("apple/tool/tests/canvas/resident/data"), app.join("data")).map_err(|e| e.to_string())?;
        }
        fs::write(&source, format!(r#"type Props = {{ title: string }}
type Entry = {{ date: number, props: Props }}
{declarations}
component App:
  state label = "First"
  derive values = [Entry(date=1, props=Props(title=label))]
  view:
    column:
      text label
      {view}
component Reading:
  props:
    title: string
  view:
    text title
"#))?;
        let product = build_path(Options::development(true), name, &source, true)?;
        let map = ledger::product_link_map(&product)?;
        assert!(
            ledger::live_symbols(&map)?.contains(&writer.as_bytes()),
            "{name} lacks {writer}"
        );
    }
    Ok(())
}
