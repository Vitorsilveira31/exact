//! What a flex container records of each item it read, for a later edit to ask again.
use super::grower::records_heights_inside;
use super::support::{SimpleItem, SimpleLine};
use crate::distribution::factor;
use crate::geometry::*;
use crate::simple_inline::cold_path;
use exact_layout::*;

/// Out of line: a first layout records nothing.
#[inline(never)]
#[allow(clippy::too_many_arguments)]
pub(super) fn record_flex_child_obs(
    node: NodeKey,
    my_serial: u64,
    keeps_run: bool,
    a: usize,
    b: usize,
    (line, single_line): (&SimpleLine, bool),
    room: i64,
    c_inner: [Option<U>; 2],
    c_definite: [bool; 2],
    it: &SimpleItem,
    child_id: FragmentId,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
) {
    let given = [it.given(0), it.given(1)];
    debug_assert_eq!(
        given,
        (ctx.arena).with_space(child_id, |_, space| space.fixed.map(|size| size.is_some()))
    );
    // An automatic minimum is no more than the item's own size or maximum. It can have raised
    // a smaller base size to that, which also counts where a row breaks its lines. An item that
    // would shrink to its minimum is not laid out here.
    let outer = |inner| inner + it.edges[a];
    let hides_no_minimum = |size| outer(it.base) >= size || single_line && outer(it.target) > size;
    let grow = factor(it.grow);
    // An empty box has the widths of its edges, which nothing had to measure.
    let empty = !it.is_leaf() && !it.is_container();
    // Tracks that a grid is given later are its content.
    let empty_grid = empty && it.child_display == Display::Grid;
    let mut main_ok = !given[a]
        || (!it.obs_content_main()
            && !empty_grid
            && !it.has_ratio()
            && (!it.needs_auto_min() || it.minimum_within(a, hides_no_minimum)));
    // Laid out at its natural width, an item's layout alone does not show its minimum.
    let reads_minimum = it.shrinks() && ctx.tree.style(it.node).automatic_content_minimum(0);
    let layout = ColdObs {
        max_content_only: it.min_deferred(),
        ..ColdObs::layout(
            (node, Solver::Flex, my_serial),
            (it.node, it.child_display.child_solver(), it.obs_serial),
            child_id,
        )
    };
    let record = |obs: ColdObs, cold: &mut ColdContext<'_>| {
        if !keeps_run || !it.obs_reused_prev() || !cold.observed(&obs) {
            cold.record_obs(obs);
        }
    };
    // The layout of most items shows all that the line read of them. What follows adds nothing
    // to those, which a development build checks.
    let shown = main_ok
        && (given[0] || !reads_minimum)
        && !it.takes_widest()
        && if a == 0 {
            !given[1] || it.cross_known.is_some() || single_line && c_inner[1].is_some()
        } else {
            given[0]
                && c_inner[0].is_some()
                && !it.measured_unconstrained()
                && if it.stretch() {
                    single_line
                } else {
                    it.size[0].is_some()
                }
        };
    if shown && !cfg!(debug_assertions) {
        return record(layout, cold);
    }
    // Each item of a column as wide as its content is measured at its own width, whether the column
    // wraps or not.
    let single_line = single_line || a == 1 && c_inner[0].is_none();
    let mut content_height = false;
    // Stretched to its line or to the widest item, an item does not have the width at which its
    // height was measured.
    let keeps_width = !it.stretch() || single_line && !it.takes_widest();
    if !main_ok
        && a == 1
        && given[1]
        && keeps_width
        && !it.size[1].is_some()
        && !it.max[1].is_some()
    {
        content_height = it.is_container()
            || it.is_leaf() && !c_definite[1] && {
                let natural = it.nat_h + it.edges[1];
                // The line weighed the height without a limit, which counts where other items
                // grow too, or where it shrinks: at its minimum an item takes part in that, and
                // under it does not (CSS Flexbox 1 §9.7 step 2).
                let weighed = !it.obs_content_main()
                    || grow > 0. && (grow < 1. || grow < line.grow_total)
                    || room < 0 && it.shrink > 0.;
                let held = natural <= it.min[1] && it.min[1] > it.edges[1];
                it.target + it.edges[1] == it.clamp(1, natural) && !(held && weighed)
            };
        main_ok = content_height;
    }
    // A wrapping column takes an item's height from a layout at the width it offers, and then
    // stretches the item to its line. No record holds the first layout.
    main_ok &= !(a == 1 && !single_line && it.stretch());
    main_ok &= given[0] || !reads_minimum;
    // Its limits hide the flex base size the line weighed.
    let base_hidden = || {
        let natural = it.nat_w + it.edges[0];
        let held = it.min[0] > it.edges[0] && natural <= it.min[0];
        let grow = factor(it.grow);
        let Some(max) = it.max[0].get() else {
            return it.shrinks() && held || grow > 0. && natural <= it.min[0];
        };
        // Content as wide as the maximum has a share of the line's `room`, and wider content has
        // none. The line comes out the same if that share is more than a rounding and no other
        // limit counts: the item is then held at its maximum before the others get theirs.
        let held_at_once =
            || line.grow_clamped == 1 && room as f64 * grow >= 2. * line.grow_total.max(1.);
        it.shrinks() && (held || max <= natural)
            || grow > 0.
                && (natural <= it.min[0] || max <= it.min[0] || max <= natural && !held_at_once())
    };
    let is_image = || ctx.tree.style(it.node).leaf_sizing.is_replaced();
    let intrinsic_main = a == 0
        && (it.is_leaf() || empty_grid)
        && !main_ok
        && (given[0] || reads_minimum)
        && (it.measured_unconstrained() || empty_grid || !it.basis_definite() && is_image())
        && !it.has_ratio()
        && !it.nat_block_cap.is_some()
        && !it.size[0].is_some()
        && !base_hidden();
    // A column can fix the final width to a fit-content measurement. Replaying
    // that fixed width alone cannot detect a change in the intrinsic widths.
    // A column of unknown width takes the widest of them.
    let gives_cross = a == 1 && single_line && c_inner[0].is_none();
    let fitted_cross = a == 1
        && it.measured_unconstrained()
        && (it.cross_known.is_some() || gives_cross && it.is_leaf())
        || a == 1
            && empty
            && !it.size[0].is_some()
            && (gives_cross || empty_grid && !(it.stretch() && single_line));
    let mut intrinsic_sizes = (intrinsic_main || fitted_cross).then(|| MinMaxSizes {
        min_content: it.clamp(0, it.nat_min_w + it.edges[0]),
        max_content: it.clamp(0, it.nat_w + it.edges[0]),
    });
    main_ok |= intrinsic_main;
    // A record can ask a container for its max-content width again, but not for its minimum.
    // A resize that records at once leaves a row's width out: each one would write it again, for
    // no edit.
    let mut widest = false;
    if it.takes_widest() {
        cold_path();
        let kept =
            || !cold.resizes_at_once() || ctx.tree.style(it.node).size[0].is_intrinsic_keyword();
        widest = given[0]
            && (a == 1 || a == 0 && !reads_minimum && !it.has_ratio() && !base_hidden() && kept());
        main_ok |= widest && a == 0;
    }
    let fitted_container = || {
        a == 1
            && it.is_container()
            && !(it.stretch() && single_line)
            && !it.size[0].is_some()
            && !widest
    };
    let mut cross_ok = !given[b]
        || (!fitted_container()
            && (it.cross_known.is_some() || fitted_cross || (single_line && c_inner[b].is_some())));
    // A stretched container of a row takes the height of the line, which weighed its own.
    if !cross_ok && a == 0 && it.is_container() && !c_inner[1].is_some() && !it.size[1].is_some() {
        (content_height, cross_ok) = (true, true);
    }
    // The content height an item was laid out at becomes definite in a column of a definite
    // height, and stretched in a row. Its layout must then stand.
    let height_is_definite = if a == 1 { c_definite[1] } else { it.stretch() };
    debug_assert!(
        !it.is_container()
            || given[1]
            || !height_is_definite
            || stands_at_content_height(ctx.tree, ctx.arena, it.node, a == 1)
    );
    // Where the content of an item only had to allow the width it has, a record holds that.
    let mut allows = false;
    if it.takes_offer() && fitted_container() && main_ok && intrinsic_sizes.is_none() {
        cold_path();
        let width = it.cross_known.get();
        allows = width.is_some();
        intrinsic_sizes = width.map(|width| MinMaxSizes {
            min_content: width,
            max_content: width,
        });
    }
    // Wider than its column, it has its minimum, and the record holds both widths.
    if it.nat_min_w > ZERO && fitted_container() && main_ok && intrinsic_sizes.is_none() {
        cold_path();
        cross_ok = true;
        intrinsic_sizes = Some(MinMaxSizes {
            min_content: it.clamp(0, it.nat_min_w + it.edges[0]),
            max_content: it.clamp(0, it.nat_w + it.edges[0]),
        });
    }
    if !main_ok && a == 0 && cross_ok && it.needs_auto_min() && !reads_minimum {
        cold_path();
        // The line found the automatic minimum to be no more than the least size it `tried`, or
        // that of a container than the base size. `U::MAX` stands for the item's own maximum,
        // which is then its target.
        let fits = (it.tried.get())
            .or((it.is_container() && it.min_content_main <= it.base).then_some(it.base))
            .filter(|_| !it.obs_content_main() && !it.has_ratio());
        debug_assert!(fits.is_none() || it.basis_definite());
        // Where the item's own size or maximum is no more than that, its content can be over it.
        let fits = (fits.map(|fits| fits.min(it.target)))
            .filter(|&fits| it.content_minimum(0, U::MAX) > fits);
        if let Some(fits) = fits {
            allows = true;
            intrinsic_sizes = Some(MinMaxSizes {
                min_content: outer(fits),
                max_content: U::MIN,
            });
        }
    }
    let ineligible = !(main_ok && cross_ok) && !allows;
    if widest && !ineligible && intrinsic_sizes.is_none() {
        intrinsic_sizes = Some(MinMaxSizes {
            min_content: ZERO,
            max_content: it.clamp(0, it.nat_w + it.edges[0]),
        });
    }
    let mut obs = ColdObs {
        ineligible,
        content_height: match content_height && !ineligible {
            true => ContentHeight::Asked,
            false => ContentHeight::Unread,
        },
        intrinsic_sizes,
        max_content_only: !allows && (it.min_deferred() || widest),
        allows,
        ..layout
    };
    let asked = obs.content_height == ContentHeight::Asked;
    let added = obs.ineligible || asked || obs.intrinsic_sizes.is_some();
    debug_assert!(
        !shown || !added && !allows && obs.max_content_only == it.min_deferred(),
        "its layout does not show all that the line read of {:?}",
        it.node
    );
    if asked && it.is_container() {
        // Only one item of a settled line grows.
        let settled = line.settled && ctx.tree.style(it.node).flex_grow > 0.;
        let recorded = || records_heights_inside(ctx.tree, ctx.arena, child_id, cold);
        debug_assert!(!settled || line.reads_inside || recorded());
        if settled && (!line.reads_inside || recorded()) {
            obs.content_height = ContentHeight::Shown;
        }
        cold.note_content_height();
    }
    record(obs, cold);
}
