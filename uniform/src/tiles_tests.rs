use super::{pictures::halves, *};
use std::collections::HashSet;

const SCREEN: [i32; 2] = [256, 640];
/// A quarter of the screen.
const TILE: i32 = 160;

/// The textures of a window during a plan.
struct Textures<'a> {
    next: &'a mut u32,
    aside: &'a mut HashSet<u32>,
    takes: bool,
    made: Vec<Command>,
    /// Each new one, and its height.
    sides: Vec<(u32, u32)>,
}

impl Memory for Textures<'_> {
    fn target(&mut self, [width, height]: [u32; 2]) -> Handle<TextureView> {
        *self.next += 1;
        let handle = Handle::new(*self.next, 1);
        let desc = TextureDesc {
            size: Size { width, height },
            format: Format::Rgba8Unorm,
            usage: TextureUsage::RENDER_ATTACHMENT,
            samples: SampleCount::One,
            layers: 0,
        };
        let view = Handle::new(*self.next, 1);
        self.made.push(Command::CreateTexture(handle, desc));
        self.made.push(Command::CreateTextureView(view, handle));
        self.sides.push((*self.next, height));
        view
    }

    fn aside(&mut self, view: Handle<TextureView>) {
        assert!(self.aside.insert(view.index));
    }

    fn back(&mut self, view: Handle<TextureView>) -> bool {
        assert!(self.aside.remove(&view.index));
        !self.takes
    }
}

/// A window that shows tiles, and holds each plan to what a window needs of it.
struct Window {
    table: ResourceTable,
    tiles: Tiles,
    next: u32,
    /// The textures that the GPU is still drawing into, by the number of the frame.
    drawing: Vec<(u64, u32)>,
    /// How many pictures the renderer keeps.
    pictures: usize,
    /// How many textures it holds.
    textures: usize,
    /// Those that the system may take, and whether it does.
    aside: HashSet<u32>,
    takes: bool,
    layers: Vec<Layer>,
    parts: Vec<Place>,
    wanted: Vec<RasterKey>,
    late: bool,
    busy: bool,
    urgent: bool,
}

impl Window {
    fn new(page: &Page) -> Self {
        let mut tiles = Tiles::new(Renderer::new(ShaderKey([0; 32]), Format::Rgba8Unorm, 1));
        tiles.show(page).unwrap();
        Self {
            table: ResourceTable::new(1, Capabilities::default()),
            tiles,
            next: 1000,
            drawing: vec![],
            pictures: 0,
            textures: 0,
            aside: HashSet::new(),
            takes: false,
            layers: vec![],
            parts: vec![],
            wanted: vec![],
            late: false,
            busy: false,
            urgent: false,
        }
    }

    fn hide(&mut self) {
        self.tiles.hide(&mut Textures {
            next: &mut self.next,
            aside: &mut self.aside,
            takes: self.takes,
            made: vec![],
            sides: vec![],
        });
    }

    /// One refresh with node 5's content moved down. Gives the height of each tile drawn, and the
    /// frame if there was one.
    fn plan(&mut self, scrolled: i32) -> (Vec<u32>, Option<Frame>) {
        let [width, height] = SCREEN.map(|side| side as u32);
        let by = |node| [0, if node == 5 { scrolled } else { 0 }];
        let mut memory = Textures {
            next: &mut self.next,
            aside: &mut self.aside,
            takes: self.takes,
            made: vec![],
            sides: vec![],
        };
        let size = Size { width, height };
        let rests = self.tiles.rests(size, Some([255; 3]), by);
        let holds = self.tiles.holds(5, by(5));
        let plan = self.tiles.plan(size, Some([255; 3]), by, &mut memory);
        let Textures { made, sides, .. } = memory;
        if rests {
            assert!(plan.frame.is_none() && plan.wanted.is_empty() && plan.free.is_empty());
            assert!((&plan.layers, &plan.parts) == (&self.layers, &self.parts));
        }
        if holds {
            assert!(plan.frame.is_none() && plan.wanted.is_empty() && plan.free.is_empty());
            // The tiles nearest to what shows come first.
            let still = |layer: &Layer| {
                let mut layer = layer.clone();
                layer.offset = [0; 2];
                layer.tiles.sort_by_key(|tile| tile.at);
                layer
            };
            let before = self.layers.iter().map(still);
            assert!(plan.layers.iter().map(still).eq(before));
        }
        let frame = plan.frame.map(|(number, mut frame)| {
            let drawn = sides.iter().map(|(texture, _)| (number, *texture));
            self.drawing.extend(drawn);
            let [made_pictures, ended] = pictures::made(&frame);
            // The first frame makes the atlas.
            self.pictures += made_pictures - usize::from(number == 1);
            self.pictures -= ended;
            frame.commands.splice(0..0, made);
            self.submit(&frame);
            frame
        });
        let shown = |view: u32| {
            let mut tiles = plan.layers.iter().flat_map(|layer| &layer.tiles);
            tiles.any(|tile| matches!(tile.shows, Shows::Drawn(of) if of.index == view))
        };
        assert!(self.drawing.iter().all(|(_, view)| !shown(*view)));
        assert!(self.aside.iter().all(|view| !shown(*view)));
        for view in &plan.free {
            self.aside.remove(&view.index);
            assert!(!shown(view.index) && self.drawing.iter().all(|(_, of)| *of != view.index));
            self.submit(&Frame {
                commands: vec![
                    Command::Destroy(Kind::TextureView, Handle::new(view.index, 1)),
                    Command::Destroy(Kind::Texture, Handle::new(view.index, 1)),
                ],
                bytes: vec![],
            });
        }
        self.textures += sides.len();
        self.textures -= plan.free.len();
        (self.layers, self.wanted) = (plan.layers, plan.wanted);
        (self.late, self.busy, self.parts) = (plan.late, plan.busy, plan.parts);
        self.urgent = plan.urgent;
        (sides.iter().map(|(_, side)| *side).collect(), frame)
    }

    fn submit(&mut self, frame: &Frame) {
        self.table
            .commit(validate_native(frame, &self.table, |_, _| Ok(())).unwrap());
    }

    /// The GPU has done all that it was given.
    fn done(&mut self) {
        if let Some((frame, _)) = self.drawing.drain(..).next_back() {
            self.tiles.done(frame);
        }
    }

    /// Refreshes until there is nothing to do, and says how many tiles that drew.
    fn rest(&mut self, scrolled: i32) -> usize {
        let mut drawn = 0;
        for _ in 0..30 {
            drawn += self.plan(scrolled).0.len();
            self.done();
            for key in &self.wanted {
                self.tiles.give(*key, key.resample(&halves(4, 2)));
            }
            if !self.busy && self.wanted.is_empty() {
                assert!(!self.late);
                return drawn;
            }
        }
        panic!("never at rest");
    }

    /// The colours, or the lack of one, of the tiles of a layer.
    fn colours(&self, layer: usize) -> Vec<Option<[u8; 3]>> {
        let colour = |tile: &Tile| match tile.shows {
            Shows::Colour(colour) => Some(colour),
            Shows::Drawn(_) => None,
        };
        self.layers[layer].tiles.iter().map(colour).collect()
    }
}

fn clipper(node: u32, clip: (f32, f32, f32, f32), content: f32) -> Clipper {
    Clipper {
        node,
        within: None,
        clip,
        content: Some((clip.2, content)),
    }
}

/// Boxes 40 high with 10 between them, in node 5, which scrolls and is as large as the screen,
/// and `over` it.
fn rows(count: usize, over: &[Drawing]) -> Page {
    let row = |at| Drawing {
        rectangle: (8., at as f32 * 50., 200., 40.),
        within: Some(5),
        ..boxed(filled())
    };
    let mut drawings: Vec<_> = (0..count).map(row).collect();
    drawings.extend_from_slice(over);
    let list = clipper(5, (0., 0., 256., 640.), count as f32 * 50.);
    lower(
        &drawings,
        &[list],
        &Pictures::default(),
        &Vectors::default(),
        Scheme::Light,
        1.,
    )
    .unwrap()
}

/// As many pictures 160 high, one below another, in node 5.
fn album(count: usize) -> Page {
    album_of(count, &pictures::having(&halves(4, 2)))
}

fn album_of(count: usize, having: &Pictures) -> Page {
    let picture = |at: usize| Drawing {
        within: Some(5),
        ..pictures::image((0., at as f32 * 160., 32. + at as f32, 160.), 1)
    };
    let drawings: Vec<_> = (0..count).map(picture).collect();
    let list = clipper(5, (0., 0., 256., 640.), count as f32 * 160.);
    lower(
        &drawings,
        &[list],
        having,
        &Vectors::default(),
        Scheme::Light,
        1.,
    )
    .unwrap()
}

#[test]
fn a_scroll_moves_the_layer_and_draws_only_what_comes_near() {
    let mut window = Window::new(&rows(100, &[]));
    let (drawn, _) = window.plan(-10);
    // The five that show, and of the two ahead one for each refresh.
    assert_eq!(drawn, [TILE as u32; 5]);
    assert!(window.late, "shown before the GPU has drawn it");
    window.done();
    assert_eq!(window.rest(-10), 2);
    let [layer] = &window.layers[..] else {
        panic!("{:?}", window.layers)
    };
    assert_eq!((layer.offset, layer.clip), ([0, -10], [0, 0, 256, 640]));
    assert_eq!(layer.tiles[1].edges, [0, TILE, 256, 2 * TILE]);
    assert!(layer.tiles.iter().all(|tile| tile.opaque));

    let (drawn, frame) = window.plan(-150);
    assert_eq!((drawn.len(), frame), (0, None));
    assert_eq!(window.layers[0].offset, [0, -150]);
    // A tile's height down, one comes near. On the way back, the one that was passed is there.
    assert_eq!(window.rest(-170), 1);
    assert_eq!(window.rest(-150), 0);
}

/// A phone's scale is seldom a whole number, and its screen is seldom a whole number of points.
#[test]
fn a_scroller_with_edges_between_two_pixels_is_a_layer() {
    let scale = 2.4375;
    let screen = (0., 0., 256. / scale, 640. / scale + 0.1);
    let behind = Drawing {
        rectangle: (0., 0., screen.2 + 0.1, screen.3 + 40.),
        ..boxed(filled())
    };
    let row = |at| Drawing {
        rectangle: (8., at as f32 * 50., 60., 40.),
        within: Some(5),
        ..boxed(filled())
    };
    let drawings: Vec<_> = std::iter::once(behind).chain((0..40).map(row)).collect();
    let page = lower(
        &drawings,
        &[clipper(5, screen, 2000.)],
        &Pictures::default(),
        &Vectors::default(),
        Scheme::Light,
        scale,
    );
    let mut window = Window::new(&page.unwrap());
    window.rest(0);
    window.rest(-10);
    let [still, moves] = &window.layers[..] else {
        panic!("{:?}", window.layers)
    };
    assert_eq!((still.key.node, moves.key.node), (0, 5));
    assert_eq!((moves.offset, moves.clip), ([0, -10], [0, 0, 256, 640]));
    // What does not scroll has no tile that is off the screen.
    let off = |tile: &&Tile| tile.edges[0] >= 256 || tile.edges[1] >= 640;
    assert_eq!(still.tiles.iter().find(off), None);
}

#[test]
fn a_host_is_told_which_layers_show_a_scroller() {
    let row = |at: f32, within| Drawing {
        rectangle: (0., at, 200., 40.),
        within: Some(within),
        ..boxed(filled())
    };
    let shelf = Clipper {
        within: Some(5),
        ..clipper(6, (0., 100., 200., 40.), 40.)
    };
    let clippers = [clipper(5, (0., 0., 200., 300.), 2000.), shelf];
    let page = lower(
        &[row(0., 5), row(100., 6), row(400., 5)],
        &clippers,
        &Pictures::default(),
        &Vectors::default(),
        Scheme::Light,
        1.,
    );
    let mut window = Window::new(&page.unwrap());
    assert_eq!(window.tiles.ports(), []);
    window.rest(-10);
    let port = |node, offset, clip| Port {
        node,
        mover: 5,
        offset,
        clip,
        round: None,
    };
    // The one inside has moved with the one around it.
    let ports = [
        port(5, [0, 0], [0, 0, 200, 300]),
        port(6, [0, -10], [0, 90, 200, 130]),
    ];
    assert_eq!(window.tiles.ports(), ports);
}

#[test]
fn a_host_that_waits_for_the_gpu_shows_a_page_after_two_plans() {
    let mut window = Window::new(&rows(200, &[]));
    window.plan(0);
    assert!(window.urgent && window.late);
    window.done();
    window.plan(0);
    assert!(!window.urgent && !window.late);
}

#[test]
fn a_steady_scroll_draws_one_tile_at_a_time_before_it_shows() {
    let mut window = Window::new(&rows(200, &[]));
    window.rest(0);
    let mut most = 0;
    for refresh in 1..150 {
        // A tile is drawn while the next refresh is prepared.
        let (drawn, _) = window.plan(-refresh * 60);
        assert!(
            drawn.len() <= 1 && !window.late && !window.urgent,
            "refresh {refresh}"
        );
        most = most.max(window.layers[0].tiles.len());
        window.done();
    }
    // Five that show and the next one.
    assert_eq!(most, 6);
}

#[test]
fn a_page_shown_again_draws_the_tiles_that_differ() {
    let mut page = rows(100, &[]);
    let mut window = Window::new(&page);
    window.rest(0);
    window.tiles.show(&page).unwrap();
    assert_eq!(window.rest(0), 0);
    let Item::Quad(quad) = &mut page.items[4] else {
        panic!("{:?}", page.items[4])
    };
    // From 200 to 240, in the second tile.
    quad.colour = [1, 2, 3, 255];
    window.tiles.show(&page).unwrap();
    let before = window.layers.clone();
    assert_eq!(window.plan(0).0.len(), 1);
    assert_eq!(
        window.layers, before,
        "the tile that shows, until the GPU is done"
    );
    window.done();
    window.plan(0);
    let changed = |at: usize| window.layers[0].tiles[at].shows != before[0].tiles[at].shows;
    assert_eq!(
        (0..before[0].tiles.len()).map(changed).collect::<Vec<_>>(),
        [false, true, false, false, false]
    );
}

#[test]
fn a_tile_that_the_system_took_is_drawn_again() {
    for takes in [false, true] {
        let mut window = Window::new(&rows(100, &[]));
        window.takes = takes;
        window.rest(0);
        // The one after the next is drawn, and no layer has it.
        assert_eq!(window.aside.len(), 1);
        for refresh in 1..=12 {
            window.rest(-refresh * TILE);
        }
        // Four rows show, and the next one waits.
        assert_eq!(window.textures - window.aside.len(), 5);
        let drawn: usize = (0..12)
            .rev()
            .map(|refresh| window.rest(-refresh * TILE))
            .sum();
        assert_eq!(drawn > 0, takes);
        assert!(window.textures - window.aside.len() <= 5);
    }
}

#[test]
fn a_page_that_is_hidden_holds_no_memory_and_shows_the_same_afterwards() {
    for takes in [false, true] {
        let mut window = Window::new(&rows(100, &[]));
        window.takes = takes;
        window.rest(0);
        let tiles = |window: &Window| {
            let tiles = window.layers[0].tiles.iter();
            tiles.map(|tile| (tile.at, tile.edges)).collect::<Vec<_>>()
        };
        let before = tiles(&window);
        window.hide();
        window.hide();
        assert_eq!(window.aside.len(), window.textures);
        assert_eq!(window.rest(0) > 0, takes);
        assert_eq!(tiles(&window), before);
    }
}

#[test]
fn a_page_rests_until_it_is_scrolled_or_shown_again() {
    let page = rows(100, &[]);
    let mut window = Window::new(&page);
    let [width, height] = SCREEN.map(|side| side as u32);
    let rests = |window: &Window, by: i32| {
        let scrolled = |node| [0, if node == 5 { by } else { 0 }];
        window
            .tiles
            .rests(Size { width, height }, Some([255; 3]), scrolled)
    };
    assert!(!rests(&window, 0));
    for by in [0, -1] {
        window.rest(by);
        window.plan(by);
        assert!(rests(&window, by) && !rests(&window, by - 1));
    }
    window.tiles.show(&page).unwrap();
    assert!(!rests(&window, -1));
}

#[test]
fn a_page_that_comes_back_draws_nothing_and_makes_no_picture() {
    let (first, mut second) = (album(7), rows(100, &[]));
    // Its rows are in a scroller of its own.
    let list = second.groups.iter_mut().find(|group| group.node == 5);
    list.unwrap().node = 6;
    let mut window = Window::new(&first);
    assert!(window.rest(-10) > 0);
    window.tiles.show(&second).unwrap();
    assert!(window.rest(0) > 0);
    for (page, scrolled) in [(&first, -10), (&second, 0)] {
        window.tiles.show(page).unwrap();
        assert_eq!(window.plan(scrolled).0.len(), 0);
        assert_eq!((&window.wanted[..], window.late), (&[][..], false));
        assert_eq!(window.rest(scrolled), 0);
    }
    assert_eq!(window.pictures, 0);
}

#[test]
fn a_place_that_keeps_changing_keeps_a_screen_of_what_it_showed() {
    let mut page = rows(100, &[]);
    let mut window = Window::new(&page);
    window.rest(0);
    let before = window.textures;
    let mut change = |window: &mut Window, colour| {
        let Item::Quad(quad) = &mut page.items[4] else {
            panic!("{:?}", page.items[4])
        };
        quad.colour = [colour, 2, 3, 255];
        window.tiles.show(&page).unwrap();
        window.rest(0)
    };
    for colour in 0..20 {
        assert_eq!(change(&mut window, colour), 1);
    }
    // Four tiles are as high as the screen.
    assert_eq!(window.textures, before + 4);
    assert_eq!(change(&mut window, 17), 0);
    assert_eq!(change(&mut window, 3), 1);
}

#[test]
fn what_does_not_scroll_is_a_layer_that_a_scroll_leaves() {
    let bar = Drawing {
        rectangle: (0., 0., 256., 50.),
        ..boxed(filled())
    };
    let mut window = Window::new(&rows(100, &[bar]));
    window.rest(-10);
    let [_, over] = &window.layers[..] else {
        panic!("{:?}", window.layers)
    };
    assert_eq!(over.key, LayerKey { node: 0, nth: 0 });
    // Its tiles are no larger than what is drawn.
    assert_eq!(over.tiles[0].edges, [0, 0, 256, 50]);
    let shows = over.tiles[0].shows;
    assert_eq!(window.rest(-150), 0);
    assert_eq!(window.layers[1].tiles[0].shows, shows);
}

fn opaque(rectangle: exact_painted::Frame, within: Option<u32>) -> Drawing {
    Drawing {
        rectangle,
        within,
        ..boxed(Paint {
            background_light: 0x0a14_1eff,
            ..Paint::default()
        })
    }
}

#[test]
fn a_tile_of_one_colour_takes_no_texture() {
    let mut window = Window::new(&rows(3, &[]));
    assert_eq!(window.rest(0), 1);
    // The content ends in the first tile.
    assert_eq!(window.colours(0), [None]);
    let list = clipper(5, (0., 0., 256., 640.), 6400.);
    let one = [opaque((0., 0., 256., 6400.), Some(5))];
    let page = |drawings: &[Drawing]| {
        let clippers = [list];
        lower(
            drawings,
            &clippers,
            &Pictures::default(),
            &Vectors::default(),
            Scheme::Light,
            1.,
        )
        .unwrap()
    };
    window.tiles.show(&page(&one)).unwrap();
    assert_eq!(window.rest(0), 0);
    assert_eq!(window.colours(0), [Some([10, 20, 30]); 5]);
}

#[test]
fn a_tile_is_opaque_over_one_colour_and_not_over_what_may_move() {
    let quarter = Drawing {
        rectangle: (0., 0., 100., 50.),
        within: Some(5),
        ..boxed(filled())
    };
    let is_opaque = |under: &[Drawing], clippers: &[Clipper]| {
        let drawings = [under, std::slice::from_ref(&quarter)].concat();
        let page = lower(
            &drawings,
            clippers,
            &Pictures::default(),
            &Vectors::default(),
            Scheme::Light,
            1.,
        )
        .unwrap();
        let mut window = Window::new(&page);
        window.rest(0);
        window.layers.last().unwrap().tiles[0].opaque
    };
    let list = [clipper(5, (0., 0., 256., 640.), 900.)];
    let under = |width, within| [opaque((0., 0., width, 640.), within)];
    assert!(is_opaque(&[], &list));
    assert!(is_opaque(&under(256., None), &list));
    assert!(!is_opaque(&under(90., None), &list));
    let two = [clipper(6, (0., 0., 256., 640.), 900.), list[0]];
    assert!(!is_opaque(&under(256., Some(6)), &two));
}

#[test]
fn what_is_after_a_view_is_in_a_layer_over_it_that_lets_it_through() {
    let view = Drawing {
        unread: Some(exact_painted::APART),
        ..boxed(filled())
    };
    let page = |own: &[Drawing]| {
        let under = opaque((0., 0., 256., 640.), None);
        let over = Drawing {
            rectangle: (0., 0., 100., 50.),
            ..boxed(filled())
        };
        let drawings = [&[under], own, &[over]].concat();
        let (pictures, vectors) = (Pictures::default(), Vectors::default());
        lower(&drawings, &[], &pictures, &vectors, Scheme::Light, 1.).unwrap()
    };
    let layers = |own: &[Drawing]| {
        let mut window = Window::new(&page(own));
        window.rest(0);
        let each = |layer: &Layer| (layer.over, layer.tiles[0].opaque);
        window.layers.iter().map(each).collect::<Vec<_>>()
    };
    assert_eq!(layers(&[]), [(0, true)]);
    assert_eq!(layers(std::slice::from_ref(&view)), [(0, true), (1, false)]);
    assert_eq!(layers(&[view.clone(), view]), [(0, true), (2, false)]);
}

#[test]
fn a_view_in_a_list_moves_with_it_and_is_cut_by_it() {
    let view = Drawing {
        node: 9,
        unread: Some(exact_painted::APART),
        within: Some(5),
        ..boxed(filled())
    };
    let list = clipper(5, (0., 100., 256., 200.), 900.);
    let (pictures, vectors) = (Pictures::default(), Vectors::default());
    let page = lower(&[view], &[list], &pictures, &vectors, Scheme::Light, 1.).unwrap();
    let mut window = Window::new(&page);
    window.plan(-30);
    let place = Place {
        node: 9,
        offset: [0, -30],
        clip: [0, 100, 256, 300],
        round: None,
    };
    assert_eq!(window.parts, [place]);
}

#[test]
fn a_window_over_another_place_of_a_page_draws_what_is_there() {
    let far = Drawing {
        rectangle: (3000.5, -20., 100., 40.),
        ..boxed(filled())
    };
    let near = Drawing {
        rectangle: (10., 10., 100., 40.),
        ..boxed(filled())
    };
    let (pictures, vectors) = (Pictures::default(), Vectors::default());
    let page = lower(&[near, far], &[], &pictures, &vectors, Scheme::Light, 1.).unwrap();
    let mut window = Window::new(&page);
    assert_eq!(window.tiles.extent(), [10, -20, 3101, 50]);
    window.rest(0);
    let edges = |window: &Window| -> Vec<_> {
        window.layers[0]
            .tiles
            .iter()
            .map(|tile| tile.edges)
            .collect()
    };
    let before = edges(&window);
    assert!(before.iter().all(|edges| edges[2] <= 1024));
    window.tiles.look_at([2900, -20]);
    window.rest(0);
    assert_eq!(window.layers[0].clip, [2900, -20, 3156, 620]);
    assert!(
        edges(&window)
            .iter()
            .any(|edges| edges[1] == -20 && edges[2] == 3101)
    );
}

#[test]
fn a_picture_is_kept_until_the_tiles_near_the_screen_show_it() {
    let mut window = Window::new(&album(40));
    window.plan(0);
    // The tiles that show do not wait: they are the colour behind their pictures.
    assert_eq!(window.colours(0), [Some([255; 3]); 4]);
    let widths =
        |window: &Window| -> Vec<u32> { window.wanted.iter().map(|key| key.size[0]).collect() };
    assert_eq!(widths(&window), [32, 33, 34, 35, 36, 37]);
    window.rest(0);
    assert_eq!((widths(&window), window.pictures), (vec![], 0));

    // A scroll wants those of tiles that are not near enough to be drawn too.
    window.plan(-TILE);
    assert_eq!(widths(&window), [38, 39, 40]);
    window.done();
    window.plan(-TILE);
    assert!(!window.busy);
    window.rest(-TILE);
    assert!(window.pictures <= 2);
}

/// Such a host keeps no tile that is scrolled away, and a scroll back draws it without making its
/// pictures again.
#[test]
fn a_host_whose_memory_stays_keeps_pictures_and_not_tiles() {
    let mut tiles = Tiles::new(Renderer::new(ShaderKey([0; 32]), Format::Rgba8Unorm, 1));
    tiles.show(&album(40)).unwrap();
    let mut next = 1000;
    let [width, height] = SCREEN.map(|side| side as u32);
    let (mut held, mut drawn) = (0, 0);
    let mut rest = |at: i32| {
        let mut made = 0;
        loop {
            let plan = tiles.plan(
                Size { width, height },
                Some([255; 3]),
                |node| [0, if node == 5 { at } else { 0 }],
                &mut |_: [u32; 2]| {
                    (held, drawn, next) = (held + 1, drawn + 1, next + 1);
                    Handle::new(next, 1)
                },
            );
            held -= plan.free.len();
            if let Some((number, _)) = plan.frame {
                tiles.done(number);
            }
            made += plan.wanted.len();
            for key in &plan.wanted {
                tiles.give(*key, key.resample(&halves(4, 2)));
            }
            if !plan.busy && plan.wanted.is_empty() {
                // Eight tiles show, or parts of nine, three are ahead and one is behind.
                assert!(held <= 13, "{held}");
                return (made, std::mem::take(&mut drawn));
            }
        }
    };
    rest(0);
    for at in 1..=6 {
        rest(-at * TILE);
    }
    let back: Vec<_> = (0..6).rev().map(|at| rest(-at * TILE)).collect();
    assert!(back.iter().all(|(made, _)| *made == 0), "{back:?}");
    assert!(back.iter().any(|(_, drawn)| *drawn > 0), "{back:?}");
}

#[test]
fn a_page_is_lowered_again_only_for_a_late_picture_near_the_screen() {
    let none = Pictures::default();
    let page = album_of(20, &none);
    assert!(page.lacks.len() == 20 && page.items.is_empty());
    let mut window = Window::new(&page);
    let size = Size {
        width: 256,
        height: 640,
    };
    // Every image shows the same source. The first ones are on the screen.
    let lacks = |window: &Window, having: &Pictures, at: i32, scrolled: i32| {
        let scroller = |node| [0, if node == 5 { scrolled } else { 0 }];
        window.tiles.lacks(size, [0, at], having, scroller)
    };
    let having = pictures::having(&halves(4, 2));
    assert!(!lacks(&window, &none, 0, 0));
    assert!(lacks(&window, &having, 0, 0));
    // The list ends 3200 down, and two screens are 1280.
    assert!(lacks(&window, &having, 0, -3200 - 1200));
    assert!(!lacks(&window, &having, 0, -3200 - 1400));
    assert!(!lacks(&window, &having, 640 + 1400, 0));
    window.tiles.show(&album_of(20, &having)).unwrap();
    assert!(!lacks(&window, &having, 0, 0));
}

#[test]
fn a_changed_tile_waits_a_little_for_its_picture() {
    let mut window = Window::new(&album(5));
    window.rest(0);
    let before = window.layers.clone();
    let mut page = album(5);
    let Item::Image(image) = &mut page.items[0] else {
        panic!("{:?}", page.items[0])
    };
    image.key.size[0] += 100;
    window.tiles.show(&page).unwrap();
    for _ in 0..12 {
        assert_eq!(window.plan(0).0.len(), 0);
        assert!(window.busy);
        assert_eq!(window.layers, before);
    }
    // Then it shows without, and waits for the picture alone.
    window.plan(0);
    assert_eq!(window.colours(0), [Some([255; 3]), None, None, None, None]);
    assert_eq!((window.busy, window.wanted.len()), (false, 1));
    assert_eq!(window.rest(0), 1);
}

#[test]
fn a_page_of_many_layers_is_one_that_a_scroll_draws_again() {
    let page = |count: u32| {
        let drawings: Vec<_> = (0..count)
            .flat_map(|at| {
                let row = |within| Drawing {
                    rectangle: (0., at as f32 * 50., 200., 40.),
                    within,
                    ..boxed(filled())
                };
                [row(Some(5)), row(None)]
            })
            .collect();
        let list = clipper(5, (0., 0., 256., 640.), 900.);
        lower(
            &drawings,
            &[list],
            &Pictures::default(),
            &Vectors::default(),
            Scheme::Light,
            1.,
        )
        .unwrap()
    };
    let mut window = Window::new(&page(6));
    window.rest(0);
    assert_eq!(window.layers.len(), 12);
    assert_eq!(window.rest(-10), 0);
    window.tiles.show(&page(7)).unwrap();
    window.rest(-10);
    assert_eq!(window.layers.len(), 1);
    assert!(window.rest(-20) > 0);
}

#[test]
fn textures_come_free_when_a_page_goes() {
    let mut window = Window::new(&rows(100, &[]));
    window.rest(0);
    window.plan(-TILE);
    window.tiles.show(&page(vec![])).unwrap();
    window.rest(0);
    assert_eq!(
        window
            .layers
            .iter()
            .map(|layer| layer.tiles.len())
            .sum::<usize>(),
        0
    );
}

#[test]
fn a_scroll_back_draws_only_what_is_no_longer_kept() {
    let mut window = Window::new(&rows(1200, &[]));
    // Four tiles show, two are ahead and one is behind. A screen this small keeps 12 Mi pixels.
    let most = 4 + 1 + 2 + 1 + (12 << 20) / (256 * TILE as usize);
    window.rest(0);
    let mut go = |to: i32| {
        let mut drawn = 0;
        let mut at = window.layers[0].offset[1];
        while at != to {
            at += (to - at).clamp(-TILE, TILE);
            drawn += window.rest(at);
            assert!(window.textures <= most, "{}", window.textures);
        }
        drawn
    };
    assert_eq!(go(-10 * TILE), 10);
    assert_eq!(go(0), 0);
    assert_eq!(go(-10 * TILE), 0);
    assert!(go(-360 * TILE) > 300);
    // Those near the end are kept, and those before them are drawn again.
    assert_eq!(go(-60 * TILE), 0);
    assert!(go(0) > 40);
}

#[test]
fn a_scroll_among_the_same_tiles_needs_no_plan() {
    let mut window = Window::new(&rows(100, &[]));
    window.rest(0);
    assert!(!window.tiles.holds(5, [0, -1]), "the first move");
    window.rest(-1);
    // `plan` checks that what holds is the same plan.
    let held = |window: &mut Window, to: i32| {
        let holds = window.tiles.holds(5, [0, to]);
        window.rest(to);
        holds
    };
    let planned = |window: &mut Window, moves: &[i32]| -> Vec<i32> {
        let moves = moves.iter().copied();
        moves.filter(|to| !held(window, *to)).collect()
    };
    let down: Vec<i32> = (2..3 * TILE).map(|by| -by).collect();
    // The view's first and last pixels come to other tiles together.
    assert_eq!(
        planned(&mut window, &down),
        [-TILE, -TILE - 1, -2 * TILE, -2 * TILE - 1]
    );
    let turn = window.layers[0].offset[1] + 1;
    assert!(
        !window.tiles.holds(5, [0, turn]),
        "the way back has other tiles ahead"
    );
    assert!(!window.tiles.holds(5, [1, turn - 1]) && !window.tiles.holds(6, [0, 0]));
    assert!(window.tiles.scrolls(5) && !window.tiles.scrolls(6));
}

/// Core Animation could move what a scroller holds, but not under the opacity of what is around.
#[test]
fn a_scroller_in_a_translucent_box_stays_in_the_layer_of_the_box() {
    let page = |opacity: f32| {
        let faded = std::sync::Arc::new(Faded {
            node: 4,
            opacity,
            within: None,
            around: None,
        });
        let row = |at| Drawing {
            rectangle: (8., at as f32 * 50., 200., 40.),
            within: Some(5),
            faded: (opacity < 1.).then(|| faded.clone()),
            ..boxed(filled())
        };
        let drawings: Vec<_> = (0..20).map(row).collect();
        lower(
            &drawings,
            &[clipper(5, (0., 0., 256., 640.), 1000.)],
            &Pictures::default(),
            &Vectors::default(),
            Scheme::Light,
            1.,
        )
        .unwrap()
    };
    let nodes = |page: &Page| {
        let mut window = Window::new(page);
        window.plan(0);
        window
            .layers
            .iter()
            .map(|it| it.key.node)
            .collect::<Vec<_>>()
    };
    assert_eq!(nodes(&page(1.)), [5]);
    assert_eq!(nodes(&page(0.5)), [0]);
}
