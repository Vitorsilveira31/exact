#[path = "again_tests.rs"]
mod again_tests;
#[path = "gradient_tests.rs"]
mod gradients;
#[path = "parts_tests.rs"]
mod parts;
#[path = "picture_tests.rs"]
mod pictures;
#[path = "shadow_tests.rs"]
mod shadows;
#[path = "tiles_tests.rs"]
mod tiles;
#[path = "whole_tests.rs"]
mod whole;

use crate::{
    atlas::{Atlas, MaskKey},
    lower::placed,
    *,
};
use exact_gpu_device::*;
use exact_layout::{
    BidiLevel, FeatureSetId, FontId, FontStyle, Lang, Script, ShapeRequest, Shaper,
};
use exact_painted::{Clip, Clipper, Decor, Drawing, Faded, Figure};
use exact_scene::{
    Paint, Role, TextColour,
    exgl::{ExglDocument, ExglGlyph, ExglLine, ExglRun},
};
use exact_uniform_text::BundledShaper;
use std::sync::Arc;

pub(crate) fn boxed(paint: Paint) -> Drawing {
    Drawing {
        node: 7,
        rectangle: (10., 20., 100., 40.),
        paint: Some(paint),
        patterns: 0,
        decor: None,
        text: None,
        glyphs: None,
        font: None,
        heading: None,
        colour: None,
        figure: None,
        drawn_by_role: None,
        unread: None,
        clip: Clip::Unclipped,
        within: None,
        faded: None,
    }
}

fn filled() -> Paint {
    Paint {
        background_light: 0x11223344,
        background_dark: 0x55667788,
        ..Paint::default()
    }
}

/// Uniform borders of one colour.
fn bordered(width: f32) -> Paint {
    let colour = 0x000000ff;
    Paint {
        top: width,
        right: width,
        bottom: width,
        left: width,
        top_light: colour,
        right_light: colour,
        bottom_light: colour,
        left_light: colour,
        ..Paint::default()
    }
}

fn one(drawing: Drawing, scheme: Scheme) -> Quad {
    match lower(
        &[drawing],
        &[],
        &Pictures::default(),
        &Vectors::default(),
        scheme,
        2.,
    )
    .unwrap()
    .items[..]
    {
        [Item::Quad(quad)] => quad,
        ref items => panic!("not one box: {items:?}"),
    }
}

/// `text` on one line with its baseline 30 below the box's top, as the engine publishes it.
pub(crate) fn written(text: &str, style: &FontStyle) -> Drawing {
    let mut shaper = BundledShaper::default();
    let font = shaper.fallback(text, style, Lang(0))[0].1;
    let run = shaper.shape(&ShapeRequest {
        paragraph: text,
        shared: None,
        target: 0..text.len(),
        context: 0..text.len(),
        font,
        features: FeatureSetId(0),
        level: BidiLevel(0),
        script: Script(0),
        lang: Lang(0),
    });
    let mut x = 0.;
    let glyphs = run.glyphs.iter().map(|glyph| {
        let at = x;
        x += glyph.advance;
        ExglGlyph {
            gid: glyph.id as u16,
            x: at + glyph.x_offset,
            y: 30. - glyph.y_offset,
            advance: glyph.advance,
            source_start: glyph.cluster,
            ..ExglGlyph::default()
        }
    });
    let run = ExglRun {
        face_index: font.0,
        size_bits: font.size().to_bits(),
        glyphs: glyphs.collect(),
        ..ExglRun::default()
    };
    Drawing {
        text: Some(text.into()),
        glyphs: Some(Box::new(ExglDocument {
            source_text: text.into(),
            lines: vec![ExglLine {
                runs: vec![run],
                ..ExglLine::default()
            }],
            ..ExglDocument::default()
        })),
        ..boxed(Paint::default())
    }
}

pub(crate) fn run(drawing: &mut Drawing) -> &mut ExglRun {
    &mut drawing.glyphs.as_mut().unwrap().lines[0].runs[0]
}

fn glyphs(drawing: Drawing, scheme: Scheme, scale: f32) -> Vec<Glyph> {
    let glyph = |item| match item {
        Item::Glyph(glyph) => glyph,
        other => panic!("no glyph: {other:?}"),
    };
    let page = lower(
        &[drawing],
        &[],
        &Pictures::default(),
        &Vectors::default(),
        scheme,
        scale,
    )
    .unwrap();
    page.items.into_iter().map(glyph).collect()
}

#[test]
fn a_glyph_stands_on_a_quarter_pixel_across_and_a_whole_one_down() {
    let mut text = written("I", &FontStyle::default());
    run(&mut text).glyphs[0].x = 0.4;
    run(&mut text).glyphs[0].y = 30.3;
    let [glyph] = glyphs(text, Scheme::Light, 2.)[..] else {
        panic!("not one glyph")
    };
    // 20.8 across is nearest 20 and three quarters, and 100.6 down is nearest 101.
    assert_eq!((glyph.origin, glyph.key.quarter), ([20, 101], 3));
}

#[test]
fn a_text_is_in_its_own_colour_or_in_its_schemes() {
    let text = |scheme| glyphs(written("I", &FontStyle::default()), scheme, 1.)[0].colour;
    assert_eq!(text(Scheme::Light), [0, 0, 0, 255]);
    assert_eq!(text(Scheme::Dark), [255; 4]);
    let mut text = written("I", &FontStyle::default());
    text.colour = Some(TextColour::new(7, 0x112233ff, 0x445566ff));
    assert_eq!(
        glyphs(text.clone(), Scheme::Dark, 1.)[0].colour,
        [0x44, 0x55, 0x66, 0xff]
    );
    run(&mut text).color_rgba = 0x778899ff;
    assert_eq!(
        glyphs(text, Scheme::Dark, 1.)[0].colour,
        [0x77, 0x88, 0x99, 0xff]
    );
}

#[test]
fn a_line_through_text_spans_it_on_whole_pixels_over_its_letters() {
    // Chrome's lines are 1, 1, 2 and 3 device pixels thick at these sizes and scales.
    for (size, scale, thickness) in [(13., 1., 1.), (8., 1., 1.), (13., 2., 2.), (17., 2., 3.)] {
        let style = FontStyle {
            size,
            ..FontStyle::default()
        };
        let mut struck = written("$158", &style);
        run(&mut struck).decorations = 2;
        let end = run(&mut struck).glyphs[3];
        let page = lower(
            &[struck],
            &[],
            &Pictures::default(),
            &Vectors::default(),
            Scheme::Light,
            scale,
        )
        .unwrap();
        let [.., Item::Glyph(_), Item::Quad(line)] = page.items[..] else {
            panic!("no line last: {:?}", page.items)
        };
        let [left, top, right, bottom] = line.outer.edges;
        assert_eq!(
            (left, right),
            (10. * scale, (10. + (end.x + end.advance)) * scale)
        );
        assert_eq!((top.fract(), bottom - top), (0., thickness));
        let middle = 50. * scale - (top + bottom) / 2.;
        assert!((middle - size * scale * 0.323).abs() <= 0.75, "{middle}");
    }
}

#[test]
fn a_box_is_in_device_pixels_and_in_its_schemes_colour() {
    let light = one(boxed(filled()), Scheme::Light);
    assert_eq!(light.outer.edges, [20., 40., 220., 120.]);
    assert_eq!(light.colour, [0x11, 0x22, 0x33, 0x44]);
    assert_eq!(
        one(boxed(filled()), Scheme::Dark).colour,
        [0x55, 0x66, 0x77, 0x88]
    );
}

#[test]
fn radii_that_overlap_are_reduced_together() {
    // CSS Backgrounds 3 §5.5: 60 and 20 on a side of 40 halve, and so does every radius.
    let paint = Paint {
        top_left_x: 10.,
        top_left_y: 60.,
        bottom_left_y: 20.,
        ..filled()
    };
    let corners = one(boxed(paint), Scheme::Light).outer.corners;
    assert_eq!(
        (corners.x, corners.y),
        ([10., 0., 0., 0.], [60., 0., 0., 20.])
    );
}

#[test]
fn a_borders_inner_radii_are_less_its_widths() {
    let paint = Paint {
        top_left_x: 9.,
        top_left_y: 3.,
        ..bordered(4.)
    };
    let hole = one(boxed(paint), Scheme::Light).hole;
    assert_eq!(hole.edges, [28., 48., 212., 112.]);
    assert_eq!((hole.corners.x[0], hole.corners.y[0]), (10., 0.));
}

#[test]
fn borders_wider_than_the_box_leave_no_hole() {
    let hole = one(boxed(bordered(30.)), Scheme::Light).hole;
    assert_eq!(hole.edges[3] - hole.edges[1], 0.);
}

#[test]
fn seeded_undrawn_parts_are_refused_by_name() {
    let refused = |change: &dyn Fn(&mut Drawing), part: &str| {
        let mut drawing = boxed(bordered(4.));
        change(&mut drawing);
        let why = lower(
            &[drawing],
            &[],
            &Pictures::default(),
            &Vectors::default(),
            Scheme::Light,
            1.,
        )
        .unwrap_err();
        assert!(
            why.starts_with("node 7: ") && why.contains(part) && why.contains("fix: "),
            "{why}"
        );
    };
    refused(&|d| d.text = Some("Hello".into()), "text");
    refused(&|d| d.patterns = 1, "dashed");
    refused(&|d| d.clip = Clip::Unspecified, "clip");
    refused(
        &|d| d.paint.as_mut().unwrap().left_light = 0xff0000ff,
        "differ in colour",
    );
    let control = exact_painted::RoleDrawing {
        role: Role::Checkbox,
        flags: 0,
    };
    refused(&|d| d.drawn_by_role = Some(control), "control");
    refused(&|d| d.unread = Some("a shadow"), "a shadow");
    let style = |font: FontId, size| FontStyle {
        font,
        size,
        ..FontStyle::default()
    };
    for (font, part) in [
        (FontId::generic(2, true), "italics"),
        (FontId::generic(1, false), "serif"),
        (FontId::custom_stack(8, false), "own font"),
    ] {
        refused(
            &|d| d.clone_from(&written("Hello", &style(font, 16.))),
            part,
        );
    }
    let upright = style(FontId(0), 16.);
    refused(&|d| d.clone_from(&written("a 字", &upright)), "'字'");
    refused(
        &|d| d.clone_from(&written("I", &style(FontId(0), 600.))),
        "taller",
    );
    let lined = |d: &mut Drawing| {
        *d = written("Hello", &upright);
        run(d).decorations = 4;
    };
    refused(&lined, "a line of another kind");
    let shows = |change: fn(&mut exact_painted::Picture)| {
        move |d: &mut Drawing| {
            let mut picture = pictures::shown(1);
            change(&mut picture);
            d.figure = Some(Box::new(Figure::Picture(picture)));
        }
    };
    refused(&shows(|p| p.kind = 2), "a symbol");
    refused(&shows(|p| p.tinted = true), "tinted");
    refused(&shows(|p| p.extend = 1), "beyond its box");
    refused(&shows(|p| p.fit = 6), "unknown way");
}

struct Host {
    table: ResourceTable,
    renderer: Renderer,
}

impl Host {
    const VIEW: Handle<TextureView> = Handle::new(90, 1);

    fn new() -> Self {
        let mut table = ResourceTable::new(1, Capabilities::default());
        let size = Size {
            width: 64,
            height: 64,
        };
        let texture = Handle::new(90, 1);
        let target = TextureDesc {
            size,
            format: Format::Rgba8Unorm,
            usage: TextureUsage::RENDER_ATTACHMENT,
            samples: SampleCount::One,
            layers: 0,
        };
        let commands = vec![
            Command::CreateTexture(texture, target),
            Command::CreateTextureView(Self::VIEW, texture),
        ];
        table.commit(
            validate(
                &Frame {
                    commands,
                    bytes: vec![],
                },
                &table,
            )
            .unwrap(),
        );
        Self {
            table,
            renderer: Renderer::new(ShaderKey([0; 32]), Format::Rgba8Unorm, 1),
        }
    }

    /// Shows `count` boxes and draws them.
    fn boxes(&mut self, count: usize) -> Frame {
        let item = Item::Quad(one(boxed(filled()), Scheme::Light));
        self.show(&page(vec![item; count]), 0)
    }

    fn show(&mut self, page: &Page, scrolled: i32) -> Frame {
        self.renderer.show(page).unwrap();
        self.draw(scrolled)
    }

    /// Draws the page with node 5's content moved down, in a frame the device layer accepts.
    fn draw(&mut self, scrolled: i32) -> Frame {
        let size = Size {
            width: 64,
            height: 64,
        };
        let by = |node| [0, if node == 5 { scrolled } else { 0 }];
        let frame = self.renderer.draw(Self::VIEW, size, [255; 3], by);
        self.table
            .commit(validate_native(&frame, &self.table, |_, _| Ok(())).unwrap());
        frame
    }
}

/// `items` in one group that the window does not clip.
fn page(items: Vec<Item>) -> Page {
    let groups = lower(
        &[],
        &[],
        &Pictures::default(),
        &Vectors::default(),
        Scheme::Light,
        1.,
    )
    .unwrap()
    .groups;
    let fades = vec![];
    Page {
        items,
        groups,
        fades,
        apart: vec![],
        lacks: vec![],
    }
}

/// `count` boxes 40 high, one below another, in a scroller 64 high.
fn list(count: usize) -> Page {
    let row = |at| Drawing {
        rectangle: (0., at as f32 * 40., 64., 40.),
        within: Some(5),
        ..boxed(filled())
    };
    let rows: Vec<_> = (0..count).map(row).collect();
    let scroller = Clipper {
        node: 5,
        within: None,
        clip: (0., 0., 64., 64.),
        content: Some((64., count as f32 * 40.)),
    };
    lower(
        &rows,
        &[scroller],
        &Pictures::default(),
        &Vectors::default(),
        Scheme::Light,
        1.,
    )
    .unwrap()
}

fn count(frame: &Frame, what: impl Fn(&Command) -> bool) -> usize {
    frame
        .commands
        .iter()
        .filter(|command| what(command))
        .count()
}

/// The bytes of each buffer write.
fn writes(frame: &Frame) -> Vec<u32> {
    let write = |command: &Command| match command {
        Command::WriteBuffer { bytes, .. } => Some(bytes.length),
        _ => None,
    };
    frame.commands.iter().filter_map(write).collect()
}

/// The instances of the page that each draw shows. Every device draws from the first instance
/// of a buffer, and not every one from another.
fn drawn(frame: &Frame) -> Vec<(u32, u32)> {
    let mut first = 0;
    let draw = |command: &Command| match command {
        Command::SetVertexBuffer(_, _, offset, _) => {
            first = *offset as u32 / 108;
            None
        }
        Command::Draw(_, instances) => {
            assert_eq!(instances.start, 0, "a draw from another instance");
            Some((first, first + instances.end))
        }
        _ => None,
    };
    frame.commands.iter().filter_map(draw).collect()
}

#[test]
fn a_page_shown_again_makes_nothing_and_draws_once() {
    for quads in [10, 1000] {
        let mut host = Host::new();
        host.boxes(quads);
        let frame = host.boxes(quads);
        assert_eq!(writes(&frame), [quads as u32 * 108]);
        assert_eq!(drawn(&frame), [(0, quads as u32)]);
        assert_eq!(frame.commands.len(), 7);
    }
}

#[test]
fn a_scroll_writes_one_group_and_no_instance() {
    for rows in [10, 10_000] {
        let mut host = Host::new();
        host.show(&list(rows), 0);
        let frame = host.draw(-7);
        // The scroller's offset. Its clip, the viewport and the page's own group stay.
        assert_eq!(writes(&frame), [16]);
        assert_eq!(frame.bytes.len(), 16);
        assert_eq!(writes(&host.draw(-7)), []);
    }
}

#[test]
fn only_what_reaches_the_screen_is_drawn() {
    let mut host = Host::new();
    host.show(&list(1000), 0);
    for (scrolled, near) in [(0, 0), (-20_000, 500), (-39_900, 998)] {
        let frame = host.draw(scrolled);
        let [(start, end)] = drawn(&frame)[..] else {
            panic!("not one range: {:?}", drawn(&frame))
        };
        assert!(
            (start..end).contains(&near) && end - start <= 128,
            "{start}..{end}"
        );
    }
    assert_eq!(drawn(&host.draw(100)), []);
}

#[test]
fn a_box_that_covers_the_screen_becomes_the_clear_colour() {
    const BLUE: [u8; 4] = [0, 0, 255, 255];
    let small = one(boxed(filled()), Scheme::Light);
    let cover = Quad {
        outer: Shape {
            edges: [0., -1., 64., 65.],
            ..Shape::default()
        },
        hole: Shape::default(),
        group: 1,
        colour: BLUE,
    };
    let changed = |change: fn(&mut Quad)| {
        let mut quad = cover;
        change(&mut quad);
        quad
    };
    // The first instance that is drawn, and the colour.
    let hidden = (2, [0., 0., 1.]);
    let shown = (0, [1.; 3]);
    for (cover, scrolled, expected) in [
        (cover, 0, &hidden),
        (cover, 1, &hidden),
        (cover, 2, &shown),
        (changed(|quad| quad.colour[3] = 254), 0, &shown),
        (changed(|quad| quad.outer.edges[2] = 63.5), 0, &shown),
        (changed(|quad| quad.outer.corners.x[2] = 1.), 0, &shown),
        (
            changed(|quad| quad.hole.edges = [9., 9., 10., 10.]),
            0,
            &shown,
        ),
    ] {
        let mut host = Host::new();
        let page = Page {
            items: [small, cover, small].map(Item::Quad).to_vec(),
            ..list(2)
        };
        let frame = host.show(&page, scrolled);
        let clear = frame.commands.iter().find_map(|command| match command {
            Command::BeginRenderPass(pass) => match pass.colors[0].load {
                ColorLoad::Clear([red, green, blue, _]) => {
                    Some([red, green, blue].map(|channel| channel.value()))
                }
                _ => None,
            },
            _ => None,
        });
        assert_eq!(
            (drawn(&frame)[0].0, clear.unwrap()),
            *expected,
            "{cover:?} {scrolled}"
        );
    }
}

#[test]
fn a_nested_scroller_moves_and_is_clipped_with_the_one_around_it() {
    let clipper = |node, within, clip| Clipper {
        node,
        within,
        clip,
        content: None,
    };
    let around = clipper(5, None, (0., 10., 100., 50.));
    let nested = clipper(6, Some(5), (20., 40., 200., 40.));
    let page = lower(
        &[],
        &[around, nested],
        &Pictures::default(),
        &Vectors::default(),
        Scheme::Light,
        2.,
    )
    .unwrap();
    let placed = placed(&page.groups, |node| match node {
        5 => [0, -30],
        6 => [-8, 0],
        _ => [0, 0],
    });
    assert_eq!(
        (placed[1].offset, placed[1].clip),
        ([0., -30.], [0., 20., 200., 120.])
    );
    // Down to 50 and 130 in the scroller's content, which has moved up by 30.
    assert_eq!(
        (placed[2].offset, placed[2].clip),
        ([-8., -30.], [40., 50., 200., 120.])
    );
}

/// `count` boxes 100 wide, each in a clip of this width.
fn clipped(count: u32, width: f32) -> Page {
    let clipper = |node| Clipper {
        node,
        within: None,
        clip: (0., 0., width, 100.),
        content: None,
    };
    let row = |node| Drawing {
        rectangle: (0., 0., 100., 40.),
        within: Some(node),
        ..boxed(filled())
    };
    let clippers: Vec<_> = (1..=count).map(clipper).collect();
    let rows: Vec<_> = (1..=count).map(row).collect();
    lower(
        &rows,
        &clippers,
        &Pictures::default(),
        &Vectors::default(),
        Scheme::Light,
        1.,
    )
    .unwrap()
}

#[test]
fn a_clip_that_cuts_nothing_takes_no_group() {
    let mut host = Host::new();
    let frame = host.show(&clipped(1000, 100.), 0);
    // The viewport, and the page's own group.
    assert_eq!(writes(&frame), [1000 * 108, 48]);
    assert_eq!(drawn(&frame), [(0, 1000)]);
}

#[test]
fn seeded_page_of_too_many_clips_is_refused() {
    let mut host = Host::new();
    host.show(&clipped(511, 99.), 0);
    let why = host.renderer.show(&clipped(512, 99.)).unwrap_err();
    assert!(
        why.contains("512 boxes that scroll or cut") && why.contains("fix: "),
        "{why}"
    );
    // A rounded clip takes twice as much again.
    let rounded = |count| {
        let mut page = clipped(count, 99.);
        for group in &mut page.groups[1..] {
            group.corners.x = [9.; 4];
            group.corners.y = [9.; 4];
        }
        page
    };
    host.show(&rounded(170), 0);
    let why = host.renderer.show(&rounded(171)).unwrap_err();
    assert!(why.contains("171 that are rounded"), "{why}");
}

#[test]
fn a_rounded_clip_takes_the_corners_inside_the_border_and_cuts_only_there() {
    let card = Drawing {
        rectangle: (0., 0., 100., 40.),
        paint: Some(Paint {
            top_left_x: 12.,
            top_left_y: 12.,
            ..bordered(4.)
        }),
        ..boxed(filled())
    };
    let clipper = Clipper {
        node: card.node,
        within: None,
        clip: (4., 4., 92., 32.),
        content: None,
    };
    let group_of = |rectangle| {
        let inside = Drawing {
            node: 8,
            rectangle,
            within: Some(card.node),
            ..boxed(filled())
        };
        let page = lower(
            &[card.clone(), inside],
            std::slice::from_ref(&clipper),
            &Pictures::default(),
            &Vectors::default(),
            Scheme::Light,
            2.,
        )
        .unwrap();
        assert_eq!(page.groups[1].corners.x, [16., 0., 0., 0.]);
        let mut host = Host::new();
        writes(&host.show(&page, 0))[1]
    };
    // The viewport and the page's own group; then the clip's too, with its rounded box.
    let (free, cut) = (16 + 32, 16 + 2 * 32 + 64);
    assert_eq!(group_of((4., 12., 92., 24.)), free);
    assert_eq!(group_of((12., 4., 84., 32.)), free);
    assert_eq!(group_of((11., 4., 84., 32.)), cut);
}

#[test]
fn a_growing_page_replaces_its_buffer_and_an_empty_one_only_clears() {
    let mut host = Host::new();
    let empty = host.boxes(0);
    assert_eq!(count(&empty, |c| matches!(c, Command::Draw(..))), 0);
    for quads in [1, 65, 64, 5000] {
        host.boxes(quads);
    }
}

fn uploads(frame: &Frame) -> usize {
    count(frame, |c| matches!(c, Command::WriteTexture(..)))
}

fn text(text: &str, style: &FontStyle) -> Vec<Item> {
    let page = lower(
        &[written(text, style)],
        &[],
        &Pictures::default(),
        &Vectors::default(),
        Scheme::Light,
        2.,
    );
    page.unwrap().items
}

#[test]
fn a_page_with_no_new_glyph_draws_and_uploads_none() {
    let style = FontStyle::default();
    let mut host = Host::new();
    let first = host.show(&page(text("one two one two", &style)), 0);
    let kept = host.renderer.atlas.places.len();
    assert!((5..=kept).contains(&uploads(&first)));
    assert_eq!(uploads(&host.draw(0)), 0);
    let later = host.show(&page(text("one two one", &style)), 0);
    assert_eq!(
        (uploads(&later), host.renderer.atlas.places.len()),
        (0, kept)
    );
    // Only the new letter, though no frame drew the page before.
    let mut more = text("one two one two", &style);
    more.extend(text("x", &style));
    host.renderer.show(&page(more)).unwrap();
    assert_eq!(uploads(&host.show(&page(text("x", &style)), 0)), 1);
}

#[test]
fn masks_on_the_atlas_never_overlap() {
    let mut atlas = Atlas::new(1024);
    for size in [11., 17., 34., 60.] {
        let style = FontStyle {
            size,
            ..FontStyle::default()
        };
        let items = text("The quick brown fox, jumps: (over) @ the lazy dog!", &style);
        assert!(atlas.add(&items).is_some());
    }
    let mut taken = vec![false; 1024 * 1024];
    for place in atlas.places.values().flatten() {
        for y in place.at[1]..place.at[1] + place.size[1] {
            for x in place.at[0]..place.at[0] + place.size[0] {
                let texel = &mut taken[(y * 1024 + x) as usize];
                assert!(!std::mem::replace(texel, true), "{x}, {y} is held twice");
            }
        }
    }
}

#[test]
fn a_full_atlas_grows_and_keeps_the_frame() {
    let mut host = Host::new();
    let letters = |size: usize| {
        let style = FontStyle {
            size: size as f32,
            ..FontStyle::default()
        };
        text("ABCDEFGHIJKLMNOPQRSTUVWXYZ", &style)
    };
    let mut sides = vec![];
    for size in 100..112 {
        let items = letters(size);
        host.show(&page(items.clone()), 0);
        let held = |item: &Item| match item {
            Item::Glyph(glyph) => host
                .renderer
                .atlas
                .places
                .contains_key(&MaskKey::Glyph(glyph.key)),
            _ => false,
        };
        assert!(items.iter().all(held));
        sides.push(host.renderer.atlas.side);
    }
    assert_eq!((sides[0], sides[11]), (1024, 4096));
}

/// Chrome's line under the same letters, with nothing but the line drawn, in device pixels. At
/// this scale it does not fit letters to the pixels.
#[test]
fn a_line_under_text_leaves_a_gap_around_each_letter_that_crosses_it() {
    type Parts = &'static [[f32; 2]];
    let chrome: [(f32, f32, Parts); 3] = [
        (
            13.,
            10.,
            &[
                [160., 279.],
                [373., 405.],
                [449., 458.],
                [491., 534.],
                [620., 681.],
            ],
        ),
        (
            24.,
            19.,
            &[
                [160., 378.],
                [533., 601.],
                [668., 692.],
                [740., 826.],
                [968., 1078.],
            ],
        ),
        (
            48.,
            38.,
            &[
                [160., 590.],
                [787., 808.],
                [866., 1019.],
                [1126., 1186.],
                [1258., 1445.],
                [1604., 1620.],
                [1692., 1908.],
            ],
        ),
    ];
    // Chrome drew the text in Inter, which has the character.
    let style = FontStyle::default();
    let font = BundledShaper::default().fallback("ệ", &style, Lang(0))[0].1;
    for (size, thickness, parts) in chrome {
        let style = FontStyle {
            font,
            size,
            ..FontStyle::default()
        };
        let mut text = written("nngpy,Qj;n", &style);
        text.rectangle.0 = 20.;
        run(&mut text).decorations = 1;
        let (none, some) = (Pictures::default(), Vectors::default());
        let page = lower(&[text], &[], &none, &some, Scheme::Light, 8.).unwrap();
        let lines: Vec<_> = page
            .items
            .iter()
            .map_while(|item| match item {
                Item::Quad(line) => Some(line.outer.edges),
                _ => None,
            })
            // Where two gaps almost meet, rounding decides whether a pixel is left.
            .filter(|[left, _, right, _]| right - left > 1.)
            .collect();
        assert_eq!(lines.len(), parts.len(), "{lines:?}");
        for ([left, top, right, bottom], [from, to]) in lines.iter().zip(parts) {
            assert_eq!((top.fract(), bottom - top), (0., thickness));
            // Its letters stand up to this far from ours.
            assert!(
                (left - from).abs() <= 3. && (right - to).abs() <= 3.,
                "{lines:?}"
            );
        }
    }
}

/// A translucent node in the page's own group.
fn faded(node: u32, opacity: f32, around: Option<Arc<Faded>>) -> Option<Arc<Faded>> {
    Some(Arc::new(Faded {
        node,
        opacity,
        within: None,
        around,
    }))
}

/// The page of these drawings, and how many passes it takes.
fn passes(drawings: &[Drawing]) -> (Page, usize) {
    let (none, some) = (Pictures::default(), Vectors::default());
    let page = lower(drawings, &[], &none, &some, Scheme::Light, 1.).unwrap();
    let mut renderer = Renderer::new(ShaderKey([0; 32]), Format::Rgba8Unorm, 1);
    renderer.show(&page).unwrap();
    let size = Size {
        width: 400,
        height: 400,
    };
    let frame = renderer.draw(Handle::new(900, 1), size, [255; 3], |_| [0; 2]);
    let passes = count(&frame, |command| {
        matches!(command, Command::BeginRenderPass(_))
    });
    (page, passes)
}

#[test]
fn translucent_boxes_share_a_sheet_where_none_covers_another() {
    let at = |y: f32, faded| Drawing {
        rectangle: (0., y, 90., 40.),
        faded,
        ..boxed(filled())
    };
    let half = |node| faded(node, 0.5, None);
    assert_eq!(passes(&[at(0., None)]).1, 1);
    // Side by side, then one over another, then one in another.
    assert_eq!(passes(&[at(0., half(1)), at(40., half(2))]).1, 2);
    assert_eq!(passes(&[at(0., half(1)), at(39., half(2))]).1, 3);
    let (page, count) = passes(&[at(0., half(1)), at(9., faded(2, 0.2, half(1)))]);
    assert_eq!(count, 3);
    let fades = page.fades.iter();
    let fades: Vec<_> = fades.map(|it| (it.items.clone(), it.opacity)).collect();
    assert_eq!(fades, [(0..2, 128), (1..2, 51)]);
    // One off the screen takes none, and what no one can see is not on the page.
    assert_eq!(passes(&[at(0., None), at(500., half(1))]).1, 1);
    let (page, count) = passes(&[at(0., None), at(9., faded(1, 0., None))]);
    assert_eq!((page.items.len(), page.fades.len(), count), (1, 0, 1));
}
