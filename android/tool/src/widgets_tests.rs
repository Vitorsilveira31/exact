use super::*;

const SOURCE: &str = "type Card = { title: string }
type Entry = { date: number, props: Card }
component App
  state title = \"Oslo\"
  derive next = [Entry(date=0, props=Card(title=title))]
  view
    text title
component Next
  props
    title: string
  view
    text title
";

fn app(widgets: &str) -> (tempfile::TempDir, Plan) {
    let app = tempfile::tempdir().unwrap();
    fs::write(app.path().join("app.contract"), SOURCE).unwrap();
    let manifest =
        format!(r#"{{"app": {{"id": "org.example.trains", "name": "Trains"}}{widgets}}}"#);
    fs::write(app.path().join("app.json"), manifest).unwrap();
    (app, contract::compile(SOURCE).unwrap())
}

fn widget(kind: &str, families: &str) -> String {
    format!(
        r#"{{"kind": "{kind}", "title": "Bob's \"<{kind}>\"", "component": "Next", "props": "Card", "refresh": "next", "families": [{families}], "preview": {{"title": "Preview"}}}}"#
    )
}

/// The names of the staged files, and the text of those that are text.
fn staged(widgets: &[String]) -> std::collections::BTreeMap<String, String> {
    let (app, plan) = app(&format!(r#", "widgets": [{}]"#, widgets.join(",")));
    let out = app.path().join("out");
    let staged = stage_widgets(app.path(), &plan, &out).unwrap();
    assert_eq!(
        staged.widgets,
        widgets.iter().filter(|w| w.contains("system")).count()
    );
    let mut found = std::collections::BTreeMap::new();
    let mut folders = vec![out.clone()];
    while let Some(folder) = folders.pop() {
        for file in fs::read_dir(folder).into_iter().flatten() {
            let path = file.unwrap().path();
            if path.is_dir() {
                folders.push(path);
                continue;
            }
            let name = path
                .strip_prefix(&out)
                .unwrap()
                .to_str()
                .unwrap()
                .replace('\\', "/");
            let text = String::from_utf8_lossy(&fs::read(&path).unwrap()).into_owned();
            if name.ends_with(".xml") && name != "components.xml" {
                roxmltree::Document::parse(&text).unwrap_or_else(|e| panic!("{name}: {e}"));
            }
            found.insert(name, text);
        }
    }
    found
}

#[test]
fn each_entry_has_a_receiver_and_a_provider_that_follow_its_kind() {
    let [a, b] = [
        widget("a", r#""systemSmall", "systemLarge""#),
        widget("b-1", r#""systemMedium""#),
    ];
    let files = staged(&[a.clone(), b.clone()]);
    let swapped = staged(&[b, a]);
    for files in [&files, &swapped] {
        let receivers = &files["components.xml"];
        assert_eq!(receivers.matches("<receiver ").count(), 2);
        for (slug, kind) in [("61", "a"), ("622d31", "b-1")] {
            assert!(receivers.contains(&format!("exact.android.ExactWidget_{slug}\"")));
            let class = format!("class ExactWidget_{slug} : ExactWidget(\"{kind}\", \"{slug}\")");
            assert!(files["Declared.kt"].contains(&class));
            assert!(files.contains_key(&format!("assets/widgets/{slug}.plan")));
        }
        assert!(files["Declared.kt"]
            .contains(r#"Triple("a.values", "next", listOf("exact.android.ExactWidget_61")),"#));
        // Without a `configuration` the APK has no screen for the choices.
        assert!(!receivers.contains("<activity"));
        for off in ["WIDGET_CHOICES = false", "WIDGET_PINS = false"] {
            assert!(files["Declared.kt"].contains(off));
        }
        assert!(!files["res/xml/exact_widget_61.xml"].contains("configure"));
        assert!(!files.contains_key("res/values/exact_widget_configure.xml"));
    }
    let small = &files["res/xml/exact_widget_61.xml"];
    assert!(small.contains(r#"android:targetCellWidth="2" android:targetCellHeight="2""#));
    assert!(small.contains(r#"android:widgetCategory="home_screen""#));
    let medium = &files["res/xml-v36/exact_widget_622d31.xml"];
    assert!(medium.contains(r#"android:targetCellWidth="4" android:targetCellHeight="2""#));
    assert!(medium.contains(r#"android:widgetCategory="home_screen|not_keyguard""#));
    let title = r#"<string name="exact_widget_61_title">Bob\'s \&quot;&lt;a>\&quot;</string>"#;
    assert!(files["res/values/exact_widgets.xml"].contains(title));
}

#[test]
fn an_app_without_a_home_screen_widget_stages_nothing() {
    assert!(staged(&[widget("a", r#""accessoryRectangular""#)]).is_empty());
    let (app, plan) = app("");
    let out = app.path().join("out");
    let staged = stage_widgets(app.path(), &plan, &out).unwrap();
    assert_eq!(staged, Staged::default());
    assert!(!out.exists());
}

/// The app has only a text, so the painters come from the widget alone.
#[test]
fn a_widget_selects_the_painters_that_it_needs() {
    let painters = |view: &str| {
        let (app, plan) = app(&format!(
            r#", "widgets": [{}]"#,
            widget("a", r#""systemSmall""#)
        ));
        let at = SOURCE.rfind("    text title").unwrap();
        let source = format!("{}    {view}\n", &SOURCE[..at]);
        fs::write(app.path().join("app.contract"), source).unwrap();
        let staged = stage_widgets(app.path(), &plan, &app.path().join("out")).unwrap();
        staged.painters
    };
    for (view, needed) in [
        ("text title", &[][..]),
        ("view border=\"1px solid red\"", &[]),
        ("view border=\"1px dashed red\"", &["has_border_patterns"]),
        (
            "view background-image=\"linear-gradient(red, blue)\"",
            &["has_gradients"],
        ),
        (
            "view background-image=\"radial-gradient(red, blue)\"",
            &["has_gradients", "has_background_layers"],
        ),
        ("progress value=1 max=2", &["has_progress"]),
        (
            "image \"symbol:sf/train\" width=20 height=20",
            &["has_symbols"],
        ),
    ] {
        assert_eq!(painters(view), needed, "{view}");
    }
}

/// A build that leaves the widgets out warns only an app that has one.
#[test]
fn only_an_entry_for_a_home_screen_counts_as_a_widget() {
    let small = widget("a", r#""systemSmall""#);
    let lock = widget("a", r#""accessoryRectangular""#).replace("Preview", "systemSmall");
    for (widgets, has) in [(&*small, true), (&lock, false), ("", false)] {
        let (app, plan) = app(&format!(r#", "widgets": [{widgets}]"#));
        let left_out = leaves_out_widgets(app.path(), &plan, "the reason");
        assert_eq!(left_out, Ok(has), "{widgets}");
    }
}

/// An APK without widgets refuses the resource that would read them, for whatever reason it has none.
#[test]
fn an_apk_without_widgets_refuses_the_app_that_reads_them() {
    let plan = contract::compile(CHOICES).unwrap();
    let lock = format!(
        r#", "widgets": [{}]"#,
        widget("a", r#""accessoryRectangular""#)
    );
    for widgets in [None, Some(""), Some(&*lock)] {
        let (app, _) = app(widgets.unwrap_or_default());
        if widgets.is_none() {
            fs::remove_file(app.path().join("app.json")).unwrap();
        }
        let staged = stage_widgets(app.path(), &plan, &app.path().join("out"));
        let refused = staged.unwrap_err().to_string();
        assert!(
            refused.contains("has the kind `a`"),
            "{widgets:?}: {refused}"
        );
        let left_out = leaves_out_widgets(app.path(), &plan, "the reason");
        let refused = left_out.unwrap_err().to_string();
        assert!(refused.contains("the reason"), "{widgets:?}: {refused}");
        fs::write(app.path().join("app.contract"), CHOICES).unwrap();
        let windows = crate::windows_host::compile(app.path(), None, true);
        let refused = windows.unwrap_err();
        assert!(refused.contains("on Windows"), "{widgets:?}: {refused}");
    }
}

#[test]
fn a_kotlin_literal_keeps_its_dollar_and_its_nul() {
    assert_eq!(literal("a$b\0c"), r#""a\$b\u0000c""#);
}

const CHOICES: &str = "type Card = { title: string }
type Entry = { date: number, props: Card }
type Row = { id: string, title: string, within: string? }
type Chosen = { land: string?, city: string? }
type Unit = { unit: string }
type Placement = { family: string, city: string? }
type Placed = { readAt: number?, placements: Placement[] }
component App
  resource placed = placedWidgets(kind=\"a\") as shape Placed
  state title = \"Oslo\"
  derive next = [Entry(date=0, props=Card(title=title))]
  derive rows = [Row(id=\"no\", title=title, within=none)]
  view
    text `${title} ${placed.placements.length}`
component Next
  props
    title: string
  inject
    snapshot_configuration: Chosen
  view
    text `${title} ${snapshot_configuration.city ?? \"\"}`
component Degrees
  props
    title: string
  inject
    snapshot_configuration: Unit
  view
    text `${title} ${snapshot_configuration.unit}`
";

#[test]
fn a_configuration_adds_its_screen_and_what_it_offers() {
    let app = tempfile::tempdir().unwrap();
    fs::write(app.path().join("app.contract"), CHOICES).unwrap();
    let configured = |kind: &str, parameters: &str| {
        let widget = widget(kind, r#""systemSmall""#);
        let end = widget.len() - 1;
        format!(
            r#"{}, "configuration": {{"title": "Ch${kind}", "parameters": [{parameters}]}}}}"#,
            &widget[..end]
        )
    };
    let a = configured(
        "a",
        r#"{"name": "land", "type": "entity", "title": "Land", "entity": "country"}, {"name": "city", "type": "entity", "title": "City", "entity": "city"}"#,
    );
    let b = configured("b", r#"{"name": "unit", "type": "enum", "title": "Unit", "default": "f", "values": [{"value": "c", "title": "Celsius"}, {"value": "f", "title": "Fahrenheit"}]}"#)
        .replace(r#""Next""#, r#""Degrees""#);
    let manifest = format!(
        r##"{{"app": {{"id": "org.example.trains", "name": "Trains"}}, "background_color": "#fff", "theme_color": "#0a84ff",
        "color_scheme_dark": {{"background_color": "#101010"}},
        "intents": {{"entities": {{"country": {{"title": "Country", "rows": "rows"}}, "city": {{"title": "City", "rows": "rows", "within": "country"}}}}}},
        "widgets": [{a}, {b}]}}"##
    );
    fs::write(app.path().join("app.json"), manifest).unwrap();
    let plan = contract::compile(CHOICES).unwrap();
    let out = app.path().join("out");
    let staged = stage_widgets(app.path(), &plan, &out).unwrap();
    assert!(staged.choices);
    let read = |name: &str| fs::read_to_string(out.join(name)).unwrap();

    let components = read("components.xml");
    let activities = components.lines().filter(|l| l.contains("<activity"));
    let screen = activities.collect::<Vec<_>>().concat();
    roxmltree::Document::parse(&screen.replace("android:", "")).unwrap();
    assert_eq!(screen.matches(CONFIGURE).count(), 1);
    // A person can change every choice, and leave out only one with a default.
    let [rows, menu] = ["61", "62"].map(|slug| read(&format!("res/xml/exact_widget_{slug}.xml")));
    assert!(rows.contains(&format!(r#"android:configure="{CONFIGURE}""#)));
    assert!(rows.contains(r#"widgetFeatures="reconfigurable""#));
    assert!(menu.contains(r#"widgetFeatures="reconfigurable|configuration_optional""#));

    let kotlin = read("Declared.kt");
    for part in [
        "WIDGET_CHOICES = true",
        r#"Triple("country.rows", "rows", listOf("exact.android.ExactWidget_61")),"#,
        r#""exact.android.ExactWidget_61" to WidgetConfiguration("a", "Ch\$a", listOf("#,
        r#"WidgetParameter("land", "Land", entity = "country", row = "Country"),"#,
        r#"WidgetParameter("city", "City", entity = "city", row = "City", within = "land"),"#,
        r#"WidgetParameter("unit", "Unit", listOf(WidgetRow("c", "Celsius"), WidgetRow("f", "Fahrenheit")), "f"),"#,
        r#"placedWidgets = listOf<String>("exact.android.ExactWidget_61")"#,
    ] {
        assert!(kotlin.contains(part), "{part}\n{kotlin}");
    }

    // Without an offer the receivers store no choices for one.
    assert!(kotlin.contains("WIDGET_PINS = false"));

    let [day, night] = ["values", "values-night"]
        .map(|dir| read(&format!("res/{dir}/exact_widget_configure.xml")));
    assert!(day.contains("DeviceDefault.Light.NoActionBar") && day.contains("#ffffffff"));
    assert!(day.contains(r##""android:colorAccent">#ff0a84ff<"##));
    assert!(night.contains("DeviceDefault.NoActionBar") && night.contains("#ff101010"));
}

#[test]
fn an_offered_widget_takes_its_choices_and_needs_the_widgets() {
    let app = Path::new(env!("CARGO_MANIFEST_DIR")).join("../../modules/packages/device/tests/pin");
    let entry = app.join("app.contract");
    let source = fs::read_to_string(&entry).unwrap();
    let (plan, _) = contract::compile_path_source_mapped(&entry, &source).unwrap();
    let out = tempfile::tempdir().unwrap();
    stage_widgets(&app, &plan, out.path()).unwrap();
    let kotlin = fs::read_to_string(out.path().join("Declared.kt")).unwrap();
    assert!(kotlin.contains("WIDGET_PINS = true"));
    assert!(kotlin.contains(r#"listedWidgets = listOf("forecast" to "666f726563617374")"#));
    let refused = leaves_out_widgets(&app, &plan, "the reason").unwrap_err();
    let text = refused.to_string();
    assert!(
        text.contains("`requestPinWidget` needs") && text.contains("the reason"),
        "{text}"
    );
}

/// `WidgetPaintTest.kt` draws with these layouts. `EXACT_UPDATE=1` writes them again.
#[test]
fn the_pixel_comparison_has_the_layouts_of_the_build() {
    let folder =
        Path::new(env!("CARGO_MANIFEST_DIR")).join("../hybrid/tests/material/widget/res/layout");
    for (name, xml) in layouts() {
        let file = folder.join(format!("exact_widget{name}.xml"));
        // The clocks differ in their faces alone.
        if name.starts_with("_clock") && name != "_clock_sans_serif_400" {
            continue;
        }
        if std::env::var_os("EXACT_UPDATE").is_some() {
            fs::write(&file, &xml).unwrap();
        }
        assert_eq!(fs::read_to_string(&file).unwrap_or_default(), xml, "{name}");
    }
}
