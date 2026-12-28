//! The declared table's rule over generated input: any rows, parameter names, query names
//! and URL, composed of dot segments, encoded slashes and parameters that decode to refused
//! values. It answers a URL or a refusal and never panics, and a URL it answers reopens to
//! itself.
use exact_location::{canonical, Declared};
use std::panic::{catch_unwind, AssertUnwindSafe};

/// A small deterministic generator, so a failure names the case that made it.
struct Draw(u64);

impl Draw {
    fn next(&mut self) -> u64 {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        self.0
    }
    fn below(&mut self, n: usize) -> usize {
        (self.next() % n as u64) as usize
    }
    fn pick<'a>(&mut self, from: &[&'a str]) -> &'a str {
        from[self.below(from.len())]
    }
}

const NAMES: [&str; 7] = ["home", "item", "a", "b", "notfound", "", "9x"];
const PATTERNS: [&str; 16] = [
    "/",
    "/a",
    "/b",
    "/item/:id",
    "/item/:id/x",
    "/:p",
    "a",
    "",
    "//",
    "/item/:id/:id",
    "/A",
    "/%C3%A9",
    "/é/:id",
    "/%61",
    "/%2F",
    "/%zz",
];
const PARAMS: [&str; 4] = ["id", "p", "q", "_x"];
const URLS: [&str; 25] = [
    "/",
    "/a",
    "/b",
    "/item/1",
    "/item/1/x",
    "/x",
    "/a/..//b",
    "/a/../b",
    "//b",
    "/./a/.",
    "/a/",
    "/a?q=1",
    "/a?q=1&q=2",
    "/a?z=1",
    "/a#f",
    "/a?q=%zz",
    "/a b",
    "relative",
    "",
    "/item/..",
    "/item/%2F",
    "/missing/../..//a?q=",
    "/%C3%A9",
    "/a/..//b?q=x%20y",
    "/missing/../item/%2F",
];

/// Path segments a URL is composed of: literals the tables declare, dot segments, encoded
/// slashes and dots, and values a parameter decodes to and a row refuses.
const SEGMENTS: [&str; 14] = [
    "item", "a", "b", "missing", "1", "..", ".", "%2F", "%2E%2E", "%2e", "x%2Fy", "", "%00",
    "%C3%A9",
];

/// A URL composed of drawn segments, with a query half the time.
fn composed(d: &mut Draw) -> String {
    let mut url = String::new();
    for _ in 0..1 + d.below(5) {
        url.push('/');
        url.push_str(d.pick(&SEGMENTS));
    }
    if d.below(2) == 0 {
        url.push_str(d.pick(&["?q=1", "?q=%2F", "?a=x&q=", "?q=a%20b", "?id=%2E%2E"]));
    }
    url
}

/// One generated table: rows whose names, patterns, parents and notfound marks are drawn,
/// a parent index possibly past the last row.
fn rows(d: &mut Draw) -> Vec<Declared<'static>> {
    let n = d.below(5);
    (0..n)
        .map(|_| Declared {
            name: d.pick(&NAMES),
            pattern: d.pick(&PATTERNS),
            parent: match d.below(4) {
                0 => Some(d.below(n + 2)),
                _ => None,
            },
            tab: false,
            notfound: d.below(5) == 0,
            pages: None,
        })
        .collect()
}

#[test]
fn any_table_and_url_answer_without_panicking_and_answered_urls_reopen() {
    let (mut answered, mut refused, mut panics, mut reopen) = (0, 0, Vec::new(), Vec::new());
    for seed in 1..20_000u64 {
        let mut d = Draw(seed.wrapping_mul(0x9E37_79B9_7F4A_7C15) | 1);
        let rows = rows(&mut d);
        let params: Vec<&str> = (0..d.below(3)).map(|_| d.pick(&PARAMS)).collect();
        let queries: Vec<&str> = (0..d.below(3)).map(|_| d.pick(&["q", "a", "id"])).collect();
        let url = match d.below(2) {
            0 => d.pick(&URLS).to_string(),
            _ => composed(&mut d),
        };
        for raw in [None, Some(url.as_str())] {
            let run = || canonical(&rows, &params, &queries, raw);
            match catch_unwind(AssertUnwindSafe(run)) {
                Err(_) => panics.push(format!("{rows:?} {params:?} {queries:?} {raw:?}")),
                Ok(Err(_)) => refused += 1,
                Ok(Ok(spelled)) => {
                    answered += 1;
                    let Some(_) = raw else { continue };
                    let again = catch_unwind(AssertUnwindSafe(|| {
                        canonical(&rows, &params, &queries, Some(&spelled))
                    }));
                    if !matches!(&again, Ok(Ok(s)) if *s == spelled) {
                        let again = again.map(|r| r.map_err(|e| e.reason));
                        reopen.push(format!(
                            "{rows:?} {url:?} gives {spelled:?}, reopened {again:?}"
                        ));
                    }
                }
            }
        }
    }
    println!(
        "{answered} answered, {refused} refused, {} panics, {} answered URLs that do not reopen",
        panics.len(),
        reopen.len()
    );
    panics.truncate(5);
    reopen.truncate(5);
    assert!(panics.is_empty(), "the rule panics:\n{}", panics.join("\n"));
    assert!(
        reopen.is_empty(),
        "an answered URL does not reopen:\n{}",
        reopen.join("\n")
    );
    assert!(
        answered > 1000 && refused > 1000,
        "{answered} answered, {refused} refused"
    );
}

fn declared<'a>(name: &'a str, pattern: &'a str, notfound: bool) -> Declared<'a> {
    Declared {
        name,
        pattern,
        parent: None,
        tab: false,
        notfound,
        pages: None,
    }
}

#[test]
fn an_out_of_range_parent_is_refused_and_a_dot_path_reopens() {
    let mut bad = [declared("home", "/", false)];
    bad[0].parent = Some(1);
    let refused = catch_unwind(|| canonical(&bad, &[], &[], None));
    assert!(matches!(refused, Ok(Err(_))), "{refused:?}");
    // `/a/..//b` normalizes to `//b`, which the table does not open: it is refused, not
    // answered; `/a/../b` answers `/b`, which reopens.
    let rows = [
        declared("home", "/", false),
        declared("notfound", "/", true),
    ];
    assert!(canonical(&rows, &[], &[], Some("/a/..//b")).is_err());
    let spelled = canonical(&rows, &[], &[], Some("/a/../b")).unwrap();
    assert_eq!(spelled, "/b");
    assert_eq!(canonical(&rows, &[], &[], Some(&spelled)), Ok(spelled));
}

/// A URL no row matches is spelled by the notfound row only when that spelling reopens: a
/// fallback whose dot segments leave a declared row's pattern, with a parameter the row
/// refuses, is refused rather than answered.
#[test]
fn a_fallback_spelling_that_reopens_to_a_refusal_is_refused() {
    let rows = [
        declared("home", "/", false),
        declared("item", "/item/:id", false),
        declared("notfound", "/", true),
    ];
    for url in [
        "/missing/../item/%2F",
        "/item/%2F",
        "/item/%00",
        "/item/a%00b",
    ] {
        assert!(canonical(&rows, &["id"], &[], Some(url)).is_err(), "{url}");
    }
    let spelled = canonical(&rows, &["id"], &[], Some("/missing/../item/1"));
    assert_eq!(spelled.as_deref(), Ok("/item/1"));
}

#[test]
fn static_membership_applies_to_route_selection_and_output_ownership() {
    use exact_location::{match_route_names, StaticPages};
    let row = |name, pattern, pages| Declared {
        pages,
        ..declared(name, pattern, false)
    };
    let closed = row(
        "static",
        "/articles/:slug",
        Some(StaticPages::new(vec!["intro".into()])),
    );
    let catchall = row("rest", "/articles/:slug", None);
    let rows = [closed.clone(), catchall];
    for (path, name) in [
        ("/articles/intro", "static"),
        ("/articles/caf%C3%A9", "rest"),
    ] {
        let names = match_route_names(&rows, &["slug"], &[], &[path.into()].into()).unwrap();
        assert_eq!(names, [name.into()].into());
    }
    let literal = row("intro", "/articles/intro", None);
    for rows in [[closed.clone(), literal.clone()], [literal, closed]] {
        let err = canonical(&rows, &["slug"], &[], None).unwrap_err();
        assert_eq!(err.reason, exact_location::Reason::Table);
        assert_eq!(err.detail, rows[1].name);
    }
}

#[test]
fn a_reserved_literal_matches_only_its_full_path() {
    use exact_location::{Kind, Param, Parameter, Place, Presentation, Reason, Route, Routes};
    let rows = [
        ("new", "/items/new"),
        ("item", "/items/:id"),
        ("revision", "/items/:id/edit"),
    ]
    .map(|(name, pattern)| Route {
        name,
        pattern,
        params: if name == "new" {
            &[]
        } else {
            &[Param {
                name: "id",
                required: true,
                kind: Kind::Text,
            }]
        },
        places: &[Place::Main],
        contexts: &[],
        default_context: None,
        outlets: &[],
        parent: (name == "revision").then_some("item"),
        presentation: Presentation::Column,
    });
    let table = Routes::new(&rows).unwrap();
    let params = [("id".to_owned(), Parameter::Text("new".to_owned()))].into();
    let refusal = table.destination("item", params).unwrap_err();
    assert_eq!(refusal.reason, Reason::UnknownRoute);
    assert_eq!(refusal.detail, "item");
    let revision = table.open("/items/new/edit").unwrap();
    assert_eq!(
        table.declared_chain(&revision).unwrap(),
        [revision.destination().clone()]
    );
    for (url, expected) in [
        ("/items/new", "new"),
        ("/items/newer", "item"),
        ("/items/new/edit", "revision"),
    ] {
        let location = table.open(url).unwrap();
        assert_eq!(location.destination().route(), expected);
        assert_eq!(table.url(&location).unwrap(), url);
    }
    assert!(Routes::new(&[rows[1].clone(), rows[0].clone()]).is_err());
}

/// The addresses on which the web readers once disagreed, with the route each opens.
const ESCAPED: [(&str, Option<&str>, &str); 18] = [
    ("/%73tudio/search", Some("exact"), "/studio/search"),
    ("/studio/%73earch", Some("exact"), "/studio/search"),
    ("/studio%2Freports/search", None, ""),
    ("/studio%5Creports/search", None, ""),
    ("/a%00b/search", None, ""),
    ("/%FF/search", None, ""),
    ("/%zz/search", None, ""),
    ("/%/search", None, ""),
    ("/100%/search", None, ""),
    ("/%73tudio/x/y", Some("item"), "/studio/x/y"),
    ("/100%25/search", Some("percent"), "/100%25/search"),
    ("/100%2525/search", Some("search"), "/100%2525/search"),
    (
        "/a%20b/studio/search",
        Some("studio"),
        "/a%20b/studio/search",
    ),
    ("/%2B/x/y", Some("plus"), "/%2B/x/y"),
    ("/%2b/x/y", Some("plus"), "/%2B/x/y"),
    ("/+/x/y", Some("plus"), "/%2B/x/y"),
    ("/%61%20b/x/detail", Some("space"), "/a%20b/x/detail"),
    ("/%c3%a9/x/y", Some("accent"), "/%C3%A9/x/y"),
];

#[test]
fn escaped_literals_match_by_decoded_text_and_print_canonically() {
    use exact_location::{Kind, Param, Place, Presentation, Reason, Route, Routes};
    let row = |name, pattern: &'static str| Route {
        name,
        pattern,
        params: if pattern.contains(":id") {
            &[Param {
                name: "id",
                required: true,
                kind: Kind::Text,
            }]
        } else {
            &[]
        },
        places: &[Place::Main],
        contexts: &[],
        default_context: None,
        outlets: &[],
        parent: None,
        presentation: Presentation::Column,
    };
    let rows = [
        row("signin", "/sign-in"),
        row("exact", "/studio/search"),
        row("item", "/studio/:id/y"),
        row("percent", "/100%25/search"),
        row("search", "/:id/search"),
        row("studio", "/a%20b/studio/search"),
        row("space", "/a b/:id/detail"),
        row("plus", "/%2B/:id/y"),
        row("accent", "/é/:id/y"),
        row("colon", "/%3Aid/x/z"),
    ];
    let table = Routes::new(&rows).unwrap();
    for (raw, route, canonical) in ESCAPED {
        let opened = table.open(raw);
        let name = opened.as_ref().ok().map(|l| l.destination().route());
        assert_eq!(name, route, "{raw}: {opened:?}");
        if let Ok(location) = &opened {
            assert_eq!(table.url(location).unwrap(), canonical, "{raw}");
            assert_eq!(table.open(canonical).as_ref(), Ok(location), "{raw}");
        }
    }
    assert!(table.open("/sign-in").is_ok());
    // An escaped colon is text, so this row captures nothing.
    assert!(table.open("/%3Aid/x/z").is_ok());
    assert!(table.open("/other/x/z").is_err());

    // Two spellings of one literal are one address. A refusal names the row it concerns.
    for pattern in [
        "/a b/studio/search",
        "/%2F",
        "/%5C",
        "/%00",
        "/%zz",
        "/%FF",
        "/%2E%2E",
    ] {
        let rows = [rows[0].clone(), rows[5].clone(), row("last", pattern)];
        let error = Routes::new(&rows).unwrap_err();
        assert_eq!((error.reason, &*error.detail), (Reason::Table, "last"));
    }
}

#[test]
fn a_shape_must_match_no_url_that_only_a_later_type_admits() {
    use exact_location::{check_path_patterns, Kind, Param, PathPattern};
    let kinds = [
        Kind::Uint,
        Kind::Text,
        Kind::Enum(&["a"]),
        Kind::Enum(&["b"]),
        Kind::SafeUint,
        Kind::SafeInt,
    ];
    let params = kinds.map(|kind| {
        ["x", "y"].map(|name| Param {
            name,
            kind,
            required: true,
        })
    });
    let [uint, text, a, b, safe_uint, safe_int] = &params;
    let check = |rows: &[(&'static str, &[Param<'_>])]| {
        let row = |&(pattern, params)| PathPattern {
            name: pattern,
            pattern,
            params,
        };
        let rows: Vec<_> = rows.iter().map(row).collect();
        check_path_patterns(&rows).map_err(|e| e.detail)
    };
    // `new` is no number, but the shape of `/:x/y` matches `/new/y`.
    assert_eq!(check(&[("/new/:x", text), ("/:x/y", uint)]), Ok(false));
    assert_eq!(
        check(&[("/:x/y", uint), ("/new/:x", text)]),
        Err("/new/:x".into())
    );
    // Neither order works, because each shape matches every URL of the other.
    assert_eq!(check(&[("/:x", a), ("/:y", b)]), Err("/:y".into()));
    assert_eq!(check(&[("/:y", b), ("/:x", a)]), Err("/:x".into()));
    // A literal that the type refuses is no URL of the later row.
    for (first, kind) in [
        ("/:x/01", safe_uint),
        ("/:x/01", safe_int),
        ("/:x/-0", safe_int),
    ] {
        assert_eq!(check(&[(first, kind), ("/new/:y", kind)]), Ok(false));
    }
    // A typed row elsewhere does not matter to a pair with text captures.
    let pair = [
        ("/studio/:x", &text[..]),
        ("/:x/search", text),
        ("/n/m/:x", uint),
    ];
    assert_eq!(check(&pair), Ok(true));
    assert_eq!(
        check(&[("/studio/:x", uint), ("/:x/:y", text)]),
        Err("/:x/:y".into())
    );
}
