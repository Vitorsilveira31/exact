use super::*;

#[test]
fn wave4_web_fixes_static_nav_push_routes_modal_dynamic_assets_and_persist() {
    let tmp = tempfile::tempdir().unwrap();

    // 1. Interactive `pages=` route with `nav = push(nav, url)` keeps sibling static route arms.
    let nav_app = tmp.path().join("nav-app");
    let nav_out = tmp.path().join("nav-dist");
    write(
        &nav_app,
        "app.json",
        r#"{"name":"NavMix","lang":"en","app":{"id":"dev.exact.navmix","name":"NavMix"}}"#,
    );
    write(
        &nav_app,
        "items.json",
        r#"[{"slug":"a","title":"Item A"},{"slug":"b","title":"Item B"}]"#,
    );
    write(
        &nav_app,
        "app.contract",
        r#"type Item = { slug: string, title: string }
data items: Item[] from "./items.json"
routes nav:
  home "/" render=build
  about "/about" render=build
  item "/items/:slug" render=build pages=items.map(x => x.slug)
  notfound render=build

component App:
  state count = 1
  action follow(url: string):
    nav = push(nav, url)
  action inc:
    count = count + 1
  view:
    column:
      link(href=path("about"), press=follow(path("about"))):
        text("About")
      if top(nav).name == "about":
        text("About Body", testId="about-body")
      elif top(nav).name == "item":
        text(`${count}`)
        button("Inc", press=inc)
      else:
        text("Home Body")
"#,
    );
    let env = build(&Build {
        app: nav_app,
        out: nav_out.clone(),
        development: false,
        fragment: None,
    });
    assert_eq!(env.exit_code, 0, "nav mix failed: {:?}", env.findings);
    let mut item_bundle = fs::read_to_string(nav_out.join("items/a/index.html")).unwrap();
    if let Ok(entries) = fs::read_dir(nav_out.join("regions")) {
        for e in entries.flatten() {
            if e.path().extension().is_some_and(|x| x == "js") {
                item_bundle.push_str(&fs::read_to_string(e.path()).unwrap());
            }
        }
    }
    assert!(
        item_bundle.contains("about-body"),
        "interactive pages= route with push(nav, url) must retain sibling route arms so navigation never renders blank"
    );

    // 2. Non-tab single-root push/pop stack + navigationPresentation="modal".
    let modal_app = tmp.path().join("modal-app");
    let modal_out = tmp.path().join("modal-dist");
    write(
        &modal_app,
        "app.json",
        r#"{"name":"ModalApp","lang":"en","app":{"id":"dev.exact.modalapp","name":"ModalApp"}}"#,
    );
    write(
        &modal_app,
        "app.contract",
        r#"routes nav:
  home "/":
    composer "/new"

component App:
  action openModal:
    nav = push(nav, path("composer"))
  action closeModal:
    nav = back(nav)
  view:
    column position="relative" height=300:
      for entry in stack(nav) key=entry.id:
        column navigationKey=`${entry.id}` navigationPresentation=(entry.name == "composer" ? "modal" : "") position="absolute" inset=0:
          if entry.name == "home":
            button("Open", press=openModal)
          else:
            text("Composer Sheet")
            button("Close", press=closeModal)
"#,
    );
    let env = build(&Build {
        app: modal_app,
        out: modal_out.clone(),
        development: false,
        fragment: None,
    });
    assert_eq!(
        env.exit_code, 0,
        "modal/push build failed: {:?}",
        env.findings
    );
    let modal_html = fs::read_to_string(modal_out.join("index.html")).unwrap();
    assert!(
        modal_html.contains("data-route-modal")
            && modal_html.contains("Escape")
            && modal_html.contains("aria-modal"),
        "modal route must project data-route-modal, aria-modal, and Escape dismissal: {modal_html}"
    );

    // 3. Dynamic data-driven local assets (`image p.file`) are collected and rewritten via $image().
    let img_app = tmp.path().join("img-app");
    let img_out = tmp.path().join("img-dist");
    write(
        &img_app,
        "app.json",
        r#"{"name":"Gallery","lang":"en","app":{"id":"dev.exact.gallery","name":"Gallery"}}"#,
    );
    let png_1x1: &[u8] = &[
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44,
        0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1F,
        0x15, 0xC4, 0x89, 0x00, 0x00, 0x00, 0x0A, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9C, 0x63, 0x00,
        0x01, 0x00, 0x00, 0x05, 0x00, 0x01, 0x0D, 0x0A, 0x2D, 0xB4, 0x00, 0x00, 0x00, 0x00, 0x49,
        0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82,
    ];
    fs::create_dir_all(img_app.join("assets")).unwrap();
    fs::write(img_app.join("assets/sunrise.png"), png_1x1).unwrap();
    write(
        &img_app,
        "app.contract",
        r#"type Photo = { id: string, file: string }
routes nav:
  home "/" render=build
component App:
  state photos: Photo[] = [Photo(id="s", file="assets/sunrise.png")]
  state active = "s"
  derive visible = photos.slice(0, 8).filter(p => p.id == active)
  action flip:
    active = "s"
  view:
    column:
      for p in visible key=p.id:
        image p.file aria-label=p.id width=40 height=40
      button("Refresh", press=flip)
"#,
    );
    let env = build(&Build {
        app: img_app,
        out: img_out.clone(),
        development: false,
        fragment: None,
    });
    assert_eq!(
        env.exit_code, 0,
        "dynamic asset build failed: {:?}",
        env.findings
    );
    let assets_dir: Vec<_> = fs::read_dir(img_out.join("assets"))
        .expect("assets directory published")
        .flatten()
        .map(|e| e.file_name().to_string_lossy().to_string())
        .collect();
    assert!(
        assets_dir
            .iter()
            .any(|name| name.starts_with("sunrise.") && name.ends_with(".png")),
        "dynamic image p.file must publish hashed sunrise asset: {assets_dir:?}"
    );
    let img_html = fs::read_to_string(img_out.join("index.html")).unwrap();
    assert!(
        img_html.contains("assets/sunrise.png"),
        "$image runtime must rewrite local assets/sunrise.png to hashed asset URL"
    );

    let (setup, lookup) = img_html.split_once("function $image(").unwrap();
    assert!(setup.contains("const $imageAssets="));
    assert!(lookup.starts_with("s)") && lookup.contains("$imageAssets[k]"));

    // 4. Root `state ... persist` hydrates and saves fail-closed via localStorage (verified in Bun).
    let persist_app = tmp.path().join("persist-app");
    let persist_out = tmp.path().join("persist-dist");
    write(
        &persist_app,
        "app.json",
        r#"{"name":"Prefs","lang":"en","app":{"id":"dev.exact.prefs","name":"Prefs"}}"#,
    );
    write(
        &persist_app,
        "app.contract",
        r#"component App:
  state darkMode = false persist
  state tags: string[] = [] persist
  action toggle:
    let next = !darkMode
    darkMode = next
    tags = next ? ["night"] : []
  view:
    column:
      text (darkMode ? "Dark" : "Light")
      button("Toggle", press=toggle)
"#,
    );
    let env = build(&Build {
        app: persist_app,
        out: persist_out.clone(),
        development: false,
        fragment: None,
    });
    assert_eq!(env.exit_code, 0, "persist build failed: {:?}", env.findings);
    let persist_html = fs::read_to_string(persist_out.join("index.html")).unwrap();
    assert!(
        persist_html.contains("exact:persist:v1:")
            && persist_html.contains("persistHydrate(")
            && persist_html.contains("persistSave()"),
        "persisted state app must emit localStorage hydrate/save runtime: {persist_html}"
    );
    // Extract inline persist runtime helpers and verify fail-closed hydration in Bun.
    let start = persist_html.find("const PERSIST_PRE=").unwrap();
    let end = persist_html[start..].find("let s0=").unwrap() + start;
    let helper_js = &persist_html[start..end];
    let bun_check = format!(
        r#"const store = new Map();
globalThis.localStorage = {{
  getItem: k => store.has(k) ? store.get(k) : null,
  setItem: (k, v) => store.set(k, String(v)),
}};
let s0 = false, s1 = [];
const read = () => [s0, s1];
{helper_js}
if (persistHydrate(0, false) !== false) throw Error('default false');
persistHydrate(1, []);
persistSave();
if (store.size) throw Error('untouched defaults written');
s0 = true; s1 = ['night']; persistSave();
if (persistHydrate(0, false) !== true) throw Error('hydrated true');
if (JSON.stringify(persistHydrate(1, [])) !== '["night"]') throw Error('hydrated list');
store.set(PERSIST_PRE + 'tags', '["peer"]');
s1 = ['night'];
s0 = false;
const write = localStorage.setItem;
localStorage.setItem = () => {{ throw Error('quota'); }};
persistSave();
localStorage.setItem = write;
persistSave();
if (store.get(PERSIST_PRE + 'darkMode') !== 'false') throw Error('failed write not retried');
if (store.get(PERSIST_PRE + 'tags') !== '["peer"]') throw Error('unchanged list overwrote peer');
// Corrupt / wrong-type values must fail closed to defaults:
store.set(PERSIST_PRE + 'darkMode', '"not-a-bool"');
store.set(PERSIST_PRE + 'tags', '[123]');
if (persistHydrate(0, false) !== false) throw Error('type mismatch bool must fall back');
if (JSON.stringify(persistHydrate(1, [])) !== '[]') throw Error('type mismatch list must fall back');
store.set(PERSIST_PRE + 'darkMode', '{{bad-json');
if (persistHydrate(0, false) !== false) throw Error('corrupt json must fall back');
"#
    );
    let run = std::process::Command::new("bun")
        .args(["-e", &bun_check])
        .output()
        .expect("run bun persist check");
    assert!(
        run.status.success(),
        "bun persist check failed:\nstdout: {}\nstderr: {}",
        String::from_utf8_lossy(&run.stdout),
        String::from_utf8_lossy(&run.stderr)
    );
}
