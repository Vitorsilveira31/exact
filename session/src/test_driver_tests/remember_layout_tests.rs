use super::*;

const TWO_ROUTES: &str = r#"routes nav:
  first "/":
    second "/next"
component App:
  action show:
    nav = push(nav, "/next")
  view:
    main navigationKey=`${top(nav).id}` width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` position="absolute" inset=0:
          if e.name == "first":
            column position="absolute" top=47 left=8 right=8 height=44 aria-hidden=true pointer-events="none" testId="guide"
            button "Show" press=show margin-top=100 testId="show"
          else:
            row position="absolute" top=TOP left=8 right=8 height=36 testId="toolbar"
"#;

fn run_with_toolbar_at(top: &str, test: &str) -> Vec<String> {
    let out = run_fixture(&TWO_ROUTES.replace("TOP", top), test);
    let rows = failures(&out);
    rows.into_iter().flat_map(|(_, why)| why).collect()
}

#[test]
fn a_remembered_box_is_compared_after_navigation_covers_it() {
    let test = r#"test "the next screen keeps the guide":
  remember layout "guide" as safe
  tap "show"
  expect layout "toolbar" right <= layout safe right
  expect layout "toolbar" top == layout safe top
  expect layout "toolbar" bottom == layout safe bottom - 8 within 0.5
  expect layout safe centerY == layout "toolbar" centerY + 4
  expect layout safe height == 44
"#;
    assert_eq!(run_with_toolbar_at("47", test), [""; 0]);
    assert_eq!(
        run_with_toolbar_at("57", test),
        [
            "expected the gap from the remembered `safe` top to \"toolbar\" top == 0 within 0 points, measured 10",
            "expected the gap from the remembered `safe` bottom to \"toolbar\" bottom == -8 within 0.5 points, measured 2",
            "expected the gap from \"toolbar\" centerY to the remembered `safe` centerY == 4 within 0 points, measured -6",
        ]
    );
    let live = test.replace("layout safe", "layout \"guide\"");
    let covered = run_with_toolbar_at("47", &live);
    assert_eq!(covered, ["\"guide\" is covered by another route"; 5]);
}

#[test]
fn a_remembered_box_keeps_its_numbers_through_resize_and_reload() {
    let test = r#"test "two sizes":
  size 390x844
  remember layout "guide" as narrow
  resize 600x844
  remember layout "guide" as wide
  reload
  expect layout narrow width == 374
  expect layout wide right == layout narrow right + 210
  expect layout "guide" width == layout wide width
"#;
    assert_eq!(run_with_toolbar_at("47", test), [""; 0]);
    let live = test.replace("layout narrow", "layout \"guide\"");
    assert_eq!(
        run_with_toolbar_at("47", &live),
        [
            "expected \"guide\" width == 374 within 0 points, measured 584",
            "expected the gap from \"guide\" right to the remembered `wide` right == 210 within 0 points, measured 0",
        ]
    );
    let baseline = test.replace("narrow width", "narrow baseline");
    assert_eq!(
        run_with_toolbar_at("47", &baseline),
        ["the remembered `narrow`: \"guide\" has no reported text baseline"]
    );
}

#[test]
fn a_box_that_is_not_laid_out_fails_where_it_is_remembered() {
    let test = r#"test "too early":
  remember layout "toolbar" as bar
  expect layout bar top == 47
test "too late":
  tap "show"
  remember layout "guide" as safe
  expect layout safe top == 47
"#;
    let out = run_fixture(&TWO_ROUTES.replace("TOP", "47"), test);
    let lines = out.findings.iter().map(|f| f.range.as_ref().unwrap().line);
    assert_eq!(lines.collect::<Vec<_>>(), [2, 6], "{:?}", out.findings);
}

#[test]
fn a_check_of_remembered_boxes_takes_no_reading() {
    let source = r#"test "shape":
  remember layout "guide" as safe
  expect layout safe right == layout safe left
"#;
    let file = contract_syntax::parse(source).unwrap();
    let mut layouts = super::layout::Layouts::<String>::default();
    let mut readings = Vec::new();
    for step in &file.tests[0].steps {
        let mut count = 0;
        let failed = layouts.run(step, |measures| {
            count += 1;
            Ok(Ok(vec![8.; measures.len()]))
        });
        assert_eq!(failed, Ok(None));
        readings.push(count);
    }
    assert_eq!(readings, [2, 0]);
}
