//! `langOf(id)`: the nearest `lang` on or around an element, else the page's language.
use super::*;

struct App {
    engine: CoreEngine,
    scene: Snapshot,
}

impl App {
    fn open(plan: &Plan) -> Self {
        let inputs = host(sample_at(402., 874.).viewport());
        let mut engine = CoreEngine::new(plan, 1, inputs).unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        Self { engine, scene }
    }

    fn press(&mut self, id: &str) -> String {
        let node = node_id(&mut self.engine, id);
        self.engine.post(exact_engine_api::Event::Press { node });
        assert_eq!(self.engine.run(), Verdict::Accepted, "{id}");
        sync_snapshot(&mut self.engine, &mut self.scene);
        self.text("seen")
    }

    fn check_field(&mut self, button: &str, target: &str, expected: &str) {
        let field = node_id(&mut self.engine, target);
        let seen = self.press(button);
        let h = self.scene.header;
        let shown = Acknowledgement::new(h.session, h.revision, h.generation);
        let commands = self.engine.take_acknowledged_host_commands(shown);
        assert_eq!(
            (seen, commands),
            (
                expected.into(),
                vec![exact_core_engine::HostCommand::Focus(field)]
            )
        );
    }

    fn text(&mut self, id: &str) -> String {
        let node = node_id(&mut self.engine, id);
        match self.engine.sync(Question::Text { node }) {
            Ok(Answered::Texts(texts)) => texts.join(""),
            other => panic!("{id}: {other:?}"),
        }
    }
}

#[test]
fn an_action_reads_the_nearest_lang_as_it_was_last_laid_out() {
    let source = include_str!("../../../../apps/web-fixture/expr/languages.contract");
    let mut app = App::open(&compile(source));
    let asked = [
        "quote", "deep", "own", "title", "hidden", "missing", "still",
    ];
    let answers = asked.map(|id| app.press(&format!("ask-{id}")));
    assert_eq!(answers, ["JA-jp", "fr", "de", "en", "es", "en", "it"]);
    app.press("clear");
    assert_eq!(app.press("ask-quote"), "");
    assert_eq!(app.press("ask-deep"), "fr");
    // A closed dialog holds its text.
    assert_eq!(app.press("ask-noted"), "es");
    app.press("open");
    assert_eq!(app.press("ask-noted"), "es");
}

#[test]
fn the_page_answers_with_the_table_on_show_or_the_declared_language() {
    let source = r#"component App:
  state seen = ""
  action look:
    seen = langOf("title")
  action german:
    setLocale("de")
  view:
    column:
      text "Title" id="title"
      button "Look" press=look testId="look"
      button "German" press=german testId="german"
      text seen testId="seen"
      column lang="fr":
        Place()

component Place:
  state seen = ""
  derive own = localId("own")
  action look:
    seen = langOf(own)
  view:
    column id=own:
      button "Look" press=look testId="place"
      text seen testId="place-seen"
"#;
    let app = |tables: &[&str], members: &str| {
        let dir = tempfile::tempdir().unwrap();
        for tag in tables {
            std::fs::create_dir_all(dir.path().join("strings")).unwrap();
            std::fs::write(dir.path().join(format!("strings/{tag}.json")), "{}").unwrap();
        }
        let manifest = format!(r#"{{"app":{{"id":"dev.test.language","name":"L"}}{members}}}"#);
        std::fs::write(dir.path().join("app.json"), manifest).unwrap();
        let path = dir.path().join("app.contract");
        // An app without a second table has no language to choose.
        let source = match tables {
            [_, _, ..] => source.into(),
            _ => source.replace("setLocale(\"de\")", "seen = \"\""),
        };
        std::fs::write(&path, source).unwrap();
        App::open(&contract::compile_path(&path).unwrap_or_else(|e| panic!("{e:?}")))
    };
    for (tables, members, base, german) in [
        (&[][..], "", "en", "en"),
        (&[], r#","lang":"fr""#, "fr", "fr"),
        (&["de"], r#","strings":{"base":"de"}"#, "de", "de"),
        (&["en", "de"], "", "en", "de"),
        (&["en", "de"], r#","lang":"en-GB""#, "en-GB", "de"),
    ] {
        let mut app = app(tables, members);
        assert_eq!(app.press("look"), base, "{tables:?} {members}");
        app.press("german");
        assert_eq!(app.press("look"), german, "{tables:?} {members}");
        app.press("place");
        assert_eq!(app.text("place-seen"), "fr");
    }
}

#[test]
fn a_keyed_action_reads_and_focuses_its_own_field() {
    let plan = compile(
        r#"component App:
  state rows = ["de", "fr", "es"]
  state seen = ""
  action look:
    seen = `${langOf("field")} ${frame("field").width} ${measure("field").height} ${langOf("outside")}`
    focus("field")
  action move:
    rows = ["es", "de", "fr"]
  view:
    column:
      for tag in rows key=tag:
        column lang=tag:
          input id="field" testId=`field-${tag}` aria-label=tag width=(tag == "fr" ? 120 : tag == "de" ? 100 : 140) height=(tag == "fr" ? 50 : tag == "de" ? 40 : 60)
          button "Look" press=look testId=`look-${tag}`
      button "Move" press=move testId="move"
      text seen id="outside" lang="it" testId="seen"
"#,
    );
    let mut app = App::open(&plan);
    for (tag, expected) in [("fr", "fr 120 50 it"), ("de", "de 100 40 it")] {
        if tag == "de" {
            app.press("move");
        }
        app.check_field(&format!("look-{tag}"), &format!("field-{tag}"), expected);
    }
}

#[test]
fn a_keyed_action_can_reach_another_row_and_a_nested_list() {
    for (id, target, expected) in [
        ("other", "other", "de 90 30"),
        ("child", "child-fr", "fr 110 40"),
        ("shared", "open", "it 130 50"),
    ] {
        let source = r#"component App:
  state seen = ""
  action look:
    seen = `${langOf("TARGET")} ${frame("TARGET").width} ${measure("TARGET").height}`
    focus("TARGET")
  view:
    column:
      for tag in ["de", "fr"] key=tag:
        column lang=tag:
          if tag == "de":
            input id="other" testId="other" aria-label="Other" width=90 height=30
          for part in ["a"] key=part:
            input id="child" testId=`child-${tag}` aria-label="Child" width=110 height=40
          input id="shared" inert=true aria-label="Covered" width=80 height=20
          button "Look" press=look testId=`look-${tag}`
      input id="shared" lang="it" testId="open" aria-label="Open" width=130 height=50
      text seen testId="seen"
"#;
        let mut app = App::open(&compile(&source.replace("TARGET", id)));
        app.check_field("look-fr", target, expected);
    }
}

#[test]
fn a_keyed_action_prefers_the_open_page_to_a_covered_match() {
    let plan = compile(
        r#"routes nav:
  home "/" Home:
    detail "/detail" Detail

component App:
  view:
    main:
      outlet

component Home:
  action open:
    nav = push(nav, "/detail")
  view:
    column:
      input id="field" lang="de" aria-label="Covered" width=70 height=30
      button "Open" press=open testId="open"

component Detail:
  state seen = ""
  action look:
    seen = `${langOf("field")} ${frame("field").width} ${measure("field").height}`
    focus("field")
  view:
    column:
      input id="field" lang="fr" aria-label="Open" testId="field" width=140 height=60
      for tag in ["a"] key=tag:
        button "Look" press=look testId="look"
      text seen testId="seen"
"#,
    );
    let mut app = App::open(&plan);
    app.press("open");
    app.check_field("look", "field", "fr 140 60");
}
