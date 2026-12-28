use super::*;

fn controls<const N: usize>(source: &str, ids: [&str; N]) -> [Control; N] {
    let plan = contract::compile(source).unwrap();
    let provider = ();
    let host = Host::boot(plan, "/", (), provider, (240, 240)).unwrap();
    let targets = ids.map(|id| target(&host, id));
    let frames = replies(host, [Action::End]);
    let mut all = frames.into_iter().next().unwrap().controls;
    targets.map(|target| {
        let at = all.iter().position(|c| c.target == target).unwrap();
        all.swap_remove(at)
    })
}

#[test]
fn seeded_hidden_text_gives_a_caption_neither_words_nor_style() {
    let [plain, first, item, strong] = controls(
        r##"component App:
  state n = 0
  action advance:
    n = n + 1
  view:
    column:
      button press=advance testId="plain":
        text "Save"
      button press=advance testId="first":
        text "Cancel" color="#ff0000" display="none"
        text "Save"
      button press=advance role="menuitem" testId="item":
        text "a draft" color="#ff0000" display="none"
        text "Save"
      button press=advance role="menuitem" testId="strong":
        text "a draft" display="none"
        text:
          strong "Sizes"
        text "›" aria-hidden=true
"##,
        ["plain", "first", "item", "strong"],
    );
    let names = [&plain, &first, &item, &strong].map(|c| &*c.name);
    assert_eq!(names, ["Save", "Save", "Save", "Sizes"]);
    assert_eq!((&*item.title, &*plain.title), ("Save", "Save"));
    assert!(item.runs == plain.runs && item.ink == plain.ink);
    assert_eq!(first.ink, plain.ink);
}

/// The spans and sizes of these lines, measured with Pango, and the layouts that it draws.
#[cfg(feature = "wayland-desktop")]
fn drawn(lines: &[String]) -> Vec<(f32, f32, pango::Layout)> {
    let font = || text::Font {
        row: 22.,
        edges: 0.,
        slider: 0.,
        round: true,
        theme: Some(pango::FontDescription::from_string("Sans 11")),
    };
    let source = format!(
        "component App:\n  view:\n    column align-items=\"start\":\n{}",
        lines.concat()
    );
    let plan = contract::compile(&source).unwrap();
    let start = work::<false, _, _>(plan, false, HashMap::new(), |_| {
        Ok((api::Images::default(), (), ()))
    });
    let actions = [Action::Size(400, 240), Action::End];
    let frames = worker_frames(Options::default(), actions, |channels| {
        start(font(), channels)
    });
    let context = pangocairo::FontMap::default().create_context();
    context.set_font_description(font().theme.as_ref());
    let frame = frames.unwrap().into_iter().next().unwrap();
    let lines = frame.controls.iter().filter(|c| !c.title.is_empty());
    lines
        .map(|c| {
            let layout = pango::Layout::new(&context);
            layout.set_attributes(Some(&text::attrs(c)));
            layout.set_text(&c.title);
            let (_, face) = text::fit(&layout, c, c.span);
            (c.span, face.size, layout)
        })
        .collect()
}

#[cfg(feature = "wayland-desktop")]
#[test]
fn a_line_that_fits_its_box_is_not_cut_off() {
    let line = |width: &str, limit: u32| {
        format!("      text \"Wednesday 25 December\" {width} font-size=20 white-space=\"nowrap\" text-overflow=\"ellipsis\" text-fit=\"shrink {limit}%\"\n")
    };
    let drawn = |lines: &[String]| -> Vec<_> {
        let lines = drawn(lines).into_iter();
        lines
            .map(|(span, size, l)| (span, size, l.is_ellipsized()))
            .collect()
    };
    let [(own, 20., false)] = drawn(&[line("", 25)])[..] else {
        panic!("the line shrank in a box of its own width")
    };
    // A box can end 1/64 px before the line it was made for.
    let near = drawn(&[line(&format!("width={}", own - 1. / 64.), 25)]);
    assert_eq!(near, [(own - 1. / 64., 20., false)]);
    for units in [6399., 6400., 6401., 6431.] {
        let width = format!("width={}", units / 64.);
        let [fits, limit] = drawn(&[line(&width, 25), line(&width, 90)])[..] else {
            panic!("two lines")
        };
        assert!(fits.1 < 18. && !fits.2, "{width}: {fits:?}");
        assert_eq!((limit.1, limit.2), (18., true), "{width}");
    }
}

#[cfg(feature = "wayland-desktop")]
#[test]
fn a_line_cut_in_its_middle_keeps_its_ending() {
    let name = "https://example.org/courses/2026/autumn/lesson-01.pdf";
    let line = |cut: &str, width: u32| {
        format!("      text \"{name}\" width={width} white-space=\"nowrap\" overflow=\"hidden\" text-overflow=\"{cut}\"\n")
    };
    // The letters under an ellipsis share its width.
    let ending = |layout: &pango::Layout| {
        let x = |index: usize| layout.index_to_pos(index as i32).x();
        x(name.len()) - x(name.len() - "01.pdf".len())
    };
    let [(_, _, whole)] = &drawn(&[line("-exact-middle", 900)])[..] else {
        panic!("one line")
    };
    assert!(!whole.is_ellipsized());
    for width in [280, 200] {
        let lines = drawn(&[line("-exact-middle", width), line("ellipsis", width)]);
        let [(_, _, middle), (_, _, end)] = &lines[..] else {
            panic!("two lines")
        };
        assert!(middle.is_ellipsized() && end.is_ellipsized());
        assert_eq!(middle.text(), name);
        assert_eq!(ending(middle), ending(whole), "{width}");
        assert!(ending(end) < ending(whole) / 2, "{width}");
    }
}

#[cfg(feature = "wayland-desktop")]
#[test]
fn only_an_authored_ellipsis_cuts_a_line_and_the_rest_runs_on() {
    let line = |styles: &str| {
        format!("      text \"Wednesday 25 December\" width=100 white-space=\"nowrap\" {styles}\n")
    };
    let lines = drawn(&[line(""), line("text-overflow=\"ellipsis\"")]);
    let [(span, _, on), (_, _, cut)] = &lines[..] else {
        panic!("two lines")
    };
    assert!(!on.is_ellipsized() && cut.is_ellipsized());
    assert_eq!((on.line_count(), cut.line_count()), (1, 1));
    // A line that runs on starts where its box does, also when it is aligned to the middle.
    let place = |rtl| {
        let mut face = exact_core_engine::ParagraphFacts::default();
        face.rtl = Some(rtl);
        let placed = crate::shaped::Caption::lay(on.copy(), (0.5, &face), *span, [0.; 4], 20, 0.);
        placed.lines[0].1
    };
    let over = f64::from(*span) - f64::from(on.size().0) / f64::from(pango::SCALE);
    assert_eq!((place(false), place(true)), (0., over.round()));
}

#[gtk4::test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn seeded_button_release_in_a_scrolled_window() {
    let source = r#"component App
  state log = ""
  action pick(e: MouseEvent)
    log = `${e.clientX} ${e.clientY} ${round(e.offsetX)} ${round(e.offsetY)} ${e.shiftKey} ${e.detail}`
  view
    column
      button "Press" testId="pick" appearance="none" width=120 height=60 press=pick
      text log testId="log"
"#;
    let menu = source.replace("press=pick", "press=pick popovertarget=\"menu\"")
        + r#"      column id="menu" popover="auto" role="menu" position="absolute"
        button "Item" role="menuitem" popovertarget="menu" popovertargetaction="hide"
"#;
    for source in [source, &menu] {
        let [c] = controls(source, ["pick"]);
        assert_eq!(c.menu.is_some(), source == menu);
        let mut host: Host =
            Host::boot(contract::compile(source).unwrap(), "/", (), (), (240, 160)).unwrap();
        host.frame().unwrap();
        for (n, action) in (1..).zip(double_click(&c)) {
            Backend::input(&mut host, action).unwrap();
            host.frame().unwrap();
            assert_eq!(host.text("log"), Some(format!("65 50 25 20 true {n}")));
        }
    }
    #[cfg(all(feature = "commands", feature = "origin"))]
    {
        let link = source.replace("button \"Press\"", "link \"Press\" href=\"/\"");
        let [mut c] = controls(&link, ["pick"]);
        c.link = origin::links::Link::read(&c.meta, 1);
        for (n, action) in (1..).zip(double_click(&c)) {
            let Action::Link(_, request) = action else {
                panic!("the link sent another action")
            };
            let release = request.release.expect("the link dropped its release");
            assert_eq!((release.client, release.detail), ([65., 50.], n));
        }
    }
}

/// The actions two Shift clicks send at (25, 20) in the button, in a window scrolled by 80.
fn double_click(c: &Control) -> [Action; 2] {
    let (tx, rx) = mpsc::channel();
    let mut button = Native::bind(
        c,
        tx,
        Rc::new(Cell::new(0)),
        &Default::default(),
        None,
        #[cfg(feature = "providers")]
        &views::Registry::default(),
    )
    .unwrap();
    button.apply(c, 0, &mut Default::default());
    let fixed = Fixed::new();
    fixed.set_size_request(240, 500);
    fixed.put(&button.widget, 40., 110.);
    let body = gtk4::ScrolledWindow::builder().child(&fixed).build();
    let root = gtk4::Overlay::new();
    root.set_child(Some(&body));
    let title = format!("Press-{}", std::process::id());
    let window = Window::builder()
        .title(&title)
        .child(&root)
        .default_width(260)
        .default_height(160)
        .build();
    window.set_titlebar(Some(&gtk4::HeaderBar::new()));
    window.present();
    composition::wait_for_editor_frame(&window);
    body.vadjustment().set_value(80.);
    composition::wait_for_editor_frame(&window);
    let bounds = root.compute_bounds(&window).unwrap();
    let (dx, dy) = window.surface_transform();
    let x = (dx as i32 + bounds.x() as i32 + 65).to_string();
    let y = (dy as i32 + bounds.y() as i32 + 50).to_string();
    assert!(std::process::Command::new("xdotool")
        .args(["search", "--onlyvisible", "--name", &title])
        .args(["mousemove", "--window", "%1", &x, &y])
        .args(["keydown", "Shift"])
        .args(["click", "--repeat", "2", "--delay", "80", "1"])
        .args(["keyup", "Shift"])
        .status()
        .unwrap()
        .success());
    let actions = [1, 2].map(|n| {
        let until = Instant::now() + Duration::from_secs(5);
        loop {
            if let Ok(a) = rx.try_recv() {
                break a;
            }
            assert!(Instant::now() < until, "missing click {n}");
            composition::wait_for_editor_frame(&window);
        }
    });
    window.close();
    actions
}

/// Each text and button of a page, with the attributes that its label draws.
fn decorated(view: &str) -> (Vec<Control>, Vec<String>, usize) {
    let plan = contract::compile(&format!("component App:\n  view:\n    column:\n{view}")).unwrap();
    let mut host: Host =
        Host::boot_product(plan, "/", (), (), (300, 200), api::desktop_links()).unwrap();
    host.frame().unwrap();
    let surface = host.surface();
    let rows = surface.view.snapshot.rows::<exact_scene::TextLineInk>();
    let rows = rows.iter().count();
    let (_, mut controls, _) = project::<false>(
        &mut Vec::new(),
        &surface,
        None,
        &Visits::default(),
        false,
        &HashMap::new(),
        Pictures::default(),
        #[cfg(feature = "world-trial")]
        &mut Receipt::default(),
    )
    .unwrap();
    controls.retain(|c| !c.title.is_empty());
    let lines = |c: &Control| {
        let attrs = text::attrs(c).attributes().into_iter();
        let lines = attrs.filter(|a| {
            use pango::AttrType::{Strikethrough, StrikethroughColor, Underline, UnderlineColor};
            matches!(
                a.type_(),
                Underline | UnderlineColor | Strikethrough | StrikethroughColor
            )
        });
        let named = lines.map(|a| {
            let colour = a.downcast_ref::<pango::AttrColor>();
            let colour = colour.map_or(String::new(), |a| format!(" {}", a.color()));
            format!(
                "{:?}{colour} {}..{}",
                a.type_(),
                a.start_index(),
                a.end_index()
            )
        });
        named.collect::<Vec<_>>().join(", ")
    };
    let lines = controls.iter().map(lines).collect();
    (controls, lines, rows)
}

#[test]
fn only_an_app_that_colours_a_line_keeps_its_colour() {
    let nested = |ink: &str| {
        format!(
            "      text text-decoration=\"underline{ink}\":\n        text \"Read \"\n        text \"terms\" text-decoration=\"line-through\"\n      button:\n        text \"Buy\" text-decoration=\"underline{ink}\"\n"
        )
    };
    let (controls, lines, rows) = decorated(&nested(""));
    assert_eq!(rows, 0);
    let under = "Underline 0..5, Underline 5..10, Strikethrough 5..10";
    assert_eq!(lines, [under, "Underline 0..3"]);
    assert!(controls.iter().all(|c| c.inner.is_none()));
    assert!(controls
        .iter()
        .flat_map(|c| &c.runs)
        .all(|run| run.decoration < text::COLOURED));
    // A colour in the run would make each one larger.
    assert_eq!(std::mem::size_of::<text::Run>(), 56);

    let (controls, lines, rows) = decorated(&nested(" #00ff00"));
    assert_ne!(rows, 0);
    let green = "UnderlineColor #0000ffff0000";
    let text = format!(
        "Underline 0..5, {green} 0..5, Underline 5..10, Strikethrough 5..10, {green} 5..10"
    );
    assert_eq!(lines, [text, format!("Underline 0..3, {green} 0..3")]);
    assert!(controls.iter().all(|c| inline::parts(c).is_none()));
}
