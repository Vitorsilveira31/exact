use super::*;

const ROUTE: &str = r#"component App
  view
    main navigationKey="home" navigationBack="" width="100%" height="100%" viewport-fit="cover"
      column navigationKey="home" testId="route" position="absolute" inset=0
        header
          text "Title" role="heading" aria-level=2
        scroll flex=1
          column padding=16
            box testId="card" height=80 width="100%"
"#;

#[test]
fn a_covered_routes_content_clears_only_the_sides_it_leaves_to_the_host() {
    for (style, clear_left, clear_right) in [
        ("", true, true),
        (r#"-exact-safe-area="left""#, false, true),
        (r#"-exact-safe-area="right""#, true, false),
        (
            r#"padding-left="env(safe-area-inset-left)" padding-right="var(--exact-safe-area-inset-right)""#,
            true,
            true,
        ),
        (r#"navigationBar="none""#, true, true),
    ] {
        let source = ROUTE.replace("testId=\"route\"", &format!("testId=\"route\" {style}"));
        let (mut p, _) = barred(&source);
        for (left, right) in [(52., 0.), (0., 52.), (0., 0.)] {
            let window = Window {
                size: (900., 400.),
                cutout: [0., right, 0., left],
                ..WINDOW
            };
            assert_eq!(p.set_window(window), None);
            let frame = |name| p.host().kernel().node(id(&p, name)).unwrap().frame;
            assert_eq!((frame("route").x, frame("route").width), (0., 900.));
            let start = if clear_left { left } else { 0. };
            let end = if clear_right { right } else { 0. };
            let card = frame("card");
            assert_eq!(
                (card.x, card.width),
                (16. + start, 868. - start - end),
                "{style}, cutout {:?}",
                window.cutout
            );
        }
    }
}

#[test]
fn a_route_only_clears_the_side_band_that_reaches_its_box() {
    let source = ROUTE.replace("inset=0", "inset=0 left=80 right=24");
    let (mut p, _) = barred(&source);
    for (left, right, x, end) in [(52., 0., 96., 860.), (0., 52., 96., 832.)] {
        assert_eq!(
            p.set_window(Window {
                size: (900., 400.),
                cutout: [0., right, 0., left],
                ..WINDOW
            }),
            None
        );
        let card = p.host().kernel().node(id(&p, "card")).unwrap().frame;
        assert_eq!((card.x, card.x + card.width), (x, end));
    }
}

#[test]
fn positioning_a_route_by_its_local_inset_clears_the_band_once() {
    let source = ROUTE.replace(
        "inset=0",
        r#"inset=0 left="var(--exact-safe-area-inset-left)""#,
    );
    let (mut p, _) = barred(&source);
    assert_eq!(
        p.set_window(Window {
            size: (900., 400.),
            cutout: [0., 0., 0., 52.],
            ..WINDOW
        }),
        None
    );
    assert_eq!(p.rect_of(id(&p, "route")).unwrap().0, 52.);
    assert_eq!(p.rect_of(id(&p, "card")).unwrap().0, 68.);
}

#[test]
fn a_centered_intrinsic_route_settles_against_the_cutout() {
    let source = ROUTE
        .replace(
            "viewport-fit=",
            r#"display="flex" flex-direction="column" align-items="center" viewport-fit="#,
        )
        .replace(r#"position="absolute" inset=0"#, r#"width="max-content""#)
        .replace(
            "        scroll flex=1",
            "        box width=820 height=1\n        scroll flex=1",
        )
        .replace("column padding=16", "column");
    let (mut p, _) = barred(&source);
    assert_eq!(
        p.set_window(Window {
            size: (900., 400.),
            cutout: [0., 0., 0., 52.],
            ..WINDOW
        }),
        None
    );
    let x = p.rect_of(id(&p, "card")).unwrap().0;
    assert!((x - 52.).abs() <= 0.5, "card starts at {x}");
}

#[test]
fn a_sheet_clears_only_the_cutout_that_reaches_its_sides() {
    let source = format!("{ROUTE}      column navigationKey=\"sheet\" navigationPresentation=\"modal\" testId=\"sheet\"\n        box testId=\"child\" height=20\n")
        .replacen("navigationKey=\"home\"", "navigationKey=\"sheet\"", 1);
    let (mut p, _) = barred(&source);
    for (width, clearance) in [(600., 52.), (700., 22.), (800., 0.)] {
        assert_eq!(
            p.set_window(Window {
                size: (width, 400.),
                cutout: [0., 0., 0., 52.],
                ..WINDOW
            }),
            None
        );
        let k = p.host().kernel();
        let sheet = id(&p, "sheet");
        assert_eq!(k.local_insets(sheet).unwrap()[3], clearance);
        let child = k.node(id(&p, "child")).unwrap().frame;
        assert_eq!(child.x, clearance);
        assert_eq!(
            p.rect_of(id(&p, "child")).unwrap().0,
            (width - 640.).max(0.) / 2. + clearance
        );
    }
}

#[test]
fn a_rotation_that_only_swaps_the_cutout_repaints_the_idle_route() {
    let source = ROUTE.replace("height=80", r##"background-color="#2468ac" height=80"##);
    let (mut p, _) = barred(&source);
    let mut window = Window {
        size: (900., 400.),
        cutout: [0., 0., 0., 52.],
        ..WINDOW
    };
    assert_eq!(p.set_window(window), None);
    let left = p.frame();
    let y = p.rect_of(id(&p, "card")).unwrap().1 as u32 + 8;
    let blue = left.pixel(80, y).unwrap();
    assert_ne!(left.pixel(25, y).unwrap(), blue);
    let before = p.still().expect("the route is idle");
    window.cutout = [0., 52., 0., 0.];
    assert_eq!(p.set_window(window), None);
    assert!(p.dirty(), "a new frame is due without an input or commit");
    assert!(
        p.still().is_some_and(|now| now != before),
        "a scroll-only frame cannot move the cutout"
    );
    assert_eq!(p.frame().pixel(25, y).unwrap(), blue);
}

#[test]
fn a_covered_route_with_no_bar_clears_status_and_gesture_bars_once() {
    let base = r#"routes nav
  home "/"
    page "/page"

component App
  action open
    nav = push(nav, path("page"))
  action back
    nav = back(nav)
  view
    main viewport-fit="cover" navigationKey=`${top(nav).id}` navigationBack="back" width="100%" height="100%" position="relative"
      for e in stack(nav) key=e.id
        column navigationKey=`${e.id}` EXTRA position="absolute" inset=0 display="flex" flex-direction="column" box-sizing="border-box" testId=`route-${e.name}`
          column flex=1 testId=`body-${e.name}`
            text e.name
          button press=open height=48 testId=`bottom-${e.name}`
            text "Action"
"#;
    // Root and pushed routes with navigationBar="none" and credited top padding clear top once and clear the 24 dp bottom bar.
    let source = base.replace(
        "EXTRA",
        r#"navigationBar="none" padding-top="var(--exact-safe-area-inset-top)""#,
    );
    let (mut p, _) = barred(&source);
    let body = p.rect_of(id(&p, "body-home")).unwrap();
    let button = p.rect_of(id(&p, "bottom-home")).unwrap();
    assert_eq!(body.1, 52., "credited top inset clears status bar once");
    assert_eq!(
        button.1 + button.3,
        916. - 24.,
        "root route clears the bottom gesture bar"
    );
    // Pushed route clears the bottom bar the same way.
    tap(&mut p, "bottom-home").unwrap();
    p.tick(p.host().now() + 1000.);
    let pushed_body = p.rect_of(id(&p, "body-page")).unwrap();
    let pushed_button = p.rect_of(id(&p, "bottom-page")).unwrap();
    assert_eq!(pushed_body.1, 52.);
    assert_eq!(pushed_button.1 + pushed_button.3, 916. - 24.);
    // Keyboard resizing content drops env.bottom to 0 so the button sits directly above the keyboard.
    assert_eq!(
        p.set_window(Window {
            keyboard: [0., 0., 300., 0.],
            ..WINDOW
        }),
        None
    );
    let above_kb = p.rect_of(id(&p, "bottom-page")).unwrap();
    assert_eq!(above_kb.1 + above_kb.3, 916. - 300.);

    // Explicit padding-bottom reading the safe-area inset is credited once, never double-padded.
    let credited = base.replace(
        "EXTRA",
        r#"navigationBar="none" padding-bottom="var(--exact-safe-area-inset-bottom)""#,
    );
    let (mut p, _) = barred(&credited);
    let body = p.rect_of(id(&p, "body-home")).unwrap();
    let button = p.rect_of(id(&p, "bottom-home")).unwrap();
    assert_eq!(body.1, 52., "uncredited route clears status bar");
    assert_eq!(
        button.1 + button.3,
        916. - 24.,
        "credited bottom clears once"
    );

    // Opting out of safe-area clearance lets content reach the window edges.
    let opt_out = base.replace("EXTRA", r#"navigationBar="none" -exact-safe-area="none""#);
    let (mut p, _) = barred(&opt_out);
    assert_eq!(p.rect_of(id(&p, "body-home")).unwrap().1, 0.);
    let button = p.rect_of(id(&p, "bottom-home")).unwrap();
    assert_eq!(button.1 + button.3, 916.);

    // A transparent bar lets content flow to the top while still clearing the bottom bar.
    let transparent = base.replace("EXTRA", r#"navigationBar="transparent""#);
    let (mut p, _) = barred(&transparent);
    assert_eq!(p.rect_of(id(&p, "body-home")).unwrap().1, 0.);
    let button = p.rect_of(id(&p, "bottom-home")).unwrap();
    assert_eq!(button.1 + button.3, 916. - 24.);
}

const STACK: &str = r#"routes nav
  home "/"
    page "/page"

component App
  action open
    nav = push(nav, path("page"))
  action back
    nav = back(nav)
  view
    main FIT navigationKey=`${top(nav).id}` navigationBack="back" width="100%" height="100%" position="relative"
      for e in stack(nav) key=e.id
        column navigationKey=`${e.id}` EXTRA position="absolute" inset=0 display="flex" flex-direction="column" testId=`route-${e.name}`
          column flex=1 testId=`body-${e.name}`
            text e.name
          button press=open height=48 testId=`bottom-${e.name}`
            text "Action"
"#;

fn stack(fit: &str, extra: &str) -> Presenter<Nothing> {
    let source = STACK.replace("FIT", fit).replace("EXTRA", extra);
    barred(&source).0
}

/// The top of `name`'s box and its end, in the window.
fn span(p: &mut Presenter<Nothing>, name: &str) -> (f32, f32) {
    let target = id(p, name);
    let (_, y, _, height) = p.rect_of(target).unwrap();
    (y, y + height)
}

#[test]
fn under_auto_a_navigation_root_covers_the_window_and_its_routes_clear_the_bars() {
    let mut p = stack("", r#"navigationBar="none""#);
    assert_eq!(p.chrome().frame, [0., 0., 412., 916.]);
    let env = p.host().kernel().env();
    assert_eq!(
        [env.top, env.right, env.bottom, env.left],
        [0.; 4],
        "env() stays 0"
    );
    assert_eq!(env.root_local, Some([52., 0., 24., 0.]));
    assert_eq!(
        span(&mut p, "route-home"),
        (0., 916.),
        "the route reaches both bars"
    );
    assert_eq!(span(&mut p, "body-home").0, 52.);
    assert_eq!(span(&mut p, "bottom-home").1, 916. - 24.);
}

#[test]
fn both_fits_clear_a_route_alike() {
    for extra in [
        "",
        r#"navigationBar="none""#,
        r#"navigationBar="transparent""#,
        r#"navigationBar="none" padding-top="var(--exact-safe-area-inset-top)""#,
        r#"navigationBar="none" -exact-safe-area="top bottom""#,
        r#"navigationBar="none" -exact-safe-area="none""#,
    ] {
        let mut auto = stack("", extra);
        let mut cover = stack(r#"viewport-fit="cover""#, extra);
        for name in ["route-home", "body-home", "bottom-home"] {
            assert_eq!(
                span(&mut auto, name),
                span(&mut cover, name),
                "{extra}: {name}"
            );
        }
    }
}

#[test]
fn under_auto_a_route_opts_edges_out_of_its_clearance() {
    let mut p = stack("", r#"navigationBar="none" -exact-safe-area="top bottom""#);
    assert_eq!(
        span(&mut p, "body-home").0,
        0.,
        "the route runs under the status bar"
    );
    assert_eq!(
        span(&mut p, "bottom-home").1,
        916.,
        "and under the navigation bar"
    );
    let mut p = stack("", r#"navigationBar="none" -exact-safe-area="bottom""#);
    assert_eq!(span(&mut p, "body-home").0, 52.);
    assert_eq!(span(&mut p, "bottom-home").1, 916.);
}

#[test]
fn under_auto_a_pushed_route_clears_the_bars_and_a_keyboard_ends_it() {
    let mut p = stack("", r#"navigationBar="none""#);
    tap(&mut p, "bottom-home").unwrap();
    p.tick(p.host().now() + 1000.);
    assert_eq!(span(&mut p, "body-page").0, 52.);
    assert_eq!(span(&mut p, "bottom-page").1, 916. - 24.);
    assert_eq!(
        p.set_window(Window {
            keyboard: [0., 0., 300., 0.],
            ..WINDOW
        }),
        None
    );
    assert_eq!(span(&mut p, "bottom-page").1, 916. - 300.);
    assert_eq!(p.host().kernel().env().root_local, Some([52., 0., 0., 0.]));
}

#[test]
fn under_auto_content_beside_the_routes_keeps_clear_of_the_bars() {
    // A bar the app draws at the root's foot and a banner at its top, outside
    // every route: their backgrounds reach the window's edges and their rows
    // stay where the inset document had them.
    let overlays = r#"      row position="absolute" left=0 right=0 top=0 testId="banner"
        text "Banner" testId="banner-text"
      row position="absolute" left=0 right=0 bottom=0 PAD testId="foot"
        button height=48 testId="foot-button"
          text "Tab"
"#;
    for pad in [
        "",
        r#"padding-bottom="var(--exact-safe-area-inset-bottom)""#,
    ] {
        let source = format!("{STACK}{}", overlays.replace("PAD", pad))
            .replace("FIT", "")
            .replace("EXTRA", r#"navigationBar="none""#);
        let (mut p, _) = barred(&source);
        assert_eq!(span(&mut p, "banner").0, 0., "{pad}");
        assert_eq!(span(&mut p, "banner-text").0, 52., "{pad}");
        assert_eq!(span(&mut p, "foot").1, 916., "{pad}");
        assert_eq!(
            span(&mut p, "foot-button").1,
            916. - 24.,
            "{pad}: cleared once"
        );
    }
}

#[test]
fn under_auto_a_banner_beside_the_tab_panels_clears_the_status_bar() {
    // The panels' column holds the routes and a banner of its own, which is
    // outside every route.
    let source = r#"routes nav
  tab home "/"
  tab other "/other"

component App
  action pick(name: string)
    nav = select(nav, name)
  view
    main navigationKey=`${top(nav).id}` navigationBack="" width="100%" height="100%" position="relative"
      column position="absolute" inset=0 testId="panels"
        row position="absolute" left=0 right=0 top=0 testId="banner"
          text "Banner" testId="banner-text"
        for t in nav.tabs key=t.name
          column role="tabpanel" id=`panel-${t.name}` position="absolute" inset=0
            for e in t.stack key=e.id
              column navigationKey=`${e.id}` navigationBar="none" position="absolute" inset=0
                column flex=1 testId=`body-${e.name}`
                  text e.name
      row role="tablist" position="absolute" left=0 right=0 bottom=0
        for t in nav.tabs key=t.name
          button role="tab" aria-controls=`panel-${t.name}` aria-selected=(nav.tab == t.name) press=pick(t.name)
            text t.name
"#;
    let (mut p, _) = barred(source);
    assert_eq!(span(&mut p, "panels"), (0., 916.));
    assert_eq!(span(&mut p, "banner").0, 0.);
    assert_eq!(span(&mut p, "banner-text").0, 52.);
    assert_eq!(span(&mut p, "body-home").0, 52.);
}

#[test]
fn a_page_with_no_navigation_root_stays_inside_the_bars_under_auto() {
    let source = r#"component App
  view
    main width="100%" height="100%"
      column testId="page" height="100%"
        text "Hi"
"#;
    let (p, _) = barred(source);
    assert_eq!(p.chrome().frame, [0., 52., 412., 840.]);
    assert_eq!(p.host().kernel().env().root_local, None);
}
