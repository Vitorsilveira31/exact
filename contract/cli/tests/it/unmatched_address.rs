//! What an app draws for an address that no route matches (LLP 1116.009 D2).
use crate::exact_runner::{DataError, DataSource, Kernel, Runner, Value};

struct Nothing;
impl DataSource for Nothing {
    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(source.into()))
    }
}

const TITLE: &str = "not-found-title";

/// The app, whose routes end with `line` and whose view holds `pages`, opened at `/nowhere`.
fn opened(line: &str, pages: &str) -> Runner<Nothing> {
    let source = format!(
        "routes nav:
  home \"/\" Home
  other \"/other\" Other
  {line}

component App:
  derive away = top(nav).url != \"/\"
  view:
    main navigationKey=`${{top(nav).id}}` width=\"100%\" height=\"100%\":
{pages}

component Home:
  view:
    column:
      text \"Home\"

component Other:
  view:
    column:
      text \"Other\"

component Mine:
  view:
    column:
      text \"Mine\" testId=\"mine\"
"
    );
    let plan = contract::compile(&source).unwrap_or_else(|e| panic!("{e}\n{source}"));
    let kernel = Kernel::with_monospace();
    Runner::boot(plan, Nothing, kernel, Default::default(), "/nowhere").unwrap()
}

const LOOP: &str = "      for e in stack(nav) key=e.id:
        if e.name == \"home\":
          column navigationKey=`${e.id}`:
            text \"Home\"
        elif e.name == \"other\" && away:
          column navigationKey=`${e.id}`:
            text \"Other\"";

#[test]
fn a_notfound_line_without_a_screen_draws_the_compilers() {
    for line in ["notfound render=build", "notfound"] {
        for pages in ["      outlet", LOOP] {
            let app = opened(line, pages);
            assert_eq!(
                app.kernel().find_by_test_id(TITLE).len(),
                1,
                "{line}\n{pages}"
            );
        }
    }
}

#[test]
fn an_app_that_draws_its_own_screen_keeps_it() {
    let mine = "notfound render=build Mine";
    let rest = format!(
        "{LOOP}\n        else:\n          column navigationKey=`${{e.id}}`:\n            Mine()"
    );
    let beside = "      if top(nav).name == \"notfound\":\n        Mine()\n      outlet";
    for (line, pages) in [
        (mine, "      outlet"),
        ("notfound", &rest),
        ("notfound", beside),
    ] {
        let app = opened(line, pages);
        assert_eq!(
            app.kernel().find_by_test_id("mine").len(),
            1,
            "{line}\n{pages}"
        );
        assert!(
            app.kernel().find_by_test_id(TITLE).is_empty(),
            "{line}\n{pages}"
        );
    }
}
