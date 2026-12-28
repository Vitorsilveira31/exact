//! A box fades with everything in it, as one picture.
use super::*;

const PAGE: [u8; 3] = [0xe0, 0xf0, 0xc0];
const SIDE: usize = 100;
const TALL: usize = 50;
const ROWS: [(&str, &str); 6] = [
    (
        "overlap",
        r##"box opacity=ALPHA position="absolute" left=LEFT top=TOP width=90 height=45:
        box position="absolute" left=0 top=0 width=40 height=40 background-color="#ff0000"
        box position="absolute" left=20 top=8 width=40 height=40 background-color="#0000ff"
        text "Words" position="absolute" left=4 top=8 color="#000000"
        button press=dim aria-label="Go" appearance="none" padding=0 position="absolute" left=50 top=5 width=30 height=30 background-color="#00ff00""##,
    ),
    (
        "own paint",
        r##"box opacity=ALPHA position="absolute" left=LEFT top=TOP width=90 height=45 background-color="#ffff00" border-width=2 border-color="#ff00ff":
        text "Words" position="absolute" left=4 top=8 color="#000000"
        box position="absolute" left=60 top=30 width=40 height=18 background-color="#0000ff""##,
    ),
    (
        "clip",
        r##"box opacity=ALPHA position="absolute" left=LEFT top=TOP width=50 height=30 overflow="hidden":
        box position="absolute" left=10 top=10 width=80 height=35 background-color="#0000ff"
        box position="absolute" left=0 top=0 width=20 height=20 background-color="#ff0000""##,
    ),
    (
        "no size",
        r##"box opacity=ALPHA position="absolute" left=LEFT top=TOP width=0 height=0:
        box position="absolute" left=10 top=10 width=40 height=30 background-color="#0000ff"
        text "Words" position="absolute" left=4 top=8 color="#000000""##,
    ),
    (
        "scroll",
        r##"scroll opacity=ALPHA position="absolute" left=LEFT top=TOP width=90 height=45 background-color="#ffff00" scrollbar-width="none":
        text "Words" color="#000000"
        box width=40 height=20 background-color="#0000ff""##,
    ),
    (
        "nested",
        r##"box opacity=ALPHA position="absolute" left=LEFT top=TOP width=90 height=45:
        box testId="named" position="absolute" left=0 top=0 width=80 height=40 background-color="#ffff00":
          box opacity=0.5 position="absolute" left=10 top=5 width=60 height=30:
            box position="absolute" left=0 top=0 width=30 height=30 background-color="#ff0000"
            box position="absolute" left=10 top=0 width=30 height=30 background-color="#0000ff""##,
    ),
];

fn page() -> String {
    let mut view = String::new();
    for (row, (_, source)) in ROWS.iter().enumerate() {
        for (column, alpha) in ["0", "0.5", "1"].into_iter().enumerate() {
            let place = source
                .replace("ALPHA", alpha)
                .replace("LEFT", &(column * SIDE).to_string())
                .replace("TOP", &(row * TALL).to_string());
            view += &format!("      {place}\n");
        }
    }
    format!(
        r##"component App:
  state busy = false
  action dim:
    busy = !busy
  view:
    box width=400 height=300 background-color="#e0f0c0":
{view}"##
    )
}

pub(super) fn window() -> WindowState {
    let mut state = super::semantics::button_window(mpsc::channel().0);
    let overlay = gtk4::Overlay::new();
    state.window.set_child(Some(&overlay));
    if let Some(parent) = state.fixed.parent().and_downcast::<gtk4::Overlay>() {
        parent.set_child(None::<&Widget>);
    }
    overlay.set_child(Some(&state.ground));
    overlay.add_overlay(&state.fixed);
    state.window.set_decorated(false);
    state.window.set_default_size(400, 300);
    state.fixed.set_overflow(gtk4::Overflow::Hidden);
    state
}

/// What the window shows, as rows of red, green and blue.
pub(super) fn shot(state: &WindowState) -> impl Fn(usize, usize) -> [u8; 3] {
    let root = state.fixed.parent().unwrap();
    let (w, h) = (root.width() as usize, root.height() as usize);
    let snapshot = gtk4::Snapshot::new();
    gtk4::WidgetPaintable::new(Some(&root)).snapshot(&snapshot, w as f64, h as f64);
    let area = gtk4::graphene::Rect::new(0., 0., w as f32, h as f32);
    let node = snapshot.to_node().unwrap();
    let renderer = state.window.renderer().unwrap();
    let texture = renderer.render_texture(node, Some(&area));
    let mut pixels = vec![0; w * h * 4];
    gdk::prelude::TextureExtManual::download(&texture, &mut pixels, w * 4);
    move |x, y| {
        let at = (y * w + x) * 4;
        [pixels[at + 2], pixels[at + 1], pixels[at]]
    }
}

fn check<const MOTION: bool>() {
    let host = motion::boot(&page());
    let actions = [Action::Presented(1), Action::End];
    let frames = replies_with::<MOTION>(host, actions, Options::default());
    let mut state = window();
    for frame in frames {
        state.present(frame).unwrap();
    }
    state.window.present();
    composition::wait_for_editor_frame(&state.window);
    let seen = shot(&state);
    let mut wrong = Vec::new();
    for (row, (name, _)) in ROWS.iter().enumerate() {
        let mut drawn = 0;
        let mut worst = [(0, String::new()), (0, String::new())];
        for (x, y) in (0..TALL).flat_map(|y| (0..SIDE).map(move |x| (x, y + row * TALL))) {
            let [zero, half, full] = [0, 1, 2].map(|column| seen(x + column * SIDE, y));
            drawn += usize::from(full != PAGE);
            for channel in 0..3 {
                let mix = (u16::from(full[channel]) + u16::from(PAGE[channel])) / 2;
                let off = [
                    zero[channel].abs_diff(PAGE[channel]),
                    u16::from(half[channel]).abs_diff(mix) as u8,
                ];
                for (worst, off) in worst.iter_mut().zip(off) {
                    if off > worst.0 {
                        *worst = (off, format!("{x},{y}: {zero:x?} {half:x?} {full:x?}"));
                    }
                }
            }
        }
        assert!(drawn > 100, "{name} drew nothing at full opacity");
        for (alpha, (off, at)) in ["zero", "half"].iter().zip(worst) {
            if off > 2 {
                wrong.push(format!("{name} at {alpha} opacity is off by {off} at {at}"));
            }
        }
    }
    assert!(wrong.is_empty(), "motion {MOTION}: {wrong:#?}");
    state.window.destroy();
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_box_opacity_covers_its_contents_once() {
    check::<false>();
    check::<true>();
}

#[cfg(feature = "canvas-trial")]
#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_box_opacity_covers_a_canvas() {
    let mut host = motion::boot(
        r##"component App:
  view:
    row width=400 height=300:
      box opacity=0 width=100 height=100:
        canvas surface=plot(1) testId="zero" width=50 height=50
      box opacity=0.5 width=100 height=100:
        canvas surface=plot(1) testId="half" width=50 height=50
      box width=100 height=100:
        canvas surface=plot(1) testId="full" width=50 height=50
"##,
    );
    host.frame().unwrap();
    let raster = std::sync::Arc::new(api::Raster {
        width: 1,
        height: 1,
        rgba: vec![0x20, 0x40, 0x60, 0xff],
    });
    let photo = || raster::Photo::canvas(Some(raster.clone()));
    let canvases = ["zero", "half", "full"].map(|id| (host.find(id).unwrap(), photo()));
    let (_, controls, _) = project::<false>(
        &mut Vec::new(),
        &host.surface(),
        None,
        &Visits::default(),
        false,
        &HashMap::new(),
        Pictures {
            photos: HashMap::from(canvases),
            ..Default::default()
        },
        #[cfg(feature = "world-trial")]
        &mut Receipt::default(),
    )
    .unwrap();
    let mut state = window();
    let frame = Frame {
        controls,
        size: (400, 300),
        ..Default::default()
    };
    state.present(frame).unwrap();
    state.window.present();
    composition::wait_for_editor_frame(&state.window);
    let seen = shot(&state);
    assert_eq!(seen(225, 25), [0x20, 0x40, 0x60]);
    assert_eq!(seen(25, 25), [0; 3]);
    let half = seen(125, 25);
    let near = half.iter().zip([0x10, 0x20, 0x30]);
    assert!(near.clone().all(|(a, b)| a.abs_diff(b) < 2), "{half:x?}");
    state.window.destroy();
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_closed_transparent_section_shows_nothing() {
    let host = motion::boot(
        r##"component App:
  view:
    box width=400 height=300 background-color="#e0f0c0":
      box opacity=0 height=0 overflow="hidden":
        text "Closed section" color="#000000"
      scroll opacity=0 height=0:
        text "Closed list" color="#000000"
"##,
    );
    let mut state = window();
    for frame in replies(host, [Action::Presented(1), Action::End]) {
        state.present(frame).unwrap();
    }
    state.window.present();
    composition::wait_for_editor_frame(&state.window);
    let seen = shot(&state);
    let inked = (0..60).flat_map(|y| (0..200).map(move |x| (x, y)));
    assert_eq!(inked.filter(|&(x, y)| seen(x, y) != PAGE).count(), 0);
    state.window.destroy();
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_form_that_dims_keeps_its_field_and_focus() {
    for (style, dims) in [
        ("", "opacity=(busy ? 0.5 : 1)"),
        ("style Dim:\n  opacity=0.5\n\n", "style=[busy ? Dim : none]"),
    ] {
        dimmed_form(style, dims);
    }
}

fn dimmed_form(style: &str, dims: &str) {
    let source = r##"component App:
  state busy = false
  state name = "Ada"
  action edit(next: string):
    name = next
  action dim:
    busy = !busy
  view:
    column width=400 height=300:
      button "Dim" testId="dim" press=dim
      box DIMS:
        input testId="name" aria-label="Name" value=name input=edit
"##;
    let host = motion::boot(&format!("{style}{}", source.replace("DIMS", dims)));
    let [field, dim] = ["name", "dim"].map(|id| target(&host, id));
    let actions = [
        Action::Presented(1),
        Action::Press(dim),
        Action::Presented(2),
        Action::Press(dim),
        Action::End,
    ];
    let mut frames = replies(host, actions).into_iter();
    let mut state = window();
    state.present(frames.next().unwrap()).unwrap();
    state.window.present();
    let entry = state.widgets[&field].widget.clone();
    entry.grab_focus();
    let draft = entry.downcast_ref::<gtk4::Editable>().unwrap();
    draft.set_position(-1);
    draft.insert_text(" Lovelace", &mut 3);
    composition::wait_for_editor_frame(&state.window);
    let focus = || gtk4::prelude::GtkWindowExt::focus(&state.window.clone());
    let held = focus().expect("the field has the focus");
    let mut shown = Vec::new();
    for frame in frames {
        state.present(frame).unwrap();
        assert!(
            state.widgets[&field].widget == entry,
            "{dims}: the field was rebuilt"
        );
        assert_eq!(draft.text(), "Ada Lovelace");
        assert_eq!(
            gtk4::prelude::GtkWindowExt::focus(&state.window),
            Some(held.clone())
        );
        shown.push(entry.parent().unwrap().opacity());
    }
    assert!((shown[0] - 0.5).abs() < 0.01 && shown[1] == 1., "{shown:?}");
    state.window.destroy();
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_faded_icon_keeps_its_widget() {
    let host = motion::boot(
        r##"component App:
  state step = 0
  action go:
    step = step + 1
  view:
    column width=400 height=300:
      button "{step}" testId="go" press=go
      image "symbol:home" testId="fixed" width=20 height=20 opacity=0.5
      image "symbol:home" testId="varies" width=20 height=20 opacity=(step == 1 ? 0.5 : 1)
"##,
    );
    let icons = ["fixed", "varies"].map(|id| target(&host, id));
    let go = target(&host, "go");
    let actions = [Action::Presented(1), Action::Press(go), Action::End];
    let mut frames = replies_with::<true>(host, actions, Options::default()).into_iter();
    let mut state = window();
    state.present(frames.next().unwrap()).unwrap();
    let first = icons.map(|icon| state.widgets[&icon].widget.clone());
    let mut frames = frames.peekable();
    assert!(frames.peek().is_some());
    for frame in frames {
        state.present(frame).unwrap();
        assert!(icons.map(|icon| state.widgets[&icon].widget.clone()) == first);
    }
    assert!(first.iter().all(|icon| (icon.opacity() - 0.5).abs() < 0.01));
    state.window.destroy();
}
