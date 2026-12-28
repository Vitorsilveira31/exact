//! Split and routed panes: their stylesheet, inertness and cold regions.
use super::*;

#[test]
fn cold_split_region_keeps_query_reactivity_and_canonicalizes_route_url() {
    let scalar_with_query = r#"routes nav:
  home "/" render=build:
    detail "/detail" render=request
component App:
  state count = 0
  action inc:
    count = count + 1
  action follow(url: string):
    nav = go(nav, url)
  view:
    main navigationKey=`${top(nav).id}` navigate=follow:
      if top(nav).name == "home":
        button press=inc testId="inc":
          text `${count}`
        text searchParam(top(nav), "q") testId="q"
        text top(nav).url testId="url"
        if searchParam(top(nav), "q") == "hi":
          text "Matched" testId="matched"
        link href="/detail":
          text "Detail"
      else:
        text "Detail"
"#;
    let (_dir, request) = fixture(scalar_with_query);
    let result = build_with_cold_entries(&request, ColdEntries::CompareDeferred);
    assert_eq!(result.exit_code, 0, "{:?}", result.findings);
    let html = fs::read_to_string(request.out.join("index.html")).unwrap();
    assert!(
        html.contains("routeURL(location.pathname+location.search,true)"),
        "{html}"
    );
    assert!(
        !html.contains("routeEntry[2]=location.pathname+location.search"),
        "{html}"
    );
    assert!(html.contains("Matched"), "{html}");

    let dynamic_with_query = r#"routes nav:
  home "/" render=build:
    detail "/detail" render=request
component App:
  state open = false
  action toggle:
    open = !open
  action follow(url: string):
    nav = go(nav, url)
  view:
    main navigationKey=`${top(nav).id}` navigate=follow:
      if top(nav).name == "home":
        button press=toggle:
          text "Toggle"
        if open:
          text "Open"
        text searchParam(top(nav), "q") testId="q"
        text top(nav).url testId="url"
        link href="/detail":
          text "Detail"
      else:
        text "Detail"
"#;
    let (_dir2, request2) = fixture(dynamic_with_query);
    let result2 = build_with_cold_entries(&request2, ColdEntries::CompareDeferred);
    assert_eq!(result2.exit_code, 0, "{:?}", result2.findings);
    let html2 = fs::read_to_string(request2.out.join("index.html")).unwrap();
    assert!(
        html2.contains("routeURL(location.pathname+location.search,true)"),
        "{html2}"
    );
    assert!(
        !html2.contains("routeEntry[2]=location.pathname+location.search"),
        "{html2}"
    );

    let script = html2
        .rsplit_once("<script>")
        .and_then(|(_, rest)| rest.split_once("</script>"))
        .map(|(body, _)| body)
        .unwrap();
    let (prelude, _) = script.split_once("let d;try{d=routeURL").unwrap();
    let prelude = prelude
        .split_once("const {routeRows,")
        .map(|(_, tail)| format!("const {{routeRows,{tail}"))
        .unwrap();
    run_bun(&format!(
        r#"
        {prelude}
        const readQ = entry => (new Map(entry[2].split('?')[1]?.split('&').map(p=>p.split('=').map(decodeURIComponent))||[]).get('q')||'');
        for (const [input, wantQ, wantUrl] of [
          ['/?q=a=b', 'a=b', '/?q=a%3Db'],
          ['/?q=a?b', 'a?b', '/?q=a%3Fb'],
          ['/?utm=%ZZ&q=hi', 'hi', '/?q=hi'],
          ['/?utm=1&q=hi', 'hi', '/?q=hi'],
        ]) {{
          const d = routeURL(input, true);
          const entry = [0, d.row.name, d.url, '', paramNames.map(n => d.params[n] || ''), ''];
          if (readQ(entry) !== wantQ || entry[2] !== wantUrl) {{
            throw Error(`mismatch for ${{input}}: q=${{readQ(entry)}} url=${{entry[2]}}`);
          }}
        }}
        let refused = false;
        try {{ routeURL('/?q=%ZZ', true); }} catch {{ refused = true; }}
        if (!refused) throw Error('malformed declared query param must refuse');
        "#
    ));
}

const PANE_CLIP: &str = r#"[data-route-pane=""][inert]{clip-path:polygon(0 0)!important}"#;

#[test]
fn r2_056_routed_apps_preserve_authored_inert_and_scope_covering_css() {
    let source = r#"routes nav:
  tab home "/" render=build:
    detail "/detail" render=build
  tab other "/other" render=build
  notfound render=build
component App:
  state count = 0
  state locked = true
  action add:
    count = count + 1
  action toggleLock:
    locked = !locked
  action follow(url: string):
    nav = go(nav, url)
  action openDetail:
    nav = push(nav, "/detail")
  action goBack:
    nav = back(nav)
  view:
    main navigationKey=`${top(nav).id}` navigate=follow:
      for entry in stack(nav) key=entry.id:
        column navigationKey=`${entry.id}` inert=(entry.name == "other") testId=`pane-${entry.name}`:
          text entry.name
          button press=add inert=true testId=`static-inert-${entry.name}`:
            text "Locked"
          button press=add inert=locked testId=`dyn-inert-${entry.name}`:
            text "Dynamic"
          button press=toggleLock testId=`toggle-${entry.name}`:
            text "Unlock"
          button press=openDetail testId=`open-${entry.name}`:
            text "Open"
          button press=goBack testId=`back-${entry.name}`:
            text "Back"
      text `${count}` testId="count"
"#;
    let (_temp, request) = fixture(source);
    let built = build(&request);
    assert_eq!(built.exit_code, 0, "{:?}", built.findings);
    let detail = fs::read_to_string(request.out.join("detail/index.html")).unwrap();
    assert!(
        detail.contains(PANE_CLIP),
        "covered route document must scope hiding and clip-path to inert route panes: {detail}"
    );
    assert!(
        !detail.contains("<style>[inert]") && !detail.contains("}[inert]"),
        "covered route document must not inject unscoped [inert] hiding"
    );
    let covered_tag = detail
        .split('<')
        .find(|tag| tag.contains(r#"data-testid="pane-home""#))
        .expect("covered pane tag");
    assert!(
        covered_tag.contains(" data-route-pane") && covered_tag.contains(" inert"),
        "covered pane needs data-route-pane and inert: {covered_tag}"
    );
    let authored_tag = detail
        .split('<')
        .find(|tag| tag.contains(r#"data-testid="static-inert-detail""#))
        .expect("authored inert button tag");
    assert!(
        authored_tag.contains(" inert") && !authored_tag.contains("data-route-pane"),
        "authored inert button must have inert without data-route-pane: {authored_tag}"
    );
    let script = detail
        .rsplit_once("<script>")
        .and_then(|(_, rest)| rest.split_once("</script>"))
        .map(|(body, _)| body)
        .expect("joined routed page emits script");
    assert!(
        script.contains("if(row.inert!==undefined)"),
        "patch must guard route inert updates so authored inert is not stripped"
    );
    assert!(
        script.contains("row.attrs.inert===''"),
        "patch must preserve authored inert on route panes"
    );
}

#[test]
fn s1_modal_over_split_keeps_list_inert_and_visible_without_covering_css() {
    let source = r#"routes nav:
  home "/" render=build:
    first "/first" render=build
    sheet "/sheet" render=build
  notfound render=build
component App:
  action openSheet:
    nav = push(nav, "/sheet")
  action follow(url: string):
    nav = go(nav, url)
  view:
    main navigationKey=`${top(nav).id}` navigate=follow width="100%" height="100%":
      for visit in stack(nav) key=visit.id:
        if visit.name == "home":
          column navigationKey=`${visit.id}` navigationSplit=280 position="absolute" inset=0 testId="list":
            text "List"
            button press=openSheet testId="open-sheet":
              text "Sheet"
        if visit.name == "first":
          column navigationKey=`${visit.id}` position="absolute" inset=0 testId="detail":
            text "Detail"
        if visit.name == "sheet":
          column navigationKey=`${visit.id}` navigationPresentation="modal" position="absolute" inset=0 testId="modal":
            text "Modal"
"#;
    let (_dir, request) = fixture(source);
    let built = build(&request);
    assert_eq!(built.exit_code, 0, "{:?}", built.findings);
    let html = fs::read_to_string(request.out.join("sheet/index.html")).unwrap();
    assert!(
        !html.contains(PANE_CLIP)
            && !html.contains("[data-route-pane][inert]{visibility:hidden}"),
        "split publication must rely on route_split paint sheet alone, never [data-route-pane][inert]: {html}"
    );
    assert!(
        html.contains("[data-route-top=false]{visibility:hidden}")
            && html.contains("[data-route-list=\"280\"][data-route-top=false]{visibility:visible"),
        "split paint sheet must preserve wide list visibility under modals: {html}"
    );
    let list_tag = html
        .split('<')
        .find(|tag| tag.contains(r#"data-testid="list""#))
        .expect("list pane tag");
    assert!(
        list_tag.contains(r#"data-route-list="280""#)
            && list_tag.contains(r#"data-route-top="false""#)
            && list_tag.contains(" inert")
            && !list_tag.contains("data-route-pane"),
        "modal-covered split list must be inert without data-route-pane: {list_tag}"
    );

    // Fragment publications disable split rendering: split properties refuse fail-closed,
    // while ordinary stacked routes in --fragment retain COVERING_CSS and data-route-pane.
    let (_frag_split_dir, mut frag_split_req) = fixture(source);
    frag_split_req.fragment = Some("host".into());
    assert_ne!(
        build(&frag_split_req).exit_code,
        0,
        "split properties in --fragment must refuse fail-closed rather than dropping visibility rules"
    );
    let stacked = source
        .replace("  home \"/\"", "  tab home \"/\"")
        .replace(
            "  notfound render=build",
            "  tab other \"/other\" render=build\n  notfound render=build",
        )
        .replace("component App:\n", "component App:\n  state count = 0\n")
        .replace(" navigationSplit=280", "")
        .replace(" navigationPresentation=\"modal\"", "");
    let (_frag_dir, mut frag_req) = fixture(&stacked);
    frag_req.fragment = Some("host".into());
    let frag_built = build(&frag_req);
    assert_eq!(frag_built.exit_code, 0, "{:?}", frag_built.findings);
    let frag_html = fs::read_to_string(frag_req.out.join("index.html")).unwrap();
    assert!(
        frag_html.contains(PANE_CLIP) && frag_html.contains("data-route-pane"),
        "stacked fragment publication must retain covering CSS and data-route-pane: {frag_html}"
    );
}

#[test]
fn s1_cold_handlerless_split_and_fragment_style_escape() {
    // 1. Handler-less cold split document reading non-href query params must still emit routeURL.
    let source = r#"routes nav:
  home "/" render=build:
    detail "/detail" render=request
component App:
  action follow(url: string):
    nav = go(nav, url)
  view:
    main navigationKey=`${top(nav).id}` navigate=follow:
      if top(nav).name == "home":
        text searchParam(top(nav), "q") testId="q"
        text top(nav).url testId="url"
        link href="/detail":
          text "Detail"
      else:
        text "Detail"
"#;
    let (_dir, request) = fixture(source);
    let result = build_with_cold_entries(&request, ColdEntries::CompareDeferred);
    assert_eq!(result.exit_code, 0, "{:?}", result.findings);
    let routes_json = fs::read_to_string(request.out.join("routes.json")).unwrap();
    assert!(
        routes_json.contains("\"routes/0.html\""),
        "handler-less query-param cold split route must emit dynamic query shell routes/0.html: {routes_json}"
    );
    let html = fs::read_to_string(request.out.join("routes/0.html")).unwrap();
    assert!(
        html.contains("routeURL(location.pathname+location.search,true)"),
        "handler-less cold split query shell must run routeURL: {html}"
    );
    // Handler-less cold split document reading top(nav).url without query_params emits routeURL in index.html.
    let (_url_dir, url_req) = fixture(
        r#"routes nav:
  home "/" render=build:
    detail "/detail" render=request
component App:
  action follow(url: string):
    nav = go(nav, url)
  view:
    main navigationKey=`${top(nav).id}` navigate=follow:
      if top(nav).name == "home":
        text top(nav).url testId="url"
        link href="/detail":
          text "Detail"
      else:
        text "Detail"
"#,
    );
    let url_res = build_with_cold_entries(&url_req, ColdEntries::CompareDeferred);
    assert_eq!(url_res.exit_code, 0, "{:?}", url_res.findings);
    let url_html = fs::read_to_string(url_req.out.join("index.html")).unwrap();
    assert!(
        url_html.contains("routeURL(location.pathname+location.search,true)"),
        "handler-less cold split document reading top(nav).url must run routeURL: {url_html}"
    );

    // 2. Cold vs. monolithic query differential for /?q=hi, /?q=a=b, and /?utm=%ZZ.
    let (_dir_mono, mono_req) = fixture(source);
    let mono = build_with_cold_entries(&mono_req, ColdEntries::Full);
    assert_eq!(mono.exit_code, 0, "{:?}", mono.findings);
    let mono_html = fs::read_to_string(mono_req.out.join("index.html")).unwrap();
    let extract_prelude = |doc: &str| {
        let script = doc
            .rsplit_once("<script>")
            .and_then(|(_, rest)| rest.split_once("</script>"))
            .map(|(body, _)| body)
            .expect("script");
        let (before, _) = script.split_once("routeURL(").unwrap();
        let (_, tail) = before.split_once("const {routeRows,").unwrap();
        let prelude = format!("const {{routeRows,{tail}");
        // Include everything up to and including `function routeURL(...){...}`.
        let (_, after_rows) = script.split_once("const {routeRows,").unwrap();
        let (fn_head, fn_rest) = after_rows.split_once("function routeURL(").unwrap();
        let mut depth = 0usize;
        let mut end = 0usize;
        for (idx, ch) in fn_rest.char_indices() {
            if ch == '{' {
                depth += 1;
            } else if ch == '}' {
                depth -= 1;
                if depth == 0 {
                    end = idx + 1;
                    break;
                }
            }
        }
        let _ = prelude;
        format!(
            "const {{routeRows,{fn_head}function routeURL({}",
            &fn_rest[..end]
        )
    };
    let cold_prelude = extract_prelude(&html);
    let mono_prelude = extract_prelude(&mono_html);
    run_bun(&format!(
        r#"
        const evalRoute = (prelude, input) => new Function(prelude + `
          const d = routeURL(${{JSON.stringify(input)}}, true);
          const entry = [0, d.row.name, d.url, '', paramNames.map(n => d.params[n] || ''), ''];
          const q = new Map(entry[2].split('?')[1]?.split('&').map(p => p.split('=').map(decodeURIComponent)) || []).get('q') || '';
          return {{ url: d.url, q }};
        `)();
        for (const [input, wantQ, wantUrl] of [
          ['/?q=hi', 'hi', '/?q=hi'],
          ['/?q=a=b', 'a=b', '/?q=a%3Db'],
          ['/?utm=%ZZ', '', '/'],
          ['/?utm=%ZZ&q=hi', 'hi', '/?q=hi'],
        ]) {{
          const c = evalRoute({cold}, input);
          const m = evalRoute({mono}, input);
          if (c.url !== m.url || c.q !== m.q || c.q !== wantQ || c.url !== wantUrl) {{
            throw Error(`cold/mono mismatch on ${{input}}: cold=${{JSON.stringify(c)}} mono=${{JSON.stringify(m)}}`);
          }}
        }}
        "#,
        cold = serde_json::to_string(&cold_prelude).unwrap(),
        mono = serde_json::to_string(&mono_prelude).unwrap(),
    ));

    // 3. SVG <use href=" JAVASCRIPT:..."> refused via SvgHref sink.
    let (_svg_dir, svg_req) = fixture(
        "component App:\n  view:\n    svg viewBox=\"0 0 10 10\":\n      use href=\" JAVASCRIPT:alert(1)\"\n",
    );
    assert_ne!(build(&svg_req).exit_code, 0);

    // 4. Scoped fragment <style> escapes </style> breakout (and apps/hello stays byte-identical).
    let (_frag_dir, mut frag_req) = fixture(
        "component App:\n  view:\n    text \"Hello\" font-family=\"'</style><script>alert(1)</script>'\"\n",
    );
    frag_req.fragment = Some("guest".into());
    let frag_res = build(&frag_req);
    assert_eq!(frag_res.exit_code, 0, "{:?}", frag_res.findings);
    let frag_html = fs::read_to_string(frag_req.out.join("index.html")).unwrap();
    assert!(
        !frag_html.contains("</style><script>alert(1)</script>"),
        "{frag_html}"
    );
    assert!(
        exact_static_web::sanitize::escape_inline_style(
            "@scope (#guest){body{content:'</style><script>alert(1)</script>'}}"
        )
        .contains("<\\2f style"),
        "fragment style escaper must neutralize </style"
    );
}
