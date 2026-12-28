//! What a build does for each route of a large site, and for a view that no route shows.
use crate::regressions_tests::fixture;

/// A site whose routes each show a page of their own, in one chain of conditions. With `live`,
/// each page also lists live posts and has a button.
fn site(routes: usize, live: bool) -> String {
    use std::fmt::Write;
    let mut source = String::from("type Post = { id: number, title: string }\n");
    if live {
        source.push_str("source posts() -> Post[]:\n  url \"https://api.example/posts\"\n");
    }
    source.push_str("routes nav:\n  p0 \"/\" render=build\n");
    for i in 1..routes {
        writeln!(source, "  p{i} \"/p{i}\" render=build").unwrap();
    }
    source.push_str("component App:\n");
    if live {
        source.push_str("  resource latest = posts() as shape Post[] else empty()\n  state n = 0\n  action add:\n    n = n + 1\n");
    }
    source.push_str("  view:\n    main:\n");
    for i in 0..routes {
        let next = (i + 1) % routes;
        let next = if next == 0 {
            "/".into()
        } else {
            format!("/p{next}")
        };
        write!(
            source,
            "      {} top(nav).name == \"p{i}\":\n        column:\n          h1 \"Page {i}\"\n          text \"Text of page {i}\"\n          link \"Next\" href=\"{next}\"\n",
            if i > 0 { "elif" } else { "if" }
        )
        .unwrap();
        if live {
            source.push_str("          button `${n}` press=add\n          for p in latest key=p.id:\n            text p.title\n");
        }
    }
    source
}

/// The steps from arm to arm in a build of the site on one thread, for each page and route, and
/// the walks over everything its pages reach.
fn work(routes: usize, live: bool) -> (usize, usize) {
    let (_temp, mut request) = fixture(&site(routes, live));
    request.development = false;
    let mut census = crate::census::Census::default();
    std::rc::Rc::get_mut(&mut census.publication_work)
        .unwrap()
        .available_threads = Some(1);
    crate::prepare_recorded(&request, &mut census).unwrap();
    let work = &census.publication_work;
    (
        work.arm_visits.get() / (routes * routes),
        work.reach_walks.get(),
    )
}

/// The view of the last route in a chain stands inside an arm of every other route.
#[test]
fn a_page_visits_each_arm_as_often_however_long_the_chain_of_routes_is() {
    for live in [false, true] {
        let (few, walks) = work(12, live);
        let (many, more_walks) = work(36, live);
        assert!(
            many <= few + few / 4,
            "live {live}: {few} steps, then {many}"
        );
        assert_eq!((walks, more_walks), (1, 1), "live {live}");
    }
}

/// A chain of two routes, then `last`.
fn ending(last: &str) -> String {
    format!(
        r#"routes nav:
  home "/" render=build
  about "/about" render=build
component App:
  state n = 0
  action add:
    n = n + 1
  view:
    main:
      if top(nav).name == "home":
        link "About" href="/about"
      elif top(nav).name == "about":
        text "About"
{last}component Missing:
  state m = 0
  action more:
    m = m + 1
  view:
    button `Again ${{m}}` press=more
"#
    )
}

fn built(source: &str) -> (tempfile::TempDir, exact_op::Envelope) {
    let (temp, mut request) = fixture(source);
    request.development = false;
    let envelope = crate::build_unmeasured(&request);
    (temp, envelope)
}

#[test]
fn a_view_that_no_route_shows_is_left_out() {
    for last in [
        "      else:\n        button `Missing ${n}` press=add\n",
        "      else:\n        Missing()\n",
    ] {
        let (temp, envelope) = built(&ending(last));
        assert_eq!(envelope.exit_code, 0, "{last}{:?}", envelope.findings);
        for file in ["index.html", "about/index.html"] {
            let html = std::fs::read_to_string(temp.path().join("site").join(file)).unwrap();
            assert!(
                !html.contains("Missing") && !html.contains("Again"),
                "{html}"
            );
        }
    }
}

/// The build does not evaluate these conditions for each route.
#[test]
fn a_view_that_a_route_might_show_is_refused_at_its_line() {
    for test in [
        "top(nav).name.length > 20",
        "[\"x\", \"y\"].includes(top(nav).name)",
    ] {
        let source = ending(&format!(
            "      if {test}:\n        button `Missing ${{n}}` press=add\n"
        ));
        let (_temp, envelope) = built(&source);
        let finding = &envelope.findings[0];
        assert!(
            finding.message.contains("whether a route shows this view"),
            "{finding:?}"
        );
        let line = source.lines().position(|line| line.contains("Missing $"));
        let range = finding.range.as_ref().unwrap();
        assert_eq!(range.line as usize, line.unwrap() + 1, "{finding:?}");
    }
}
