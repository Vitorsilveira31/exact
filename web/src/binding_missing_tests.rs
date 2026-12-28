use super::*;
use crate::regressions_tests::fixture;

const APP: &str = r#"routes nav:
  home "/" Home
component App:
  state pick: string? = none
  state count = 0
  action add:
    count = count + 1
  view:
    column:
      button "Add" press=add
      text `${count}`
VIEW
      main navigationKey=`${top(nav).id}`:
        outlet
component Home:
  view:
    text "Home"
"#;

#[test]
fn an_arm_that_never_shows_can_read_a_state_that_nothing_writes() {
    for view in [
        "      if false:\n        match pick:\n          case some(name):\n            text name\n          case none:\n            text \"None\"",
        "      if false:\n        if pick == none:\n          text \"None\"",
        "      if true:\n        text \"Shown\"\n      else:\n        if pick == none:\n          text `${pick ?? \"None\"}`",
    ] {
        for development in [false, true] {
            let (_temp, mut request) = fixture(&APP.replace("VIEW", view));
            request.development = development;
            let site = crate::prepare(&request).unwrap_or_else(|e| panic!("{view}: {e:?}"));
            assert!(site.files.contains_key("index.html"), "{view}");
        }
    }
}

#[test]
fn seeded_missing_dependency_names_its_reader() {
    for (view, reader) in [
        ("      if pick == none:\n        text \"None\"", "if pick == none"),
        (
            "      match pick:\n        case some(name):\n          text name\n        case none:\n          text \"None\"",
            "match pick",
        ),
        (
            "      text (pick ?? \"None\")",
            "text (pick ?? \"None\")",
        ),
        (
            "      column aria-label=(pick ?? \"None\")",
            "aria-label",
        ),
    ] {
        let source = APP
            .replace("VIEW", view)
            .replace("count = count + 1", "pick = some(\"A\")");
        let (_temp, request) = fixture(&source);
        let entry = request.app.join("app.contract");
        let (compiled, map) =
            contract::compile_path_mapped_with_omissions(&entry, true).unwrap();
        let runner = crate::projection::boot(compiled, "/").unwrap();
        let plan = Plan::new(runner.plan());
        let slot = plan.slots.iter().position(|row| plan.str(row.name) == "pick");
        let mut published = crate::active::reached(&plan).slots.clone();
        published.retain(|&id| Some(id as usize) != slot);
        let seeded = Plan::new(runner.plan());
        let reached = crate::active::Reached {
            slots: published,
            ..Default::default()
        };
        // The routes of the page share this list.
        assert!(seeded.facts.view.reached.set(reached.into()).is_ok());
        let mut census = crate::census::Census::default();
        census.development = true;
        let page = crate::projection::project_plan(
            seeded,
            &runner,
            Some((&map, &request.app)),
            &[],
            &mut census,
            (true, false),
        );
        let found = census.diagnostics(&plan, &map, &request.app);
        let missing = "reads the state `pick`, which is missing from the page's dependencies";
        let d = found
            .iter()
            .find(|d| d.message.contains(missing))
            .unwrap_or_else(|| panic!("{view}: {:?} {found:?}", page.err()));
        let at = d.range.as_ref().unwrap_or_else(|| panic!("{view}: {d:?}"));
        assert_eq!(&source[at.start..at.end], reader, "{d:?}");
        assert_eq!(at.line, 12, "{d:?}");
        let place = format!("`{reader}` at {}:{}:{} ", at.file, at.line, at.column);
        assert!(d.message.starts_with(&place), "{d:?}");
    }
}
