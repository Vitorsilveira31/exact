//! Whether a box reads the size it is given, so that a size that becomes definite changes its layout.
use super::support::*;
use super::*;

/// How many levels below a box to look for a reader of its size. Below them one is assumed.
const READER_LEVELS: u8 = 16;

/// Whether making `node`'s cross axis `axis` definite can be observed by its own gap or by any
/// unshielded descendant percentage/calc length on `axis`. With `same_height`, `node` was laid
/// out at its automatic height, no maximum held it below its content, and it keeps that height.
/// Only resizes keep the answer, as they ask again: elsewhere that costs more than most searches.
pub(super) fn reads_incoming_percent(
    ctx: &StepContext<'_>,
    cold: &ColdContext<'_>,
    node: NodeKey,
    axis: usize,
    same_height: bool,
) -> bool {
    let tree = ctx.tree;
    let info = tree.node_info(node);
    if !info_may_read_basis(&info, axis) {
        return false;
    }
    let search = || reads_percent_inside(tree, &info, axis, same_height, READER_LEVELS);
    if axis == 0 || !cold.resizes() {
        return search();
    }
    let slot = READS_HEIGHT[usize::from(same_height)];
    ctx.arena.known(tree, node, slot, search)
}

fn reads_percent_inside(
    tree: &dyn LayoutTree,
    &NodeInfo {
        style: node_s,
        children,
        ..
    }: &NodeInfo<'_>,
    axis: usize,
    same_height: bool,
    depth: u8,
) -> bool {
    let calc = tree.calc_table();
    if node_s.gap[axis].reads_basis(calc) {
        return true;
    }
    // A percentage in a grid refers to a row, and the grid fitted its rows to the height it has.
    if axis == 1 && node_s.display == Display::Grid {
        return false;
    }
    let col_flex = axis == 1
        && matches!(node_s.display, Display::Flex | Display::InlineFlex)
        && node_s.flex_direction.is_column();
    // The only growing item of a line that does not overflow takes the space its siblings
    // leave, whether its `0%` basis is its content height or zero (CSS Flexbox 1 §9.7).
    let keeps_height = same_height && col_flex && node_s.flex_wrap == FlexWrap::Nowrap;
    // The item of a row is as high as its content or its line, and the child of a block as its
    // content. Neither changes where the box around it keeps its size. Widths are left out: to
    // count one as read costs at most a second layout.
    let ends = axis == 1 && !col_flex && matches!(node_s.display, Display::Block | Display::Flex);
    let sole_grower = || children.iter().filter(|&&c| grows(tree, c)).count() == 1;
    for &ch in children {
        // Without a reader in the summary, only the basis of a column's item can read a height.
        // It is then counted as a width.
        let info = tree.node_info(ch);
        let counted = info.deps.reads_basis(axis, false);
        if !counted
            && (axis == 0
                || !info.deps.reads_basis(0, false)
                || !col_flex && !may_hold_column_basis(&info))
        {
            continue;
        }
        let cs = info.style;
        // An absolute box resolves percentages against its containing block's final size.
        if cs.display == Display::None
            || matches!(cs.position, Position::Absolute | Position::Fixed)
        {
            continue;
        }
        let basis = col_flex && (cs.flex_basis.reads_basis(calc) || cs.flex_basis.is_stretch());
        let fills = basis && keeps_height && fills_column(cs, calc) && sole_grower();
        if basis && !fills {
            return true;
        }
        if !counted && (info.children.is_empty() || !may_hold_column_basis(&info)) {
            continue;
        }
        if cs.writing.mode != WritingMode::HorizontalTb {
            return true;
        }
        let in_flow = |s: &BoxStyle| s.display != Display::None && exact_layout::in_flow(s);
        let full = keeps_height
            && counted
            && keeps_item_full(node_s)
            && is_full_height(cs)
            && children.iter().filter(|&&c| in_flow(tree.style(c))).count() == 1;
        let reads_itself = if !counted || full {
            false
        } else if fills {
            reads_block_basis_beside_height(cs, calc)
        } else if axis == 1 {
            own_reads_block_basis(cs, col_flex, calc)
        } else {
            let own = cs.dependencies(calc);
            own.percentage[0] != 0 || own.calc[0] != 0
        };
        if reads_itself {
            return true;
        }
        // A box whose width follows from a height can have another one once the row around it is
        // given its height. A block gives that only to percentages, and the lines of a wrapping row
        // stay as high as their items.
        if ends && (info.hints.intrinsic_depends_on_block == 0 || !gives_items_height(node_s)) {
            continue;
        }
        // A flex basis replaces the height of a column's item.
        if cs.size[axis].is_nonneg_finite_px()
            && (!col_flex || cs.flex_basis.is_auto())
            && matches!(
                cs.display,
                Display::Block | Display::Flex | Display::Grid | Display::GridLanes
            )
            && !cs.uses_ratio()
            && !matches!(cs.min_size[axis], LengthValue::Keyword(_))
            && !matches!(cs.max_size[axis], LengthValue::Keyword(_))
            && cs.flex_item_keywords == FlexItemKeywords::default()
        {
            continue;
        }
        // No sibling that shares the column's height reads it, so this one keeps its own.
        let same_height = keeps_height
            && (fills
                || full
                || cs.size[1].is_auto() && (cs.flex_basis.is_auto() || cs.flex_basis.is_zero_px()))
            && cs.max_size[1].is_auto();
        if depth == 0 || reads_percent_inside(tree, &info, axis, same_height, depth - 1) {
            return true;
        }
    }
    false
}

/// Whether an item laid out at its content's main size, which it keeps, lays out differently
/// once that size is definite.
pub(super) fn reads_main(
    it: &SimpleItem,
    a: usize,
    ctx: &StepContext<'_>,
    cold: &ColdContext<'_>,
) -> bool {
    it.reads_definite_main()
        && (a == 0 || reads_incoming_percent(ctx, cold, it.node, 1, !it.max[1].is_some()))
}

pub(super) fn grows(tree: &dyn LayoutTree, item: NodeKey) -> bool {
    let s = tree.style(item);
    s.flex_grow > 0. && s.display != Display::None && in_flow(s)
}
