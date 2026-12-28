use super::*;

const WINDOW: f32 = 800.;

struct Dice(u64);
impl Dice {
    fn below(&mut self, n: usize) -> usize {
        self.0 =
            self.0.wrapping_mul(6_364_136_223_846_793_005).wrapping_add(1_442_695_040_888_963_407);
        ((self.0 >> 33) % n as u64) as usize
    }
}

/// What makes a row come with its page.
#[derive(Clone, Copy, Default, PartialEq)]
enum Odd {
    #[default]
    No,
    Flag,
    Kind,
    #[cfg(exact_native)]
    Table,
}

const ODD: &[Odd] = &[
    Odd::Flag,
    Odd::Kind,
    #[cfg(exact_native)]
    Odd::Table,
];

#[derive(Clone, Default)]
struct Row {
    ids: [(u32, u32); 3],
    height: f32,
    words: u32,
    raised: bool,
    odd: Odd,
}

/// A page is a box, a frame, a scroller, a title in the scroller and a column with the rows.
#[derive(Clone, Default)]
struct Page {
    ids: [(u32, u32); 5],
    frame: u32,
    title: f32,
    rows: Vec<Row>,
    visit: u64,
    /// The sheet that the page is in.
    sheet: u32,
    /// Whether something can refer to the scroller itself.
    #[cfg(exact_native)]
    named: bool,
}

#[derive(Default)]
struct App {
    pages: Vec<Page>,
    last: u32,
    free: Vec<(u32, u32)>,
    wider: f32,
}

impl App {
    /// A number of its own, or one that an earlier node left, at its next generation.
    fn id(&mut self) -> (u32, u32) {
        self.free.pop().map_or_else(
            || {
                self.last += 1;
                (self.last + 1, 1)
            },
            |(node, generation)| (node, generation + 1),
        )
    }

    fn row(&mut self, dice: &mut Dice) -> Row {
        let ids = [(); 3].map(|()| self.id());
        Row { ids, height: 20. + dice.below(3) as f32 * 10., ..Row::default() }
    }

    fn open(&mut self, rows: usize, dice: &mut Dice) {
        let ids = [(); 5].map(|()| self.id());
        let rows: Vec<Row> = (0..rows).map(|_| self.row(dice)).collect();
        // A visit is no node, though it can have the number of one that waits.
        let mut visit = u64::from(rows.last().map_or(ids[0].0, |row| row.ids[0].0));
        while self.pages.iter().any(|page| page.visit == visit) {
            visit += 10_000;
        }
        self.pages.push(Page { ids, title: 40., rows, visit, ..Page::default() });
    }

    fn forget(&mut self, rows: Vec<Row>) {
        self.free.extend(rows.iter().flat_map(|row| row.ids));
    }

    fn tables(&self) -> Tables {
        let width = 400. + self.wider;
        let mut t = Tables { roots: vec![1], ..Tables::default() };
        let mut add = |(node, generation): (u32, u32),
                       (kind, flags): (Kind, u32),
                       [y, height]: [f32; 2],
                       children| {
            let kind = kind as u32;
            let node = Node { node, generation, kind, flags, y, height, width, ..Node::default() };
            t.items.push(Item { node, children });
        };
        let (plain, words) = ((Kind::Box, 0), (Kind::Text, 0));
        let first = |ids: &[(u32, u32)]| ids[0].0;
        let pages = self.pages.iter().map(|page| first(&page.ids)).collect();
        add((1, 1), plain, [0., WINDOW], pages);
        for page in &self.pages {
            let [own, frame, scroller, title, column] = page.ids;
            let height = page.rows.iter().map(|row| row.height).sum();
            add(own, plain, [0., WINDOW + page.title], vec![frame.0]);
            add(frame, (Kind::Box, page.frame), [0., WINDOW + page.title], vec![scroller.0]);
            add(
                scroller,
                (Kind::Scroll, flag::SCROLLS),
                [50., WINDOW - page.title],
                vec![title.0, column.0],
            );
            add(title, words, [0., page.title], vec![]);
            let rows = page.rows.iter().map(|row| first(&row.ids)).collect();
            add(column, plain, [page.title, height], rows);
            let mut top = 0.;
            for row in &page.rows {
                let [own, name, more] = row.ids;
                let flags = if row.odd == Odd::Flag { flag::AUTHOREDINERT } else { 0 };
                add(own, (Kind::Box, flags), [top, row.height], vec![name.0, more.0]);
                let kind = if row.odd == Odd::Kind { Kind::Field } else { Kind::Text };
                add(name, (kind, 0), [2., 16.], vec![]);
                add(more, words, [2., 16.], vec![]);
                top += row.height;
            }
        }
        let raise = |t: &mut Tables, node: u32| {
            let raised = PaintOrder { node, rank: 1, ..PaintOrder::default() };
            PaintOrder::of_mut(&mut t.sides).insert(node.into(), (raised, String::new()));
        };
        #[cfg(exact_native)]
        let opens = |t: &mut Tables, node: u32| {
            let opens = Invocation { node, command: 1, ..Invocation::default() };
            Invocation::of_mut(&mut t.sides).insert(node.into(), (opens, String::new()));
        };
        for (order, page) in (0..).zip(&self.pages) {
            raise(&mut t, page.ids[2].0);
            #[cfg(exact_native)]
            if page.named {
                opens(&mut t, page.ids[2].0);
            }
            let (node, visit) = (page.ids[0].0, page.visit);
            let modal_group = page.sheet;
            let entry = Entry { visit, node, outlet: 1, order, modal_group, ..Entry::default() };
            Entry::of_mut(&mut t.sides).insert(visit, (entry, format!("/{visit}")));
        }
        for row in self.pages.iter().flat_map(|page| &page.rows) {
            let [own, name, _] = row.ids.map(|(node, _)| node);
            let text = format!("Row {}", row.words);
            t.sides.texts.insert(name.into(), (Text { node: name, ..Text::default() }, text));
            #[cfg(exact_inset_clip)]
            InsetClip::of_mut(&mut t.sides)
                .insert(name.into(), (InsetClip::new(name, 1., 2., 3., 4., 0), String::new()));
            if row.raised {
                raise(&mut t, own);
            }
            #[cfg(exact_native)]
            if row.odd == Odd::Table {
                opens(&mut t, own);
            }
        }
        t
    }
}

struct Has<'a>(&'a Snapshot, &'a Snapshot, bool);
impl Visit for Has<'_> {
    fn side<R: Side>(&mut self) {
        let truth = self.0.rows::<R>().iter();
        let known = truth.filter(|(key, _)| !R::BY_NODE || self.1.item(**key as u32).is_some());
        self.2 &= known.eq(self.1.rows::<R>().iter());
    }
}

/// What a consumer shows is the scene without the nodes that wait. Returns whether one of
/// those starts in the window.
fn agree(producer: &Producer, shown: &Snapshot, context: &str) -> bool {
    let truth = producer.snapshot();
    let bare = |node: &Node| Node { children_offset: 0, children_count: 0, ..*node };
    let mut near = false;
    let mut open: Vec<_> = truth.roots().iter().map(|&root| (root, 0., true)).collect();
    while let Some((id, top, has)) = open.pop() {
        let item = truth.item(id).unwrap();
        let seen = shown.item(id);
        let waits = producer.later.nodes.contains(&id);
        assert_eq!(seen.is_some(), !waits, "{context}: node {id}");
        assert!(has || waits, "{context}: node {id} is shown without its parent");
        let has = |child: &&u32| !producer.later.nodes.contains(child);
        if let Some(seen) = seen {
            assert_eq!(bare(&seen.node), bare(&item.node), "{context}: record of {id}");
            assert!(item.children.iter().filter(has).eq(&seen.children), "{context}: rows of {id}");
        }
        near |= waits && top + item.node.y < WINDOW;
        let top = if item.node.flags & flag::SCROLLS != 0 { 0. } else { top + item.node.y };
        open.extend(item.children.iter().map(|&child| (child, top, seen.is_some())));
    }
    let mut has = Has(truth, shown, true);
    each_side(&mut has);
    assert!(has.2, "{context}: the side tables differ");
    assert_eq!(truth.items.len(), shown.items.len() + producer.later.nodes.len(), "{context}");
    near
}

struct Pair(Producer, Snapshot);
impl Pair {
    fn new() -> Self {
        Self(Producer::new(1, 1).unwrap(), Snapshot::default())
    }

    fn present(&mut self, r: &Revision) {
        self.1.apply(r).unwrap();
        let h = r.header;
        self.0.acknowledge(&Acknowledgement::new(h.session, h.revision, h.generation)).unwrap();
    }

    fn take(&mut self, app: &App) -> Option<usize> {
        self.walk(app.tables())
    }

    fn walk(&mut self, tables: Tables) -> Option<usize> {
        let mut r = self.0.walked(tables).unwrap()?;
        self.0.hold(&mut r, WINDOW, true);
        self.present(&r);
        Some(r.nodes.len())
    }

    /// The nodes of the next part, without the parent that names them again.
    fn part(&mut self) -> Option<usize> {
        let r = self.0.later().unwrap()?;
        self.present(&r);
        Some(r.nodes.len() - 1)
    }

    fn later(&mut self) -> Option<usize> {
        assert!(self.part().is_none(), "the first empty take brings rows");
        self.part()
    }
}

#[test]
fn a_page_opens_with_the_rows_near_its_port_and_gets_the_rest_later() {
    for group in [0, 1] {
        check_open(group);
    }
}

fn check_open(group: u32) {
    let (mut app, mut pair, mut dice) = (App::default(), Pair::new(), Dice(1));
    app.open(0, &mut dice);
    pair.take(&app);
    app.open(600, &mut dice);
    app.pages[1].sheet = group;
    let first = pair.take(&app).unwrap();
    assert!((100..200).contains(&first), "{first} nodes in the first frame");
    let near = agree(&pair.0, &pair.1, "opened");
    assert!(!near && pair.0.waits());
    let mut total = first;
    while pair.0.waits() {
        let nodes = pair.later().unwrap();
        assert!(nodes < STEP + 3 && (nodes >= STEP || !pair.0.waits()), "{nodes} nodes at once");
        total += nodes;
        agree(&pair.0, &pair.1, "later");
    }
    assert_eq!(total, app.tables().items.len() - 6 + 1);
    assert!(pair.0.later().unwrap().is_none() && pair.0.later().unwrap().is_none());
}

#[test]
fn a_page_comes_whole_when_its_rows_do_not_wait() {
    let mut dice = Dice(1);
    let mut nodes = |change: &dyn Fn(&mut App), whole: bool, more: bool| {
        let (mut app, mut pair) = (App::default(), Pair::new());
        app.open(0, &mut dice);
        if !whole {
            pair.take(&app);
        }
        app.open(200, &mut dice);
        change(&mut app);
        let mut r = pair.0.walked(app.tables()).unwrap().unwrap();
        pair.0.hold(&mut r, WINDOW, more);
        (r.nodes.len(), pair.0.waits())
    };
    assert!(nodes(&|_| (), false, true).1);
    let all = 5 + 200 * 3;
    assert_eq!(nodes(&|_| (), true, true), (all + 6, false), "a first scene");
    assert_eq!(nodes(&|_| (), false, false), (all + 1, false), "a command in the same turn");
    for &odd in ODD {
        let odd = |app: &mut App| app.pages[1].rows.iter_mut().for_each(|row| row.odd = odd);
        assert_eq!(nodes(&odd, false, true), (all + 1, false), "rows that are not plain");
    }
    let inert = |app: &mut App| app.pages[1].frame = flag::AUTHOREDINERT;
    assert_eq!(nodes(&inert, false, true), (all + 1, false), "a frame that is not plain");
    #[cfg(exact_native)]
    {
        let named = |app: &mut App| app.pages[1].named = true;
        assert_eq!(nodes(&named, false, true), (all + 1, false), "a scroller that is not plain");
    }
    let short = |app: &mut App| app.pages[1].rows.truncate(80);
    assert_eq!(nodes(&short, false, true), (5 + 80 * 3 + 1, false), "few far rows");
}

#[test]
fn a_page_that_is_shown_does_not_open_again() {
    let (mut app, mut pair, mut dice) = (App::default(), Pair::new(), Dice(1));
    app.open(0, &mut dice);
    pair.take(&app);
    app.open(200, &mut dice);
    pair.take(&app);
    pair.0.hurry();
    pair.later();
    // Its entry and all of its nodes change at once.
    app.pages[1].visit += 1;
    app.wider = 20.;
    pair.take(&app);
    agree(&pair.0, &pair.1, "changed");
    assert!(!pair.0.waits());
}

#[cfg(exact_native)]
#[test]
fn a_block_of_moves_leaves_out_the_rows_that_wait() {
    let (mut app, mut pair, mut dice) = (App::default(), Pair::new(), Dice(1));
    app.open(0, &mut dice);
    pair.take(&app);
    app.open(200, &mut dice);
    pair.take(&app);
    let mut base = pair.0.take_acknowledged_tables().unwrap();
    let first = app.pages[1].rows[0].ids[0].0;
    let mut held = vec![[0.; 2]; 600];
    // Every row moves, and then only rows that wait.
    for from in [0, 500] {
        let mut next = held.clone();
        next[from..].iter_mut().for_each(|place| place[1] += 3.);
        let mut r = pair.0.publish_positions(&mut base, first, &held, &next).unwrap().unwrap();
        pair.0.hold(&mut r, WINDOW, true);
        assert_eq!(r.positions.is_empty(), from > 0);
        pair.present(&r);
        agree(&pair.0, &pair.1, "moved");
        held = next;
    }
    while pair.0.waits() {
        pair.later().unwrap();
    }
    agree(&pair.0, &pair.1, "later");
    assert!(pair.1.rows::<Transform>().len() == 600);
}

#[test]
fn every_new_page_waits_and_the_newest_comes_first() {
    let (mut app, mut pair, mut dice) = (App::default(), Pair::new(), Dice(1));
    app.open(0, &mut dice);
    pair.take(&app);
    // Each page replaces the one before and has its numbers at their next generation.
    for _ in 0..3 {
        app.open(300, &mut dice);
        pair.take(&app);
        pair.later();
        assert!(pair.0.waits(), "a page after a hurry comes at once");
        pair.0.hurry();
        pair.later();
        assert!(!pair.0.waits());
        let page = app.pages.pop().unwrap();
        app.free.extend(page.ids);
        app.forget(page.rows);
    }
    for _ in 0..2 {
        app.open(300, &mut dice);
        pair.take(&app);
        assert!(pair.part().is_none(), "rows come before the frame of their page");
    }
    pair.part().unwrap();
    agree(&pair.0, &pair.1, "one part");
    let waits = |row: &Row| pair.0.later.nodes.contains(&row.ids[0].0);
    let [older, newer] = [1, 2].map(|page| app.pages[page].rows.iter().position(waits).unwrap());
    assert!(older < newer, "row {older} of the older page, row {newer} of the newer");
}

#[test]
fn a_scroller_inside_a_waiting_row_comes_with_the_row() {
    let (mut app, mut pair, mut dice) = (App::default(), Pair::new(), Dice(1));
    app.open(0, &mut dice);
    pair.take(&app);
    app.open(300, &mut dice);
    pair.take(&app);
    let mut t = app.tables();
    let row = app.pages[1].rows[250].ids[0].0;
    let at = t.items.iter().position(|item| item.node.node == row).unwrap();
    t.items[at].children.push(9_000);
    let node = |node, y| Node { node, generation: 1, y, height: 20., ..Node::default() };
    let mut inner = vec![Item { node: node(9_000, 0.), children: (9_001..9_400).collect() }];
    (inner[0].node.kind, inner[0].node.flags) = (Kind::Scroll as u32, flag::SCROLLS);
    inner
        .extend((0..399).map(|i| Item { node: node(9_001 + i, i as f32 * 20.), children: vec![] }));
    t.items.splice(at + 3..at + 3, inner);
    pair.walk(t);
    agree(&pair.0, &pair.1, "a scroller in a row");
    pair.0.hurry();
    pair.later();
    agree(&pair.0, &pair.1, "every row");
    assert!(!pair.0.waits());
}

#[test]
fn edits_while_rows_wait_reach_the_same_scene() {
    let mut waited = [0; 2];
    for seed in 0..40 {
        let (mut app, mut pair, mut dice) = (App::default(), Pair::new(), Dice(seed));
        app.open(3, &mut dice);
        pair.take(&app);
        for step in 0..60 {
            let context = format!("seed {seed}, step {step}");
            let page = dice.below(app.pages.len());
            let count = app.pages[page].rows.len();
            let edit = if count == 0 { dice.below(5) } else { dice.below(16) };
            match edit {
                0 if app.pages.len() > 1 => {
                    let page = app.pages.remove(page);
                    app.free.extend(page.ids);
                    app.forget(page.rows);
                }
                0 | 1 if app.pages.len() < 4 => {
                    let rows = [5, 90, 200, 400][dice.below(4)];
                    app.open(rows, &mut dice);
                }
                2 => {
                    pair.0.refused();
                    let idle = [(); 2].map(|()| pair.0.later().unwrap().is_none());
                    assert_eq!(idle, [true; 2], "{context}: rows for a refused scene");
                }
                3 => app.pages[page].title = 40. * dice.below(3) as f32,
                4 | 5 => {
                    let rows: Vec<_> = (0..dice.below(30)).map(|_| app.row(&mut dice)).collect();
                    let at = dice.below(count + 1);
                    app.pages[page].rows.splice(at..at, rows);
                }
                6 | 7 => {
                    let (at, by) = (dice.below(count), 1 + dice.below(40));
                    let gone = app.pages[page].rows.drain(at..count.min(at + by)).collect();
                    app.forget(gone);
                    if edit == 7 {
                        let rows: Vec<_> = (0..dice.below(9)).map(|_| app.row(&mut dice)).collect();
                        app.pages[page].rows.extend(rows);
                    }
                }
                8 => app.pages[page].rows.swap(dice.below(count), dice.below(count)),
                9 => app.pages[page].rows[dice.below(count)].words += 1,
                10 => app.pages[page].rows[dice.below(count)].height += 25.,
                11 => {
                    let row = &mut app.pages[page].rows[dice.below(count)];
                    match ODD.get(dice.below(ODD.len() * 2)) {
                        Some(&odd) => row.odd = if row.odd == odd { Odd::No } else { odd },
                        None => row.raised ^= true,
                    }
                }
                12 => {
                    // A host that has something else to show in every frame gets the rows too.
                    let waits = pair.0.waits();
                    assert!(pair.part().is_none(), "{context}");
                    app.pages[page].title += 1.;
                    pair.take(&app);
                    assert_eq!(pair.part().is_some(), waits, "{context}");
                    agree(&pair.0, &pair.1, &context);
                    continue;
                }
                13 if pair.0.waits() => {
                    pair.0.hurry();
                    pair.later();
                    assert!(!pair.0.waits(), "{context}: rows wait after a command");
                    agree(&pair.0, &pair.1, &context);
                    continue;
                }
                _ => {
                    waited[0] += usize::from(pair.later().is_some());
                    agree(&pair.0, &pair.1, &context);
                    continue;
                }
            }
            pair.take(&app);
            waited[1] += usize::from(pair.0.waits());
            agree(&pair.0, &pair.1, &context);
        }
        while pair.0.waits() {
            pair.later().expect("the next rows");
            agree(&pair.0, &pair.1, "the end");
        }
        assert!(pair.0.later.rows.is_empty());
    }
    assert!(waited[0] > 30 && waited[1] > 200, "{waited:?}");
}
