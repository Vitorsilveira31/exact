//! `send outcome = share(…)`, whose mutation takes how the share ended (LLP 1069.003).
use std::path::Path;

const APP: &str = r##"component App:
  mutation outcome as shape string
  action send:
    send outcome = share(url="https://example.com/word", text="Word")
  view:
    column:
      button "Share" id="card" press=send
      text outcome ?? "none"
"##;
const SHARE: &str = r#"share(url="https://example.com/word", text="Word")"#;

fn sources(plan: &exact_plan::Plan) -> Vec<(&str, usize)> {
    let rows = plan.sources.iter();
    rows.map(|s| (plan.str(s.name), s.params.len as usize))
        .collect()
}

#[test]
fn a_share_that_a_mutation_sends_has_the_checks_of_the_statement() {
    let plan = contract::compile(APP).unwrap();
    assert_eq!(sources(&plan), [(exact_plan::SHARE_SEND, 5)]);
    for (call, id) in [
        (
            r#"share(link="https://example.com")"#,
            "type-share-argument",
        ),
        (r#"share(title="Word")"#, "type-share-argument"),
        (r#"share(url="a", url="b")"#, "type-share-argument"),
        ("share(url=7)", "type-share-argument"),
        (r##"share(files=["#other"])"##, "lower-share-picture"),
    ] {
        let errors = contract::compile(&APP.replace(SHARE, call)).unwrap_err();
        assert_eq!(errors.id, id, "{call}: {errors:?}");
        let statement = APP
            .replace(SHARE, call)
            .replace("send outcome = share", "share");
        let errors = contract::compile(&statement).unwrap_err();
        assert_eq!(errors.id, id, "{call}: {errors:?}");
    }
}

/// Every entry point for a source text reads the built-in calls as a file's loader does.
#[test]
fn each_source_text_compiler_names_the_built_in_calls() {
    type Compile = fn(&str) -> Result<exact_plan::Plan, contract::CompileError>;
    let compilers: [(&str, Compile); 4] = [
        ("tier", |src| {
            contract::compile_at_tier(src, contract::ComponentTier::Defs)
        }),
        ("inline", contract::compile_inline),
        ("warned", |src| contract::compile_warned(src).0),
        ("terminal", contract::compile_terminal),
    ];
    let app = APP.replace(SHARE, r#"share(url="https://example.com/word")"#);
    for (name, compile) in compilers {
        let plan = compile(&app).unwrap_or_else(|e| panic!("{name}: {e:?}"));
        assert_eq!(sources(&plan), [(exact_plan::SHARE_SEND, 5)], "{name}");
        let error = compile(&app.replace("url=", "link=")).unwrap_err();
        assert_eq!(error.id, "type-share-argument", "{name}: {error:?}");
        let placed = "component App:\n  resource placed = placedWidgets(\"word\") as shape string\n  view:\n    text \"Word\"\n";
        let error = compile(placed).unwrap_err();
        assert_eq!(error.id, "placed-widgets", "{name}: {error:?}");
    }
}

/// An app can have a function named `share`, which takes its arguments in order.
#[test]
fn an_app_keeps_its_own_share() {
    let own = APP.replace(SHARE, r#"share("https://example.com/word")"#);
    let plan = contract::compile(&own).unwrap();
    assert_eq!(sources(&plan), [("share", 1)]);
}

#[test]
fn a_host_that_cannot_say_how_a_share_ended_refuses_the_send() {
    let path = Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, APP).unwrap();
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, APP);
    for host in ["ios", "macos", "web"] {
        session
            .check_target(path, Some(host), &mut Default::default())
            .unwrap();
        for sites in [Some(&map), None] {
            contract::check_plan_target(&plan, host, sites, path).unwrap();
        }
    }
    for (host, instead) in [
        ("android", "without `send`"),
        ("linux", "`copyText`"),
        ("windows", "`copyText`"),
    ] {
        let checked = session.check_target(path, Some(host), &mut Default::default());
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        let checked = checked.err().unwrap();
        let [error] = &checked[..] else {
            panic!("{host}: {checked:?}");
        };
        assert_eq!(error.id, "share-outcome-target");
        assert_eq!(error.span.line, 4);
        for word in [&format!("`{host}`"), "iOS, macOS and the web", instead] {
            assert!(error.message.contains(word), "{error}");
        }
        for errors in [built, saved] {
            assert_eq!(errors.unwrap_err()[0].message, error.message);
        }
    }
    let file = APP.replace(SHARE, r#"share(files=["app:/word.png"])"#);
    let (sent, sites) = contract::compile_path_source_mapped(path, &file).unwrap();
    for host in ["ios", "macos"] {
        let errors = contract::check_plan_target(&sent, host, Some(&sites), path).unwrap_err();
        assert_eq!(errors[0].id, "share-file-target");
    }
    let statement = APP.replace("send outcome = share", "share");
    let (plan, map) = contract::compile_path_source_mapped(path, &statement).unwrap();
    for host in ["ios", "macos", "android"] {
        contract::check_plan_target(&plan, host, Some(&map), path).unwrap();
    }
}

/// An app's own `share` takes the place of the built-in one in every file, and a send of the
/// built-in one says which declaration does so.
#[test]
fn a_send_beside_an_own_share_names_the_file_that_declares_it() {
    let app = crate::diagnostics::App::new("share-own");
    app.write(
        "app.json",
        r#"{"app":{"id":"com.example.share","name":"Share"},"packages":["local/post"]}"#,
    );
    let module = "module:\n  async share(url: string) -> string\n";
    app.write("modules/post/module.contract", module);
    app.write(
        "card.contract",
        &APP.replace("component App", "component Card"),
    );
    let compiled = |head: &str, call: &str| {
        let source = format!(
            "{head}component App:\n  mutation posted as shape string\n  action post:\n    send posted = {call}\n  view:\n    column:\n      Card()\n      button \"Post\" press=post\n"
        );
        let path = app.write("app.contract", &source);
        contract::compile_path(&path)
    };
    let card = "use Card from \"./card.contract\"\n";
    let source = format!(
        "{card}source share(url: string) -> string:\n  url \"https://api.example.com/{{url}}\"\n"
    );
    let used = format!("use share as send from \"local/post\"\n{card}");
    for (head, call, id, named) in [
        (
            source,
            "share(\"a\")",
            "type-named-argument",
            "`source share` in `app.contract`",
        ),
        (
            used,
            "send(url=\"a\")",
            "contract-use-missing",
            "rename the operation in `modules/post/module.contract`",
        ),
    ] {
        let error = compiled(&head, call).unwrap_err();
        assert_eq!(error.id, id, "{error}");
        assert!(error.file.as_ref().unwrap().ends_with("card.contract"));
        assert_eq!(error.span.line, 4, "{error}");
        for part in [named, "built-in `share`"] {
            assert!(error.message.contains(part), "missing {part:?}: {error}");
        }
    }
    let renamed = module.replace("share", "send");
    app.write("modules/post/module.contract", &renamed);
    let head = format!("use send from \"local/post\"\n{card}");
    let plan = compiled(&head, "send(url=\"a\")").unwrap();
    assert!(sources(&plan).contains(&(exact_plan::SHARE_SEND, 5)));
}

#[test]
fn copy_image_names_one_element_on_apple() {
    let path = std::path::Path::new("app.contract");
    let source = r##"component App:
  action copy:
    copyImage("#chart")
  view:
    button "Copy" id="chart" press=copy
"##;
    let (plan, map) = contract::compile_path_source_mapped(path, source).unwrap();
    for host in ["ios", "macos", "web", "android", "windows", "linux"] {
        for sites in [Some(&map), None] {
            let result = contract::check_plan_target(&plan, host, sites, path);
            if matches!(host, "ios" | "macos") {
                result.unwrap();
            } else {
                let errors = result.unwrap_err();
                let error = &errors[0];
                assert!(
                    error.message.contains("copyImage") && error.message.contains("copyText"),
                    "{error}"
                );
                if sites.is_some() {
                    assert_eq!(error.span.line, 3);
                }
            }
        }
    }
    for arg in ["", "1", r#""chart""#, r##""#""##, r##""#other""##] {
        let error = contract::compile(&source.replace(r##""#chart""##, arg)).unwrap_err();
        assert!(error.message.contains("copyImage"), "{error}");
    }
}

const PREVIEW: &str = r##"type Page = { platform: string }
component App:
  resource page = exactPage() as shape Page
  action send:
    share(files=["#report"], preview="#chart")
  view:
    column id="report":
      column id="chart":
        button "Share" press=send
"##;

#[test]
fn a_share_names_one_element_for_its_preview() {
    contract::compile(PREVIEW).unwrap();
    for (preview, id) in [
        (r##""#other""##, "lower-share-picture"),
        (r##""#""##, "type-share-argument"),
        (r#""chart""#, "type-share-argument"),
        (r#""app:/chart.png""#, "type-share-argument"),
        (r##"["#chart"]"##, "type-share-argument"),
    ] {
        let source = PREVIEW.replace(r##"preview="#chart""##, &format!("preview={preview}"));
        let error = contract::compile(&source).unwrap_err();
        assert_eq!(error.id, id, "{preview}: {error}");
        assert!(error.message.contains("preview="), "{error}");
        assert_eq!(error.span.line, 5);
    }
    let alone = PREVIEW.replace(r##"files=["#report"], "##, "");
    assert_eq!(
        contract::compile(&alone).unwrap_err().id,
        "type-share-argument"
    );
    let sent = APP.replace(SHARE, r##"share(text="Word", preview="#card")"##);
    let error = contract::compile(&sent).unwrap_err();
    assert_eq!(error.id, "type-share-argument");
    assert!(error.message.contains("without `send`"), "{error}");
}

#[test]
fn a_host_that_picks_its_own_preview_refuses_another_where_it_can_run() {
    let path = Path::new("app.contract");
    let refused = |source: &str, host: &str| {
        let (plan, map) = contract::compile_path_source_mapped(path, source).unwrap();
        let built = contract::check_plan_target(&plan, host, Some(&map), path).err();
        let mut session = contract::CompileSession::new();
        session.set_contract_overlay(path, source);
        let checked = session.check_target(path, Some(host), &mut Default::default());
        assert_eq!(checked.err(), built, "{host}");
        built.unwrap_or_default()
    };
    let text = PREVIEW.replace(r##"files=["#report"]"##, r#"text="Week""#);
    let guarded = |test: &str| text.replace("    share(", &format!("    if {test}:\n      share("));
    for host in ["ios", "macos"] {
        assert!(refused(PREVIEW, host).is_empty() && refused(&text, host).is_empty());
    }
    for host in ["android", "web"] {
        let errors = refused(&text, host);
        let [error] = &errors[..] else {
            panic!("{host}: {errors:?}");
        };
        assert_eq!(
            (error.id.as_ref(), error.span.line),
            ("share-preview-target", 5)
        );
        for word in [host, "Remove `preview=`", "`platform`"] {
            assert!(error.message.contains(word), "{error}");
        }
        assert!(refused(&guarded(r#"page.platform == "ios""#), host).is_empty());
        let runs = format!("page.platform == \"{host}\"");
        assert_eq!(refused(&guarded(&runs), host).len(), 1, "{host}");
    }
}
