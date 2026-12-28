//! A design's dial that an action changes (LLP 1172.020 E3), as published for the web.
use exact_color::dial::{Colour, Formula, Hue};
use exact_static_web::request;
use std::fmt::Write;
use std::io::Cursor;
use std::path::{Path, PathBuf};
use std::time::Duration;

const DESIGN: &str = "forma appearance

dials
  hue: number = 295  in 0..360  step=1  runtime

theme
  bg.page = light-dark(oklch(0.985 0.005 hue), oklch(0.17 0.015 hue))
  text.primary = light-dark(oklch(0.25 0.03 hue), oklch(0.93 0.015 hue))  pair=bg.page
  primary.fill = light-dark(oklch(0.54 calc(0.11 + 0.1 * pow(max(0, cos((hue - 295) * 1deg)), 3)) hue), oklch(0.8 0.15 hue))
  primary.on-fill = light-dark(#ffffff, oklch(0.2 0.03 hue))  pair=primary.fill
  plain = light-dark(#336699, #99ccff)
";

const APP: &str = r##"component App:
  action pick(value: number):
    setDial("hue", value)
  view:
    column background-color="bg.page" color="text.primary" padding=16 gap=12:
      input type="range" min=0 max=360 step=1 value=dial("hue") input=pick aria-label="Hue" testId="hue"
      row background-color="primary.fill" color="primary.on-fill" padding=12 testId="row":
        text `Hue ${dial("hue")}` testId="text"
      row background-color="plain" testId="plain":
        text "Plain"
      row background-color="oklch(0.985 0.005 295)" testId="literal":
        text "Literal"
"##;

/// The accent of the design follows the dial. `parts` is what a dial has beyond `runtime`.
fn accent(parts: &str) -> String {
    let design = DESIGN.replace("step=1  runtime", &format!("step=1  runtime{parts}"));
    format!("{design}  AccentColor = light-dark(oklch(0.565 0.15 hue), oklch(0.8 0.15 hue))\n  tint = AccentColor\n")
}

fn accent_app() -> String {
    format!(
        r##"{APP}      input type="checkbox" checked=true aria-label="On" testId="box"
      input type="checkbox" switch checked=true aria-label="Switch" testId="switch"
      input type="range" value=3 max=9 aria-label="Level" testId="level"
      a "Read" href="https://example.com" testId="link"
      button "Done" background-color="AccentColor" press=pick(100) testId="done"
      text "On" background-color="AccentColor" color="AccentColorText" testId="ink"
      column accent-color="#cc4411":
        input type="checkbox" checked=true aria-label="Own" testId="own"
        text "Own" background-color="AccentColor" testId="own-fill"
        column accent-color="auto":
          input type="checkbox" checked=true aria-label="Auto" testId="auto"
        column accent-color="tint":
          input type="checkbox" checked=true aria-label="Alias" testId="alias"
      column color-scheme="dark":
        input type="checkbox" checked=true aria-label="Dark" testId="dark"
"##
    )
}

fn app(root: &Path, design: &str, contract: &str) -> PathBuf {
    std::fs::create_dir_all(root).unwrap();
    std::fs::write(root.join("app.forma"), design).unwrap();
    std::fs::write(root.join("app.contract"), contract).unwrap();
    std::fs::write(root.join("app.json"), r##"{"name":"Dial","short_name":"Dial","id":"dev.exact.dial","start_url":"/","display":"standalone","theme_color":"#ffffff","background_color":"#ffffff","app":{"id":"dev.exact.dial","name":"Dial"}}"##).unwrap();
    root.into()
}

fn publish(app: &Path, out: &Path, development: bool, fragment: Option<&str>) -> String {
    let result = exact_static_web::build(&exact_static_web::Build {
        app: app.into(),
        out: out.into(),
        development,
        fragment: fragment.map(Into::into),
    });
    assert_eq!(result.exit_code, 0, "{:?}", result.findings);
    std::fs::read_to_string(out.join("index.html")).unwrap()
}

/// Two run-time dials, a mode beside them, and subtrees that pin a mode or a scheme.
const MODES: &str = "forma appearance

axes
  tone = calm | vivid

dials
  hue: number = 295  in 0..360  step=1  runtime
  warm: number = 40  in 0..90  step=0.5  runtime

theme
  bg.page = light-dark(oklch(0.985 0.005 hue), oklch(0.17 0.015 hue))
  primary.fill = light-dark(oklch(0.54 0.1 hue), oklch(0.8 0.1 hue))
    when tone=vivid: light-dark(oklch(0.6 0.2 hue), oklch(0.7 0.2 calc(hue + 60)))
  ink = light-dark(oklch(0.3 0.1 warm), oklch(0.9 0.1 warm / 0.8))
    when tone=vivid: light-dark(#112233, oklch(0.8 0.1 warm))
  ring = light-dark(oklch(0.5 0.1 hue), #ffffff)
";

const MODES_APP: &str = r##"component App:
  action pick(value: number):
    setDial("hue", value)
  action warm(value: number):
    setDial("warm", value)
  action vivid:
    setMode("tone", "vivid")
  view:
    column background-color="bg.page" color="ink":
      input type="range" min=0 max=360 step=1 value=dial("hue") input=pick aria-label="Hue" testId="hue"
      input type="range" min=0 max=90 step=0.5 value=dial("warm") input=warm aria-label="Warm" testId="warm"
      button "Vivid" press=vivid testId="vivid"
      row background-color="primary.fill" testId="row":
        text "Follows the window" testId="text"
      column color-scheme="dark" testId="dark":
        row background-color="primary.fill" testId="dark-row":
          text "Dark" testId="dark-text"
      column -exact-mode="tone=vivid":
        row background-color="primary.fill" testId="pin-row":
          text "Pinned" testId="pin-text"
      row border="2px solid ring" box-shadow="0px 1px 4px ring" background-image="linear-gradient(primary.fill, #000)" testId="compound":
        text "Compound"
"##;

/// Reads and writes from a child, through a `fn`, in an initializer, and with no reader at all.
const PARTS_APP: &str = r##"fn label(prefix: string) -> string:
  `${prefix} ${dial("hue")}`

fn twice() -> string:
  label("Hue") + label("!")

component App:
  state opened = dial("hue") + 1
  state zero = 0
  state failing = false
  derive ratio = failing ? zero / zero : 1
  action off(value: number):
    setDial("hue", value + 0.4)
  action broken:
    setDial("hue", 10)
    failing = true
  action nothing:
    setDial("hue", zero / zero)
  view:
    column background-color="bg.page" color="text.primary":
      input type="range" min=-100 max=1000 step=0.1 value=dial("hue") input=off aria-label="Hue" testId="hue"
      button "Broken" press=broken testId="broken"
      button "Nothing" press=nothing testId="nothing"
      for at in [30, 200] key=at:
        Swatch(at=at)
      row background-color=(opened > 0 ? "primary.fill" : "plain") testId="row":
        text twice() testId="text"
      text `${opened}` testId="opened"
      text `${ratio}` testId="ratio"

component Swatch:
  props
    at: number
  action choose:
    setDial("hue", at)
  view:
    button label(at.toString()) press=choose testId=`swatch-${at}`
"##;

const SILENT_APP: &str = r##"component App:
  action green:
    setDial("hue", 120)
  view:
    column background-color="bg.page" color="text.primary":
      button "Green" press=green testId="green"
      row background-color="primary.fill" testId="row":
        text "No reader" testId="text"
"##;

const ROUTED_APP: &str = r##"routes nav:
  home "/" Home
  about "/about" About

component App:
  action show:
    nav = push(nav, path("about"))
  view:
    column background-color="bg.page" color="text.primary":
      button "About" press=show testId="about"
      outlet

component Home:
  action pick(value: number):
    setDial("hue", value)
  view:
    column:
      input type="range" min=0 max=360 step=1 value=dial("hue") input=pick aria-label="Hue" testId="hue"

component About:
  view:
    row background-color="primary.fill" testId="row":
      text "About" testId="text"
"##;

/// The browser can refuse the history entry after the page has the step's look, and leaving
/// the field sets the dial within the turn that leaves the route.
const DEPARTING_APP: &str = r##"routes nav:
  home "/" Home
  about "/about" About

component App:
  action green:
    setDial("hue", 120)
    nav = push(nav, path("about"))
  action show:
    nav = push(nav, path("about"))
  view:
    column background-color="bg.page" color="text.primary":
      text `Hue ${dial("hue")}` testId="text"
      button "Green" press=green testId="green"
      button "About" press=show testId="about"
      outlet

component Home:
  state name = ""
  action typed(value: string):
    name = value
  action left:
    setDial("hue", 30)
  view:
    column:
      input value=name input=typed blur=left aria-label="Name" testId="name"

component About:
  view:
    row background-color="primary.fill" testId="row":
      text "About"
"##;

/// `(l, c0, c1, peak, n, offset)` of a colour in each form a token can have.
const FORMS: [(f64, f64, f64, f64, u8, f64); 7] = [
    (0.6, 0.1, 0.0, 0.0, 1, 0.0),
    (0.985, 0.005, 0.0, 0.0, 1, 0.0),
    (0.17, 0.015, 0.0, 0.0, 1, 60.0),
    (0.45, 0.08, 0.0, 0.0, 1, -60.0),
    (0.54, 0.11, 0.1, 295.0, 3, 0.0),
    (0.8, 0.1, -0.05, 100.0, 1, 0.0),
    (0.35, 0.05, 0.04, 20.0, 8, 60.0),
];

/// Mixes of a colour that follows the dial: with each kind of space, way round the hues and
/// share, with a gray, and with a second one that follows it.
const MIXES: [&str; 14] = [
    "in oklch, oklch(0.5 0.1 240) 85%, oklch(0.5 0.1 HUE) 15%",
    "in oklch longer hue, oklch(0.6 0.08 HUE) 30%, color(srgb 0.2 0.4 0.6) 70%",
    "in oklch, oklch(0.6 0.08 HUE) 40%, color(srgb 0.5 0.5 0.5) 60%",
    "in oklab, oklch(0.6 0.08 HUE) 8%, color(srgb 1 1 1) 92%",
    "in oklab, oklch(0.54 calc(0.11 + 0.1 * pow(max(0, cos((HUE - 295) * 1deg)), 3)) HUE) 60%, oklch(0.9 0.02 calc(HUE + 60)) 40%",
    "in lab, oklch(0.6 0.08 HUE) 50%, color(srgb 0.2 0.4 0.6) 50%",
    "in lch increasing hue, oklch(0.6 0.08 HUE) 50%, color(srgb 0.2 0.4 0.6) 50%",
    "in srgb, oklch(0.6 0.08 HUE) 50%, color(srgb 0.2 0.4 0.6) 50%",
    "in srgb-linear, oklch(0.6 0.08 HUE) 50%, color(srgb 0.2 0.4 0.6) 50%",
    "in xyz-d50, oklch(0.6 0.08 HUE) 50%, color(srgb 0.2 0.4 0.6) 50%",
    "in hsl, oklch(0.6 0.08 HUE) 50%, color(srgb 0.2 0.4 0.6) 50%",
    "in hwb, oklch(0.6 0.08 HUE) 50%, color(srgb 0.2 0.4 0.6) 50%",
    "in oklab, oklch(0.6 0.08 HUE) 50%, hsl(210 50% 40%) 50%",
    "in hsl, oklch(0.6 0.08 HUE) 50%, hwb(210 20% 40%) 50%",
];

/// A design and an app with a row for each form, and the colour of each at
/// every hue as the design's check computes it: null outside sRGB.
fn forms() -> (String, String, serde_json::Value) {
    let head = DESIGN.split("  bg.page").next().unwrap();
    let mut design = head.to_owned();
    let mut rows = String::new();
    let mut expected = Vec::new();
    let formulas = FORMS.map(|(l, c0, c1, peak, n, offset)| {
        Colour::One(Formula {
            l,
            a: 1.0,
            c0,
            c1,
            peak,
            n,
            hue: Hue::Own(offset),
        })
    });
    let mixes = MIXES.map(|mix| {
        let text = format!("color-mix({})", mix.replace("HUE", "var(--exact-dial-hue)"));
        Colour::parse(&text).expect(mix).0
    });
    for (i, formula) in formulas.into_iter().chain(mixes).enumerate() {
        let text = formula.css("hue").replace("var(--exact-dial-hue)", "hue");
        writeln!(design, "  form.n{i} = {text}  scheme=fixed").unwrap();
        writeln!(
            rows,
            "      row height=8 background-color=\"form.n{i}\" testId=\"form-{i}\""
        )
        .unwrap();
        let at = |hue| {
            let colour = formula.at(f64::from(hue));
            let c = colour.srgb8();
            colour.in_srgb().then_some([c.r, c.g, c.b])
        };
        expected.push((0..=360).map(at).collect::<Vec<_>>());
    }
    let app = format!(
        r##"component App:
  action pick(value: number):
    setDial("hue", value)
  view:
    column:
      input type="range" min=0 max=360 step=1 value=dial("hue") input=pick aria-label="Hue" testId="hue"
{rows}"##
    );
    (design, app, serde_json::json!(expected))
}

/// 1,000 rows, each with two colours that follow the dial.
const CROWD_APP: &str = r##"data TENS: number[] = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9]

component App:
  action pick(value: number):
    setDial("hue", value)
  view:
    column background-color="bg.page" color="text.primary":
      input type="range" min=0 max=360 step=1 value=dial("hue") input=pick aria-label="Hue" testId="hue"
      for a in TENS key=a:
        for b in TENS key=b:
          for c in TENS key=c:
            row background-color="primary.fill" color="primary.on-fill" testId=`row-${a}${b}${c}`:
              text "Row"
"##;

/// The design with a dial that the app keeps.
fn kept() -> String {
    DESIGN.replace("step=1  runtime", "step=1  runtime persist")
}

/// A page that a server renders for each request, with an action and no slider.
const REQUEST_APP: &str = r##"routes nav:
  shop "/" render=build:
    product "/products/:id" render=request

type Product = {
  name: string,
}

source product(id: string) -> Product:
  url "https://shop.example/product/{id}"

component App:
  derive route = top(nav)
  derive open = route.name == "product"
  resource item = product(route.params.id) when open as shape Product else empty()
  state saved = false
  action save:
    saved = !saved
  action green:
    setDial("hue", 120)
  view:
    column background-color="bg.page" color="text.primary":
      row background-color="primary.fill" testId="row":
        text open ? item.name : "Shop" testId="text"
      button "Green" press=green testId="green"
      button press=save testId="save":
        text saved ? "Saved" : "Save"
"##;

const LIMITS: request::Limits = request::Limits {
    requests: 4,
    waves: 4,
    reply_bytes: 1 << 16,
    total_bytes: 1 << 18,
    fetch_timeout: Duration::from_secs(10),
    render_timeout: Duration::from_secs(30),
};

fn product(_: request::Get<'_>) -> std::io::Result<request::Upstream<Cursor<&'static [u8]>>> {
    Ok(request::Upstream {
        status: 200,
        headers: vec![("content-type".into(), "application/json".into())],
        body: Cursor::new(br#"{"name":"Lamp 7"}"#),
    })
}

/// Every published document of `site`, by its path.
fn documents(site: &Path) -> Vec<(PathBuf, String)> {
    let (mut found, mut folders) = (Vec::new(), vec![site.to_owned()]);
    while let Some(folder) = folders.pop() {
        for entry in std::fs::read_dir(folder).unwrap() {
            let path = entry.unwrap().path();
            if path.is_dir() {
                folders.push(path);
            } else if path.extension().is_some_and(|e| e == "html") {
                let html = std::fs::read_to_string(&path).unwrap();
                found.push((path, html));
            }
        }
    }
    found
}

const KEY: &str = "exact:persist:v1:dev.exact.dial:#dial.hue";

/// The script of the head that names the dial's key.
fn head_script(html: &str) -> Option<&str> {
    let head = &html[..html.find("</head>")?];
    let mut scripts = head.split("<script>").skip(1);
    scripts.find_map(|s| {
        let script = s.split("</script>").next()?;
        script.contains(KEY).then_some(script)
    })
}

/// Each document of an app that keeps its dial reads the value in its head, also one without
/// a slider. A dial without `persist`, and an embedded app, keep nothing.
#[test]
fn a_kept_dial_is_read_in_the_head_of_every_document() {
    let temp = tempfile::tempdir().unwrap();
    let source = app(&temp.path().join("kept"), &kept(), ROUTED_APP);
    let out = temp.path().join("site");
    publish(&source, &out, false, None);
    let pages = documents(&out);
    let shown: Vec<_> = pages
        .iter()
        .filter(|(_, html)| html.contains("--exact-dial-hue"))
        .collect();
    assert_eq!(shown.len(), 2, "{pages:?}");
    for (path, html) in shown {
        assert!(head_script(html).is_some(), "{path:?}");
    }

    let html = publish(&source, &temp.path().join("part"), false, Some("part"));
    assert!(!html.contains("localStorage") && !html.contains(KEY));

    let source = app(&temp.path().join("fixed"), DESIGN, ROUTED_APP);
    let out = temp.path().join("fixed-site");
    publish(&source, &out, false, None);
    for (path, html) in documents(&out) {
        assert!(!html.contains("localStorage"), "{path:?}");
        assert!(!html.contains("exact:persist"), "{path:?}");
    }
}

/// A dial that no page sets yet, in an app with a page for each document of a list.
const UNSET_APP: &str = r##"routes nav:
  home "/" render=build
  doc "/docs/:slug" render=build pages=["one"]
  notfound render=build

component App:
  state count = 0
  action more:
    count = count + 1
  derive route = top(nav)
  view:
    column background-color="bg.page" color="text.primary":
      row background-color="primary.fill" testId="row":
        text route.url testId="text"
      if route.name == "home":
        button `More ${count}` press=more
"##;

/// The page computes each dial when it starts, also where nothing sets or shows its value.
#[test]
fn a_dial_that_nothing_sets_is_published() {
    let temp = tempfile::tempdir().unwrap();
    for (name, design, scripts) in [("fixed", DESIGN, 0), ("kept", &kept(), 3)] {
        let source = app(&temp.path().join(name), design, UNSET_APP);
        let out = temp.path().join(format!("{name}-site"));
        publish(&source, &out, false, None);
        let pages = documents(&out);
        assert_eq!(pages.len(), 3);
        let found = pages.iter().filter(|(_, html)| head_script(html).is_some());
        assert_eq!(found.count(), scripts, "{name}");
    }
}

/// An embedded app keeps no state, so its files name neither the storage nor the key.
#[test]
fn an_embedded_app_keeps_no_dial() {
    let temp = tempfile::tempdir().unwrap();
    let out = temp.path().join("embed");
    let built = exact_static_web::build_embed(
        &exact_static_web::Build {
            app: app(&temp.path().join("app"), &kept(), APP),
            out: out.clone(),
            development: false,
            fragment: None,
        },
        &Default::default(),
    );
    assert_eq!(built.exit_code, 0, "{:?}", built.findings);
    let script = std::fs::read_to_string(out.join("index.js")).unwrap();
    assert!(script.contains("--exact-dial-hue"));
    assert!(!script.contains("localStorage") && !script.contains(KEY));
}

/// `app.json` cannot give a dial another key: the head reads only its own.
#[test]
fn a_kept_dial_has_no_declared_settings_key() {
    let temp = tempfile::tempdir().unwrap();
    let source = app(temp.path(), &kept(), APP);
    let manifest = std::fs::read_to_string(source.join("app.json")).unwrap();
    let settings = r##"{"web_settings":{"version":1,"slots":{"#dial.hue":{}}},"##;
    std::fs::write(source.join("app.json"), manifest.replacen('{', settings, 1)).unwrap();
    let result = exact_static_web::build(&exact_static_web::Build {
        app: source,
        out: temp.path().join("out"),
        development: false,
        fragment: None,
    });
    let said = format!("{:?}", result.findings);
    assert_ne!(result.exit_code, 0);
    assert!(said.contains("#dial.hue must name a root state"), "{said}");
}

/// The slider's app with sign-in, which keeps a value for each account.
fn account_app(root: &Path, routes: &str) -> PathBuf {
    let account = "component App:
  resource account = exactAccount() as shape Account
";
    let contract = APP.replacen("component App:\n", account, 1);
    let types = "type Account = { state: string, subject: string, error: string }\n\n";
    let source = app(root, &kept(), &format!("{routes}{types}{contract}"));
    let manifest = include_str!("auth-cookie/app.json");
    std::fs::write(source.join("app.json"), manifest).unwrap();
    source
}

/// An account's value is read once its sign-in is confirmed, so the head has no script. Routed
/// pages with sign-in keep nothing.
#[test]
fn a_kept_dial_waits_for_the_account_or_is_refused_by_name() {
    let temp = tempfile::tempdir().unwrap();
    let source = account_app(&temp.path().join("one"), "");
    let html = publish(&source, &temp.path().join("site"), false, None);
    let (head, page) = html.split_once("</head>").unwrap();
    assert!(!head.contains("localStorage"), "{head}");
    assert!(page.contains("#dial.hue") && page.contains("persistOpen("));

    let routes = "routes nav:\n  home \"/\"\n  about \"/about\"\n\n";
    let result = exact_static_web::build(&exact_static_web::Build {
        app: account_app(&temp.path().join("routed"), routes),
        out: temp.path().join("routed-site"),
        development: false,
        fragment: None,
    });
    let why = "routed account sign-in cannot share state between logins. Remove `persist` from the line of the dial `hue` in the design";
    assert!(format!("{:?}", result.findings).contains(why), "{result:?}");
}

/// A page that a server renders for each request follows the rule of `state … persist`.
#[test]
fn a_page_rendered_for_a_request_has_the_script_only_with_its_actions() {
    let temp = tempfile::tempdir().unwrap();
    let source = app(temp.path(), &kept(), REQUEST_APP);
    let server = request::prepare(&source).unwrap_or_else(|why| panic!("{why:?}"));
    let plain = request::render_compiled(&server, "/products/7", LIMITS, product).unwrap();
    let why = "Serve the published shell for client state or timers";
    assert_eq!(plain.refusal.as_deref(), Some(why));
    let live = request::render_interactive(&server, "/products/7", LIMITS, product).unwrap();
    assert!(live.html.contains("Lamp 7"));
    assert!(head_script(&live.html).is_some());
}

/// A page of the design tool, and the edit of one formula that it offers. The lobe is 0 at the
/// default hue, so both formulas have one colour there.
fn edited_formula(root: &Path, out: &Path) {
    let mut design = exact_static_web::Design::read(&app(root, DESIGN, APP)).unwrap();
    let launched = design.publish(out);
    assert_eq!(launched.exit_code, 0, "{:?}", launched.findings);
    let lobe = "light-dark(oklch(0.985 calc(0.005 + 0.1 * max(0, cos((hue - 120) * 1deg))) hue), oklch(0.17 0.015 hue))";
    let edit = design.prepare_token_edit("bg.page", lobe).unwrap();
    assert!(!edit.requires_reopen());
    std::fs::write(out.join("edit.json"), edit.table.to_string()).unwrap();
}

#[test]
fn an_edit_of_a_formula_alone_changes_the_open_page() {
    let temp = tempfile::tempdir().unwrap();
    let out = temp.path().join("site");
    edited_formula(&temp.path().join("app"), &out);
    let edit = std::fs::read_to_string(out.join("edit.json")).unwrap();
    assert!(edit.contains("cos((var(--exact-dial-hue) - 120)"), "{edit}");
}

/// The sites that `run-time-dial-browser.test.mjs` opens.
#[test]
#[ignore = "browser publications"]
fn run_time_dial_publications() {
    let out = PathBuf::from(std::env::var_os("EXACT_DIAL_OUT").unwrap());
    let temp = tempfile::tempdir().unwrap();
    let (forms, forms_app, expected) = forms();
    // A publication with a remote surface writes the policy of each document.
    let policed = format!("{APP}      remote-surface testId=\"slot\":\n        text \"Slot\"\n");
    std::fs::create_dir_all(&out).unwrap();
    std::fs::write(out.join("forms.json"), expected.to_string()).unwrap();
    for (name, design, contract) in [
        ("plain", DESIGN, APP),
        ("modes", MODES, MODES_APP),
        ("parts", DESIGN, PARTS_APP),
        ("silent", DESIGN, SILENT_APP),
        ("routed", DESIGN, ROUTED_APP),
        ("departing", DESIGN, DEPARTING_APP),
        ("forms", &forms, &forms_app),
        ("crowd", DESIGN, CROWD_APP),
        ("kept", &kept(), APP),
        ("kept-routed", &kept(), ROUTED_APP),
        ("kept-unset", &kept(), UNSET_APP),
        ("kept-parts", &kept(), PARTS_APP),
        ("kept-request", &kept(), REQUEST_APP),
        ("kept-policy", &kept(), &policed),
        ("accent", &accent(" persist"), &accent_app()),
    ] {
        let source = app(&temp.path().join(name), design, contract);
        for development in [false, true] {
            let site = out.join(format!("{name}-{development}"));
            publish(&source, &site, development, None);
        }
    }
    let source = account_app(&temp.path().join("kept-account"), "");
    publish(&source, &out.join("kept-account-false"), false, None);
    edited_formula(&temp.path().join("edited"), &out.join("edited"));
    let server = request::prepare(&temp.path().join("kept-request")).unwrap();
    let live = request::render_interactive(&server, "/products/7", LIMITS, product).unwrap();
    let page = out.join("kept-request-false/products/7");
    std::fs::create_dir_all(&page).unwrap();
    std::fs::write(page.join("index.html"), live.html).unwrap();
    let source = app(&temp.path().join("copies"), &accent(""), &accent_app());
    let mut both = String::from("<!doctype html><meta charset=utf-8><link rel=icon href=data:,>");
    for root in ["left", "right"] {
        let fragment = publish(&source, &temp.path().join(root), false, Some(root));
        both += &format!("<section id=\"{root}\">{fragment}</section>");
    }
    std::fs::create_dir_all(out.join("fragments")).unwrap();
    std::fs::write(out.join("fragments/index.html"), both).unwrap();
    let embedded = exact_static_web::build_embed(
        &exact_static_web::Build {
            app: source,
            out: out.join("embed"),
            development: false,
            fragment: None,
        },
        &Default::default(),
    );
    assert_eq!(embedded.exit_code, 0, "{:?}", embedded.findings);
    for shadow in [true, false] {
        let name = if shadow { "shadow" } else { "light" };
        std::fs::create_dir_all(out.join(name)).unwrap();
        std::fs::write(
            out.join(name).join("index.html"),
            format!(r##"<!doctype html><meta charset=utf-8><link rel=icon href=data:,><section id="left"></section><section id="right"></section><script type="module">import {{mount}} from '/index.js';for(const id of ['left','right'])mount(document.getElementById(id),{{shadow:{shadow}}});document.body.dataset.ready='';</script>"##),
        )
        .unwrap();
    }
}
