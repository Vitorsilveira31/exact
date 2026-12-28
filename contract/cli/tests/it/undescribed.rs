//! An image without a text alternative and a dialog without a name, found by one rule for every
//! target (LLP 1172.024 V11).

use contract::CompileError;

const FORMS: &str = r#"component App:
  state name = ""
  action rename:
    name = "Harbour"
  view:
    column:
      image "/bare.png"
      image "symbol:add"
      image "/blank.png" alt=" "
      image "/shown.png" alt="" role="img"
      image "/focus.png" alt="" tabindex=0
      image "/exposed.png" alt="" aria-hidden=false
      image "/unlabelled.png" aria-labelledby=""
      dialog id="untitled":
        h2 "Settings"
      row role="alertdialog" popover="auto":
        text "Save?"
      row role=(name == "" ? "button" : "group") aria-label="Pick":
        image "/switched.png"
      button aria-label="Add":
        image "/focusable.png" tabindex=-1
        image "symbol:add" title="Add"
        image "/uncaptioned.png" aria-labelledby=""
      image "/named.png" alt="A harbour"
      image "/label.png" aria-label="A harbour"
      image "/decoration.png" alt=""
      image "/bound.png" alt=name
      image "/hidden.png" aria-hidden=true
      text "A harbour" id="caption"
      image "/captioned.png" aria-labelledby="caption"
      column aria-hidden=true:
        row:
          image "/boxed.png"
      button aria-label="Rename" press=rename:
        row:
          image "/covered.png"
      row role=(name == "" ? "button" : "link") aria-label="Pick":
        image "/widget.png"
      dialog id="labelled" aria-label="Edit"
      dialog id="headed" aria-labelledby="heading":
        h2 "Edit" id="heading"
      dialog id="titled" title="Edit"
      dialog id="alert" role="alertdialog":
        text "Remove the harbour?"
        button "Cancel" commandfor="alert" command="close"
"#;

/// What a build for `target` finds, and whether that refuses the app.
fn found(source: &str, target: Option<&str>) -> (bool, Vec<CompileError>) {
    // Tests run on threads of one process.
    let thread = std::thread::current().id();
    let name = format!("exact-undescribed-{}-{thread:?}", std::process::id());
    let dir = std::env::temp_dir().join(name);
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("app.contract");
    std::fs::write(&path, source).unwrap();
    let profile = contract_lower::Profile::Web;
    let Ok(advised) = contract::compile_path_for_build(&path, profile, target) else {
        panic!("the app loads for {target:?}");
    };
    let (compiled, mut found) = advised.compiled;
    std::fs::remove_dir_all(dir).unwrap();
    let refused = compiled.is_err();
    found.extend(compiled.err().unwrap_or_default());
    found.retain(|e| contract_lower::undescribed(&e.id).is_some());
    found.sort_by_key(|e| e.span);
    (refused, found)
}

#[test]
fn every_target_refuses_the_same_images_and_dialogs() {
    let (_, expected) = found(FORMS, None);
    let lines: Vec<_> = expected.iter().map(|e| e.span.line).collect();
    assert_eq!(
        lines,
        [7, 8, 9, 10, 11, 12, 13, 14, 16, 19, 21, 22, 23],
        "{expected:?}"
    );
    // A phone's build compiles its watch companion, so the watch is no target of its own.
    let builds = exact_plan::page::PLATFORMS.into_iter();
    for target in builds.filter(|target| *target != "watchos") {
        let (refused, found) = found(FORMS, Some(target));
        assert!(refused, "{target}: {found:?}");
        assert!(found.iter().all(|e| !e.is_warning()), "{target}");
        let said = |all: &[CompileError]| -> Vec<_> {
            let each = all.iter();
            each.map(|e| (e.id.clone(), e.span, e.message.clone()))
                .collect()
        };
        assert_eq!(said(&found), said(&expected), "{target}");
    }
}

#[test]
fn an_image_is_found_once_with_the_calls_that_show_it_unnamed() {
    let source = r#"component App:
  view:
    column:
      Photo(source="/a.png")
      button aria-label="Open":
        Photo(source="/b.png")
      column aria-hidden=true:
        Photo(source="/c.png")
      Card()
component Card:
  view:
    row:
      Photo(source="/d.png")
component Photo:
  props:
    source: string
  view:
    image source
"#;
    let (_, found) = found(source, Some("ios"));
    let [image] = found.as_slice() else {
        panic!("{found:?}")
    };
    assert_eq!(image.span.line, 18);
    let calls: Vec<_> = image.related.iter().map(|r| r.span.line).collect();
    assert_eq!(calls, [4, 9, 13], "{image}");
    assert!(image
        .related
        .iter()
        .all(|r| r.note == "This call includes the image"));
}

/// A component that the type pass leaves unexpanded has its calls beside its body.
#[test]
fn a_shared_component_takes_what_its_calls_put_around_it() {
    let mut source = String::from("component App:\n  view:\n    column:\n");
    for _ in 0..12 {
        source += "      Pair(source=\"/a.png\")\n";
    }
    source += r#"component Pair(source: string):
  view:
    column:
      Photo(source=source)
      Photo(source=source)
component Photo(source: string):
  view:
    column:
      button:
        text "Open"
        image source
      image source
"#;
    let (_, found) = found(&source, Some("linux"));
    let [image] = found.as_slice() else {
        panic!("{found:?}")
    };
    assert_eq!(image.span.line, 27, "{image}");
    let calls: Vec<_> = image.related.iter().map(|r| r.span.line).collect();
    let expected: Vec<_> = (4..=15).chain([19, 20]).collect();
    assert_eq!(calls, expected);
}

/// UIKit, AppKit, Android, Linux and Windows show the first text of an alert as its title. The
/// page refers only to a title that lowering marks, which is a literal.
#[test]
fn only_the_web_refuses_an_alert_whose_title_it_cannot_refer_to() {
    let source = r#"component App:
  state item = "Harbour"
  view:
    dialog id="alert" role="alertdialog":
      text `Remove ${item}?`
      button "Cancel" commandfor="alert" command="close"
"#;
    assert_eq!(found(source, Some("ios")).1, []);
    let (refused, found) = found(source, Some("web"));
    assert!(refused);
    assert_eq!(found[0].id, "lower-dialog-unnamed");
}

/// The calls of a shared component can each pass another alternative. Only white space is refused:
/// an empty one marks decoration.
#[test]
fn a_blank_alternative_is_found_at_the_call_that_passes_it() {
    for calls in [1, 3, 12] {
        for blank in [0, calls - 1] {
            let mut source = String::from("component App:\n  view:\n    column:\n");
            for i in 0..calls {
                let label = match i {
                    i if i == blank => " ",
                    i if i % 2 == 0 => "",
                    _ => "A harbour",
                };
                source += &format!("      Photo(label=\"{label}\")\n");
            }
            source += "component Photo(label: string):\n  derive alternative = label\n  view:\n    column:\n      image \"/a.png\" alt=alternative\n";
            let (_, found) = found(&source, Some("ios"));
            let [image] = found.as_slice() else {
                panic!("{calls} calls, {blank}: {found:?}")
            };
            assert!(image.message.contains("only whitespace"), "{image}");
            let at: Vec<_> = image.related.iter().map(|r| r.span.line).collect();
            assert_eq!(at, [4 + blank as u32], "{calls} calls: {image}");
        }
    }
}

/// One image can be wrong in one way for one call and in another way for the next.
#[test]
fn each_call_is_refused_for_the_alternative_that_it_passes() {
    for calls in [2, 12] {
        for first in ["", " "] {
            let second = if first.is_empty() { " " } else { "" };
            let labels = [first, second];
            let mut source = String::from("component App:\n  view:\n    column:\n");
            for i in 0..calls {
                let label = labels.get(i).unwrap_or(&"A harbour");
                source += &format!("      Photo(label=\"{label}\")\n");
            }
            source += "component Photo(label: string):\n  view:\n    column:\n      image \"/a.png\" alt=label tabindex=0\n";
            for target in ["ios", "web"] {
                let (_, found) = found(&source, Some(target));
                let mut said: Vec<_> = (found.iter())
                    .map(|e| {
                        let at: Vec<_> = e.related.iter().map(|r| r.span.line).collect();
                        (e.message.contains("only whitespace"), at)
                    })
                    .collect();
                said.sort();
                let (empty, blank) = if first.is_empty() { (4, 5) } else { (5, 4) };
                assert_eq!(
                    said,
                    [(false, vec![empty]), (true, vec![blank])],
                    "{calls} calls, {target}: {found:?}"
                );
            }
        }
    }
}

/// Only `alt=""` marks decoration, as in HTML.
#[test]
fn an_empty_label_does_not_make_an_image_decorative() {
    let page = |image: &str| format!("component App:\n  view:\n    column:\n      {image}\n");
    for (attrs, accepted) in [
        ("aria-label=\"\"", false),
        ("aria-label=\"\" alt=\"\"", true),
        ("alt=\"\" aria-label=\"\"", true),
        ("aria-label=\"\" alt=\"A harbour\"", true),
        ("aria-label=\"\" aria-hidden=true", true),
    ] {
        for target in ["android", "ios", "web"] {
            let (refused, found) = found(&page(&format!("image \"/a.png\" {attrs}")), Some(target));
            assert_eq!(!refused, accepted, "{attrs}, {target}: {found:?}");
            let missing = |e: &CompileError| e.message.contains("no text alternative");
            assert!(found.iter().all(missing), "{attrs}, {target}: {found:?}");
        }
    }
}
