//! Writes the pages that `request-adoption-browser.test.mjs` opens (LLP 1153.004 §8).
use exact_static_web::{build, request, Build};
use serde_json::json;
use std::{fs, io::Cursor, path::PathBuf, time::Duration};

const FIXTURE: &str = include_str!("request-adoption/app.contract");
const LIMITS: request::Limits = request::Limits {
    requests: 8,
    waves: 4,
    reply_bytes: 1 << 20,
    total_bytes: 1 << 22,
    fetch_timeout: Duration::from_secs(10),
    render_timeout: Duration::from_secs(30),
};
/// Text that would end the data or start a comment, and a line separator.
const TEXT: &str = "a</script><!--<script>\u{2028}b & \"c\" \\ d";

fn replace(source: &str, edits: &[(&str, &str)]) -> String {
    edits.iter().fold(source.to_owned(), |source, (from, to)| {
        assert_eq!(source.matches(from).count(), 1, "{from}");
        source.replacen(from, to, 1)
    })
}

const LIST: &str = r#"        for one in more key=one.name:
          text one.name testId=`more-${one.name}`
        text current(item) ? "current" : "stale" testId="current"
"#;
const GATE: &str = r#"source gate() -> Access:
  url "https://shop.example/api/access/now"
"#;

/// A guard that waits for an answer.
fn guard(source: &str) -> String {
    let access = "  resource access = gate() as shape Access else empty()\n";
    let guarded = "render=request:\n      when access.open else redirect shop\n";
    replace(
        source,
        &[
            ("render=request\n", guarded),
            (
                "type Stock",
                "type Access = {\n  open: bool,\n}\ntype Stock",
            ),
            ("source stock", &format!("{GATE}source stock")),
            ("  resource item", &format!("{access}  resource item")),
        ],
    )
}

/// A keyed family and a reader of `current` behind the guard.
fn guarded_list() -> String {
    let more =
        "  resource more = product(id) for id in (open ? [\"1\", \"2\"] : []) as shape Product\n";
    replace(
        &guard(FIXTURE),
        &[
            ("  action again", &format!("{more}  action again")),
            (
                "        SaveButton()\n",
                &format!("{LIST}        SaveButton()\n"),
            ),
        ],
    )
}

/// Enough view for a script that loads by itself.
fn lazy() -> String {
    let part = |i| {
        format!("        column gap=4:\n          text \"Part {i}\" font-size={}\n          text item.name\n", 12 + i % 5)
    };
    let parts: String = (0..360).map(part).collect();
    let back = "        link href=\"/\" testId=\"back\"";
    replace(&root_state(), &[(back, &format!("{parts}{back}"))])
}

/// A mutation, and a button on each page. The pages load what they share from files.
fn mutation(source: &str) -> String {
    let add = r#"source add(id: string) -> Cart:
  url "https://shop.example/api/cart/{id}"
  method "POST"
  body json
"#;
    let buy = "  state bag = 0
  mutation added as shape Cart then counted
  action buy:
    send added = add(route.params.id)
  action counted:
    match added:
      case some(cart):
        bag = cart.count
      case none:
        bag = bag
  state seen = 0
  action see:
    seen = seen + 1
";
    let button = "        text `No. ${route.params.id}` testId=\"id\"
        button press=buy testId=\"buy\":
          text `Bag ${bag}`
";
    let back = "        link href=\"/\" testId=\"back\"";
    let see = "        button press=see testId=\"see\":\n          text `Seen ${seen}`\n";
    let open = "        link href=\"/products/7\"";
    replace(
        source,
        &[
            (
                "type Stock",
                "type Cart = {\n  count: number,\n}\ntype Stock",
            ),
            ("source stock", &format!("{add}source stock")),
            ("  action follow", &format!("{buy}  action follow")),
            (back, &format!("{button}{back}")),
            (open, &format!("{see}{open}")),
        ],
    )
}

/// The metadata and the reason of a failure, which the page and the client both show.
fn told() -> String {
    let left = r#"text failed(shelf) ? "Ask in the shop" : `${shelf.left} left`"#;
    let why = r#"text (match failure(shelf) { case some(f) => `${f.code}:${f.reason}`, case none => `${shelf.left} left` })"#;
    let head = "      if open:\n        head title=item.name description=`About ${item.name}`\n";
    replace(FIXTURE, &[(left, why), ("      if open:\n", head)])
}

/// The browser stores the answer for its next visit.
fn kept() -> String {
    let item = "as shape Product else empty()";
    replace(FIXTURE, &[(item, &format!("{item} keep"))])
}

/// A list whose later pages the reader asks for.
fn paged() -> String {
    let types = "type Review = {\n  text: string,\n}\ntype Reviews = {\n  items: Review[],\n  next: string?,\n}\ntype Stock";
    let source = r#"source reviews(id: string, cursor: string) -> Reviews:
  url "https://shop.example/api/reviews/{id}/{cursor}"
source stock"#;
    let feed = r#"  resource feed = reviews(route.params.id, cursor ?? "first")
    pages cursor: string
    next page => page.next
    limit 3
    when open
  derive shown = feed.map(page => page.items).flat()
  action further:
    more feed
  action again"#;
    let rows = r#"        for one in shown key=one.text:
          text one.text
        text `${shown.length} reviews` testId="count"
        button press=further testId="more":
          text hasMore(feed) ? "More" : "End"
        SaveButton()
"#;
    replace(
        FIXTURE,
        &[
            ("type Stock", types),
            ("source stock", source),
            ("  action again", feed),
            ("        SaveButton()\n", rows),
        ],
    )
}

/// The stock asks again by itself.
fn live() -> String {
    let stock = "  url \"https://shop.example/api/stock/{id}\"\n";
    replace(FIXTURE, &[(stock, &format!("{stock}  live\n"))])
}

/// The name is also Markdown, which the page reads itself.
fn markdown() -> String {
    let marked =
        "        text item.name markup=\"markdown\" testId=\"marked\"\n        SaveButton()\n";
    replace(FIXTURE, &[("        SaveButton()\n", marked)])
}

/// The answer chooses one image and gives the address of another.
fn hero() -> String {
    let images = r#"        if item.price > 0:
          image "https://shop.example/sale.png" alt="Sale" fetchpriority="high"
        else:
          image "https://shop.example/draft.png" alt="Draft" fetchpriority="high"
        image `https://shop.example/photo-${item.price}.png` alt="Photo" fetchpriority="high"
        SaveButton()
"#;
    replace(FIXTURE, &[("        SaveButton()\n", images)])
}

/// The same pages with one published document between them.
fn client(source: &str) -> String {
    replace(source, &[("render=build", "render=client")])
}

/// Enough view on the other route for a page to load that view by itself.
fn split() -> String {
    let rows: String = (0..90)
        .map(|i| format!("        text \"Offer {i}\"\n"))
        .collect();
    let open = "        link href=\"/products/7\"";
    replace(
        &mutation(&root_state()),
        &[
            (open, &format!("{rows}{open}")),
            ("      if open:", "      if top(nav).name == \"product\":"),
            ("      else:", "      if top(nav).name == \"shop\":"),
        ],
    )
}

/// The state of the root, which makes a session of another kind.
fn root_state() -> String {
    let source = replace(
        FIXTURE,
        &[
            ("  action again:\n    refresh item\n", "  state saved = false\n  action save:\n    saved = !saved\n"),
            ("        SaveButton()\n", "        button press=save testId=\"save\":\n          text saved ? \"Saved\" : \"Save\"\n"),
            ("        button press=again testId=\"again\":\n          text \"Refresh\"\n", ""),
        ],
    );
    source
        .split_once("\ncomponent SaveButton")
        .unwrap()
        .0
        .to_owned()
}

fn body(url: &str, name: &str) -> String {
    match url.rsplit('/').nth(1).unwrap() {
        "product" => json!({"name": if url.ends_with('7') { name } else { url.rsplit('/').next().unwrap() }, "price": 40}),
        "access" => json!({"open": true}),
        "stock" => json!({"left": 3}),
        "7" => json!({"items": [{"text": "Bright"}, {"text": "Small"}], "next": "two"}),
        other => panic!("unexpected request for {other}"),
    }
    .to_string()
}

/// The browser adopts the markup of its own first view, so every fact of the reader must start as
/// it does on the published page.
#[test]
fn the_facts_of_a_reader_start_as_on_the_published_page() {
    let facts = r#"  resource window = exactViewport() as shape Window
  resource page = exactPage() as shape Page
  resource local = exactTime()
  resource frame = exactGeometry("box") as shape Reading
  resource chain = exactNativeChain("box") as shape Hierarchy
  action again"#;
    let texts = r#"        text `${window.width} ${window.height} ${window.prefersColorScheme} ${pending(window)}` id="box"
        text `${page.platform} ${page.visibilityState} ${pending(page)} ${current(page)}`
        text `${local.timeZone} ${local.utcOffset} ${local.direction} ${pending(local)} ${current(local)}`
        text (match frame.frame { case some(f) => `${f.width}`, case none => `no frame ${pending(frame)} ${current(frame)}` })
        text (match chain.entries { case some(e) => `${e.length}`, case none => `no chain ${pending(chain)} ${current(chain)}` })
        SaveButton()
"#;
    let types = "type Window = {\n  width: number,\n  height: number,\n  prefersColorScheme: string,\n}\ntype Page = {\n  platform: string,\n  visibilityState: string,\n}\ntype Frame = {\n  width: number,\n}\ntype Reading = {\n  frame: Frame?,\n}\ntype Link = {\n  number: number?,\n}\ntype Hierarchy = {\n  entries: Link[]?,\n}\ntype Stock";
    let source = replace(
        FIXTURE,
        &[
            ("type Stock", types),
            ("  action again", facts),
            ("        SaveButton()\n", texts),
        ],
    );
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path().join("app");
    fs::create_dir(&app).unwrap();
    fs::write(app.join("app.contract"), source).unwrap();
    let manifest = include_str!("request-adoption/app.json");
    fs::write(app.join("app.json"), manifest).unwrap();
    let out = temp.path().join("out");
    let built = build(&Build {
        app: app.clone(),
        out: out.clone(),
        development: false,
        fragment: None,
    });
    assert_eq!(built.exit_code, 0, "{built:?}");
    let server = request::prepare(&app).unwrap_or_else(|errors| panic!("{errors:?}"));
    // The published page shows a resource without an answer like this.
    let answer = request::render_interactive(&server, "/products/7", LIMITS, |get| {
        let empty = match get.url.contains("/product/") {
            true => json!({"name": "", "price": 0}),
            false => json!({"left": 0}),
        };
        Ok(request::Upstream {
            status: 200,
            headers: vec![],
            body: Cursor::new(empty.to_string().into_bytes()),
        })
    })
    .unwrap();
    assert_eq!((answer.status, &answer.refusal), (200, &None));
    let view = |html: &str| {
        let start = html.find("<main").unwrap();
        html[start..start + html[start..].find("<script").unwrap()].to_owned()
    };
    let published = fs::read_to_string(out.join("routes/1.html")).unwrap();
    assert!(view(&published).contains("no frame"));
    assert_eq!(view(&answer.html), view(&published));
}

#[test]
fn publish_request_adoption() {
    let temp = tempfile::tempdir().unwrap();
    let out = std::env::var_os("EXACT_REQUEST_ADOPTION_OUT")
        .map_or_else(|| temp.path().join("out"), PathBuf::from);
    let origin = std::env::var("EXACT_REQUEST_ADOPTION_ORIGIN");
    let origin = origin.unwrap_or_else(|_| "https://shop.example".into());
    let long = "long ".repeat(110_000);
    for (name, source) in [
        ("component", FIXTURE.to_owned()),
        ("root", root_state()),
        ("guarded", guarded_list()),
        ("lazy", lazy()),
        ("shared", mutation(FIXTURE)),
        ("split", split()),
        ("told", told()),
        ("kept", kept()),
        ("paged", paged()),
        ("live", live()),
        ("markdown", markdown()),
        ("hero", hero()),
        ("shell", client(FIXTURE)),
        ("shell-split", client(&split())),
        ("shell-paged", client(&paged())),
        ("shell-live", client(&live())),
        ("shell-guarded", client(&guarded_list())),
        ("shell-guarded-split", client(&guard(&split()))),
        (
            "platform",
            include_str!("request-adoption/platform.contract").to_owned(),
        ),
    ] {
        let app = temp.path().join(name);
        fs::create_dir(&app).unwrap();
        let source = source.replace("https://shop.example", &origin);
        fs::write(app.join("app.contract"), source).unwrap();
        let mut manifest = include_str!("request-adoption/app.json").to_owned();
        if name == "markdown" {
            manifest = manifest.replacen('{', "{\"web_live_markdown\":true,", 1);
        }
        if name.starts_with("shell") {
            manifest = manifest.replacen('{', r#"{"web_routes":{"client_shell":true},"#, 1);
        }
        fs::write(app.join("app.json"), manifest).unwrap();
        let site = out.join(name);
        let built = build(&Build {
            app: app.clone(),
            out: site.clone(),
            development: false,
            fragment: None,
        });
        assert_eq!(built.exit_code, 0, "{built:?}");
        let files = matches!(
            name,
            "lazy" | "shared" | "split" | "shell-split" | "shell-guarded-split"
        );
        assert_eq!(site.join("regions").is_dir(), files, "{name}");
        let server = request::prepare(&app).unwrap_or_else(|errors| panic!("{errors:?}"));
        for (page, value, left_out) in [
            ("answered", "Lamp 7", 0),
            ("text", TEXT, 0),
            ("long", long.as_str(), 1),
            ("failed", "Lamp 7", 0),
            ("broken", "Lamp 7", 0),
            ("wide", "Lamp 7", 0),
            ("private", "Lamp 7", 0),
            ("linked", "Lamp 7", 0),
            ("bare", "Lamp 7", 0),
        ] {
            let url = match page {
                "linked" => "/products/7?utm_source=mail",
                "bare" => "/products/7?",
                _ => "/products/7",
            };
            let answer = request::render_interactive(&server, url, LIMITS, |get| {
                let (status, body) = match page {
                    "failed" if get.url.ends_with("/stock/7") => {
                        (503, json!({"reason": "Sold out"}).to_string())
                    }
                    "broken" if get.url.ends_with("/stock/7") => {
                        (200, "<title>internal detail</title>".into())
                    }
                    "wide" if get.url.contains("/access/") => {
                        (200, json!({"open": true, "note": long}).to_string())
                    }
                    "answered" if name == "markdown" => (200, body(get.url, "**Lamp** 7")),
                    _ => (200, body(get.url, value)),
                };
                let headers = match page {
                    "private" => vec![("cache-control".into(), "no-store".into())],
                    _ if name.ends_with("live") => vec![("ETag".into(), "W/\"3\"".into())],
                    _ => vec![],
                };
                Ok(request::Upstream {
                    status,
                    headers,
                    body: Cursor::new(body.into_bytes()),
                })
            })
            .unwrap();
            assert_eq!((answer.status, &answer.refusal), (200, &None), "{name}");
            // The browser asks for the three resources that depend on the window.
            assert_eq!(
                answer.left_out.len(),
                left_out + 3 * usize::from(name == "platform")
            );
            assert!(!answer.html.contains("internal detail"));
            fs::write(out.join(format!("{name}-{page}.html")), answer.html).unwrap();
        }
    }
}
