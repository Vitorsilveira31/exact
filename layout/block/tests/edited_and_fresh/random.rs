//! Random rows, columns and grids of texts, edited and resized.
use super::unread_texts::{assert_nothing_unread_shows, FLEX_SOLVERS};
use super::wrapping_columns::{UNBROKEN, UNEVEN};
use super::*;

/// Random numbers from a seed (xorshift64*).
pub struct Random(u64);

impl Random {
    pub fn new(seed: u64) -> Self {
        let mut random = Self(seed.wrapping_mul(0x9E37_79B9_7F4A_7C15) | 1);
        for _ in 0..5 {
            random.below(2);
        }
        random
    }
    pub fn below(&mut self, end: usize) -> usize {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        ((self.0.wrapping_mul(0x2545_F491_4F6C_DD1D) >> 20) % end as u64) as usize
    }
    pub fn percent(&mut self, chance: usize) -> bool {
        self.below(100) < chance
    }
    pub fn of<T: Copy>(&mut self, from: &[T]) -> T {
        from[self.below(from.len())]
    }

    fn words(&mut self) -> i32 {
        match self.below(10) {
            0..=3 => self.of(&UNBROKEN),
            4..=5 => self.of(&UNEVEN),
            _ => self.of(&[1, 2, 3, -2]),
        }
    }

    /// The sizes and the place of a box in its container.
    fn item(&mut self, mut s: BoxStyle) -> BoxStyle {
        use LengthValue::{Auto, Percent};
        if self.percent(30) {
            s.flex_grow = self.of(&[1., 1., 2., 0.5]);
        }
        if self.percent(25) {
            s.flex_shrink = self.of(&[0., 0., 2., 0.5]);
        }
        if self.percent(30) {
            s.flex_basis = self.of(&[px(0.), px(20.), px(80.), Percent(0.5), Percent(0.)]);
        }
        if self.percent(15) {
            s.size[0] = self.of(&[px(40.), px(100.), Percent(0.5), Percent(1.)]);
        }
        if self.percent(12) {
            s.size[1] = self.of(&[px(16.), px(40.), Percent(1.)]);
        }
        if self.percent(20) {
            s.min_size[0] = self.of(&[px(0.), px(40.), px(60.), px(120.), Auto]);
        }
        if self.percent(10) {
            s.min_size[1] = self.of(&[px(0.), px(32.)]);
        }
        if self.percent(15) {
            s.max_size[0] = self.of(&[px(60.), px(100.), px(130.), Percent(0.8), Percent(1.)]);
        }
        if self.percent(20) {
            use AlignSelf::*;
            s.align_self = self.of(&[FlexStart, Center, Stretch, Baseline]);
        }
        if self.percent(10) {
            s.margin[self.below(4)] = self.of(&[px(4.), Auto]);
        }
        if self.percent(12) {
            s.padding = [px(3.); 4];
        }
        if self.percent(4) {
            s.order = 1;
        }
        if self.percent(3) {
            s.position = Position::Absolute;
        }
        if self.percent(4) {
            s.overflow = [Overflow::Hidden; 2];
        }
        s
    }

    fn text_style(&mut self) -> BoxStyle {
        BoxStyle {
            leaf_sizing: LeafSizing::BlockText,
            ..self.item(style(Display::Block))
        }
    }

    /// A box at the index `next`, and in `texts` the index and style of each text in it.
    fn tree(&mut self, depth: usize, next: &mut usize, texts: &mut Vec<(usize, BoxStyle)>) -> Node {
        let at = *next;
        *next += 1;
        if depth == 0 || depth < 3 && self.percent(35) {
            let s = self.text_style();
            texts.push((at, s.clone()));
            return text(s, self.words());
        }
        let container = match self.below(10) {
            0..=3 => flex(FlexDirection::Row),
            4..=7 => flex(FlexDirection::Column),
            8 => style(Display::Block),
            _ => grid(Display::Grid, 1 + self.below(2)),
        };
        let mut s = self.item(container);
        if self.percent(20) {
            s.flex_wrap = FlexWrap::Wrap;
        }
        if self.percent(30) {
            use AlignItems::*;
            s.align_items = self.of(&[FlexStart, Center, Baseline]);
        }
        let children = 0..=self.below(3);
        node(
            s,
            children
                .map(|_| self.tree(depth - 1, next, texts))
                .collect(),
        )
    }

    fn edit(&mut self, texts: &[(usize, BoxStyle)]) -> Edit {
        let (at, before) = &texts[self.below(texts.len())];
        if self.percent(15) {
            return Edit::Style(0, self.root());
        }
        if self.percent(80) {
            return Edit::Text(*at, self.words());
        }
        let mut after = self.text_style();
        if self.percent(70) {
            (after.align_self, after.order) = (before.align_self, before.order);
        }
        if self.percent(20) {
            after.display = Display::None;
        }
        Edit::Style(*at, after)
    }

    fn root(&mut self) -> BoxStyle {
        let widths = [60., 105., 145., 165., 260.];
        sized(px(self.of(&widths)), LengthValue::Auto)
    }
}

/// After each edit the boxes are those of a fresh layout. A record that another answer
/// contradicts stops at a debug assertion.
fn random_tree(seed: u64) {
    let mut random = Random::new(seed);
    let root = random.root();
    let (mut boxes, mut texts) = (1, vec![]);
    let tree = random.tree(3, &mut boxes, &mut texts);
    if boxes > 13 {
        return;
    }
    let edits: Vec<_> = (0..8).map(|_| random.edit(&texts)).collect();
    std::println!("seed {seed}, {boxes} boxes");
    assert_fresh(node(root, vec![tree]), &edits);
}

#[test]
fn random_trees_are_laid_out_after_edits_as_fresh_ones() {
    (1..=100).for_each(random_tree);
}

/// Of random pages, no solver reads more of a text than `leaf/unread.rs` names.
#[test]
fn random_pages_have_the_same_boxes_where_every_text_is_asked() {
    let left_out: u32 = (1..=400)
        .map(|seed| {
            let mut random = Random::new(seed);
            let root = random.root();
            let tree = random.tree(3, &mut 1, &mut vec![]);
            std::println!("seed {seed}");
            let flex = FLEX_SOLVERS[seed as usize % 2];
            assert_nothing_unread_shows(node(root, vec![tree]), flex).unwrap()
        })
        .sum();
    assert!(left_out > 25, "{left_out}");
}

/// `EXACT_LAYOUT_SEEDS=1000..2000` sets other trees than these.
#[test]
#[ignore = "takes minutes: more random trees"]
fn many_random_trees_are_laid_out_after_edits_as_fresh_ones() {
    let seeds = std::env::var("EXACT_LAYOUT_SEEDS").unwrap_or("101..20000".into());
    let (from, to) = seeds.split_once("..").expect("FROM..TO");
    (from.parse().unwrap()..to.parse().unwrap()).for_each(random_tree);
}
