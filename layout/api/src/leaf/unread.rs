//! Which measured boxes need no question to their host.
//!
//! A box whose size its style and its parent's give learns from its host only its baseline and how
//! far its lines reach past it. Its host is asked only where a box around it reads one of the two. An
//! edit after which another box reads them, or none, lays the measured box out again
//! ([`SimpleTree::asked_otherwise`]).
use super::*;

/// Everything that the rule reads of the style of a box. An edit changes what is read only if it
/// changes this.
#[derive(Clone, Copy, PartialEq)]
pub(crate) struct Role {
    /// The kinds of boxes in it whose baseline it can read: to align them as items or to put them on
    /// a line of text.
    reads: u8,
    /// The kinds that the box itself is of.
    kinds: u8,
    /// Whether it reads how far the boxes in it reach: for its scroll range, which sticky boxes read
    /// too, or to cut them into columns.
    reads_overflow: bool,
    /// Whether it clips both axes.
    clips: bool,
    /// Whether it gives its items their heights.
    is_column: bool,
    position: Position,
}

impl Role {
    const ANY: u8 = 0b0001;
    /// Placed by its baseline in a flex container.
    const FLEX_ALIGNED: u8 = 0b0010;
    /// Placed by its baseline in a grid.
    const GRID_ALIGNED: u8 = 0b0100;
    /// Possibly on a line of text, or in a table.
    const INLINE: u8 = 0b1000;

    #[inline(always)]
    pub(crate) fn of(style: &BoxStyle) -> Self {
        Self {
            reads: Self::reads_of(style),
            kinds: Self::kinds_of(style, u8::MAX),
            reads_overflow: style.is_scroll_container() || style.establishes_columns(),
            clips: !style.overflow.contains(&Overflow::Visible),
            is_column: is_column(style),
            position: style.position,
        }
    }

    /// Whether two styles are the same in all that [`Self::of`] reads, as after most edits. Styles
    /// with block properties, which can establish columns, are never said to be.
    #[inline(always)]
    fn has_same_source(a: &BoxStyle, b: &BoxStyle) -> bool {
        let grid = |s: &BoxStyle| (s.grid_container.align_items, s.grid_container.justify_items);
        let own = |s: &BoxStyle| {
            (
                s.align_self,
                s.grid_item.align_self,
                s.grid_item.justify_self,
            )
        };
        a.display == b.display
            && a.position == b.position
            && a.overflow == b.overflow
            && a.flex_direction == b.flex_direction
            && a.writing == b.writing
            && a.align_items == b.align_items
            && own(a) == own(b)
            && grid(a) == grid(b)
            && a.block.is_none()
            && b.block.is_none()
    }

    /// Whether as much is unread in the box as around it, as in most: it neither reads nor hides how
    /// far those in it reach, and is no containing block.
    #[inline(always)]
    pub(crate) fn changes_nothing(style: &BoxStyle) -> bool {
        style.overflow == [Overflow::Visible; 2]
            && style.position == Position::Static
            && !style.establishes_columns()
    }

    #[inline(always)]
    fn reads_of(style: &BoxStyle) -> u8 {
        use Display::{Block, Flex, FlowRoot, Grid, InlineBlock, InlineFlex, InlineGrid};
        if matches!(style.display, Block | FlowRoot | InlineBlock) {
            return Self::INLINE;
        }
        let all = &style.grid_container;
        let aligns_items = matches!(
            style.align_items,
            AlignItems::Baseline | AlignItems::LastBaseline
        );
        if matches!(style.display, Flex | InlineFlex) && !aligns_items {
            return Self::INLINE | Self::FLEX_ALIGNED;
        }
        let is_grid = matches!(style.display, Grid | InlineGrid);
        if is_grid
            && !aligns_items
            && !is_baseline(all.align_items)
            && !is_baseline(all.justify_items)
        {
            return Self::INLINE | Self::GRID_ALIGNED;
        }
        Self::ANY
    }

    /// Those of `wanted` that the box is of.
    #[inline(always)]
    fn kinds_of(style: &BoxStyle, wanted: u8) -> u8 {
        use Display::{Block, Flex, FlowRoot, Grid};
        let own = &style.grid_item;
        let is_inline = !matches!(style.display, Block | FlowRoot | Flex | Grid);
        let mut kinds = Self::ANY | (u8::from(is_inline) * Self::INLINE);
        if wanted & (Self::FLEX_ALIGNED | Self::GRID_ALIGNED) != 0
            && is_baseline(GridAlignment::Standard(style.align_self))
        {
            kinds |= Self::FLEX_ALIGNED | Self::GRID_ALIGNED;
        }
        if wanted & Self::GRID_ALIGNED != 0
            && (is_baseline(own.align_self) || is_baseline(own.justify_self))
        {
            kinds |= Self::GRID_ALIGNED;
        }
        kinds & wanted
    }
}

/// Whether a box can read the baseline of its child.
#[inline(always)]
pub(crate) fn reads_baseline(parent: &BoxStyle, child: &BoxStyle) -> bool {
    Role::kinds_of(child, Role::reads_of(parent)) != 0
}

/// Whether the style can place the box by its baseline, or those in it.
pub(crate) fn may_align_baselines(style: &BoxStyle) -> bool {
    Role::reads_of(style) == Role::ANY
        || Role::kinds_of(style, Role::FLEX_ALIGNED | Role::GRID_ALIGNED) & !Role::ANY != 0
}

fn is_baseline(align: GridAlignment) -> bool {
    use AlignSelf::{Baseline, LastBaseline};
    use GridAlignment::{Safe, Standard, Unsafe};
    matches!(
        align,
        Standard(Baseline | LastBaseline)
            | Safe(Baseline | LastBaseline)
            | Unsafe(Baseline | LastBaseline)
    )
}

/// Whether the styles of the box and its parent alone tell that its height comes from the layout
/// around it. Not so for a height in percent, which is `auto` where it has no basis.
#[inline]
fn has_given_height(tree: &dyn LayoutTree, node: NodeKey, style: &BoxStyle) -> bool {
    style.size[1].is_nonneg_finite_px()
        || shares_height(style)
            && tree
                .parent(node)
                .is_some_and(|above| is_column(tree.style(above)))
}

/// Whether the box takes a share of a column that does not follow its content (CSS Flexbox 1 §4.5,
/// §7.2).
#[inline]
fn shares_height(style: &BoxStyle) -> bool {
    let is_given = |v: LengthValue| v.is_nonneg_finite_px();
    (is_given(style.flex_basis) || style.flex_basis.is_percentage())
        && (is_given(style.min_size[1])
            || style.min_size[1].is_auto() && style.is_scroll_container())
        && !matches!(style.position, Position::Absolute | Position::Fixed)
}

fn is_column(style: &BoxStyle) -> bool {
    matches!(style.display, Display::Flex | Display::InlineFlex)
        && style.flex_direction.is_column()
        && style.writing == Writing::default()
}

/// What no box reads of those inside a box: nothing, or their baselines and then how far those of
/// each other position reach.
#[derive(Clone, Copy)]
pub(crate) struct Unread(pub(crate) u8);

impl Unread {
    pub(crate) const NEVER_NOTED: u64 = u64::MAX;
    pub(crate) const NOTHING: Self = Self(0);
    const BASELINE: u8 = 0b0001;
    const STATIC: u8 = 0b0010;
    const ABSOLUTE: u8 = 0b0100;
    const FIXED: u8 = 0b1000;
    pub(crate) const ALL: Self = Self(0b1111);

    /// Of a measured box itself, which holds no boxes: whether it is unread, and whether its lines
    /// can reach past it.
    pub(crate) fn of_measured(is_unread: bool, can_overflow: bool) -> Self {
        Self(u8::from(is_unread) | u8::from(can_overflow) << 1)
    }

    pub(crate) fn is_measured_unread(self) -> bool {
        self.0 & 1 != 0
    }

    pub(crate) fn can_overflow(self) -> bool {
        self.0 & 2 != 0
    }

    /// Whether nobody reads the baseline of a box in it, or how far the lines of that box reach where
    /// they can reach past it.
    pub(crate) fn covers(self, own: Role, can_overflow: bool) -> bool {
        self.0 != 0 && (own.clips || !can_overflow || self.lets_out(own))
    }

    /// Whether nobody reads how far a box in it reaches.
    fn lets_out(self, own: Role) -> bool {
        let one = match own.position {
            Position::Absolute => Self::ABSOLUTE,
            Position::Fixed => Self::FIXED,
            Position::Static | Position::Relative | Position::Sticky => Self::STATIC,
        };
        self.0 & one != 0
    }

    /// In a box whose own baseline is unread, in a parent in which this is.
    #[inline]
    pub(crate) fn inside(self, style: &BoxStyle) -> Self {
        if self.0 == 0 || Role::changes_nothing(style) {
            return self;
        }
        let own = Role::of(style);
        if own.reads_overflow {
            return Self(Self::BASELINE);
        }
        let hides = own.clips || self.lets_out(own);
        let kept = if own.position == Position::Static {
            Self::ABSOLUTE | Self::FIXED
        } else {
            Self::FIXED
        };
        let hidden = if hides {
            Self::STATIC | (Self::ABSOLUTE & !kept)
        } else {
            0
        };
        Self(Self::BASELINE | self.0 & kept | hidden)
    }
}

/// Whether nobody reads more of the measured box than its size, where that is given.
#[inline]
pub fn is_unread(tree: &dyn LayoutTree, node: NodeKey, style: &BoxStyle) -> bool {
    has_given_height(tree, node, style) && !style.leaf_sizing.is_replaced() && tree.is_unread(node)
}

/// The answer to a question that gives both sizes, where nobody reads more than those.
#[inline]
pub(super) fn given_size(
    ctx: &StepContext<'_>,
    style: &BoxStyle,
    known: [Option<U>; 2],
) -> Option<LeafMetrics> {
    let [Some(width), Some(height)] = known else {
        return None;
    };
    is_unread(ctx.tree, ctx.node, style).then(|| LeafMetrics {
        baseline: Some(Baselines::UNREAD),
        ..LeafMetrics::fixed([width, height])
    })
}

/// The measured boxes of given height in a box that an edit changes, and whether each was read by its
/// size alone.
#[derive(Default)]
pub(crate) struct GivenHeights(Vec<(NodeKey, bool)>);

impl SimpleTree {
    fn is_unread_now(&self, node: NodeKey) -> bool {
        is_unread(self, node, self.style(node))
    }

    /// Those in `node`, before it gets another parent.
    pub(crate) fn given_heights(&self, node: NodeKey) -> GivenHeights {
        let mut found = Vec::new();
        let mut stack = vec![node];
        while let Some(node) = stack.pop() {
            if self.has_measured_leaf(node) {
                let style = self.style(node);
                if style.size[1].is_nonneg_finite_px() || shares_height(style) {
                    found.push((node, self.is_unread_now(node)));
                }
            } else {
                stack.extend_from_slice(self.children(node));
            }
        }
        GivenHeights(found)
    }

    /// Those in the children of `node`, before it is removed and each becomes a root.
    pub(crate) fn given_heights_below(&self, node: NodeKey) -> GivenHeights {
        let below = self.children(node).iter();
        GivenHeights(
            below
                .flat_map(|&child| self.given_heights(child).0)
                .collect(),
        )
    }

    /// Whether `node` with this style reads its boxes, or is read, otherwise than now.
    pub(crate) fn reads_otherwise(&self, node: NodeKey, style: &BoxStyle) -> bool {
        let old = self.style(node);
        let differ = || Role::of(old) != Role::of(style);
        let same = Role::has_same_source(old, style);
        debug_assert!(!same || !differ(), "a role reads more of a style");
        !same && differ()
    }

    /// Reports the boxes that are now asked for more or for less than before the edit.
    pub(crate) fn asked_otherwise(
        &mut self,
        GivenHeights(boxes): GivenHeights,
        mut crossed: Option<&mut impl FnMut(NodeKey)>,
    ) {
        for (node, by_size) in boxes {
            if self.is_unread_now(node) != by_size {
                match &mut crossed {
                    Some(on_crossed) => on_crossed(node),
                    None => self.touch(node),
                }
            }
        }
    }
}
