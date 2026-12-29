//! Stateless sibling stacking-order rules (LLP 1083.000).
//!
//! Pure `#![no_std]` (`alloc`) functions shared by `exact-kernel`,
//! `exact-core-engine`, and static/native hosts.

use alloc::vec::Vec;

/// Authored `z-index` is clamped to this. The values above it are reserved
/// for the host: the Arrange lift on every host and, on the web, the
/// development tools (§3.7).
pub const Z_MAX: i32 = i32::MAX - 2;

/// A node's paint facts of its own (§2.1).
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct Own {
    /// Its used `position` is not `static`; a root counts.
    pub positioned: bool,
    /// A stacking context by its own values or by host policy (D2, D3).
    pub stacks: bool,
    /// Its applicable `z-index`: authored, on a positioned box or a flex or
    /// grid item, clamped to ±[`Z_MAX`].
    pub z: Option<i32>,
    /// It stacks only by host policy, motion or structure (D2, D3), not by
    /// CSS it carries: the web writes `isolation: isolate` for it.
    pub policy: bool,
    /// Outside the box tree's painting (an element inside an `svg`, a
    /// head, a top-layer dialog or popover): no rank, no isolation, nothing
    /// escapes it into its parent.
    pub outside: bool,
    /// Its `order` among its flex or grid siblings. An absolutely positioned
    /// box, like a child of a block, has 0.
    pub order: i32,
}

impl Own {
    /// It paints at level 0 when it is not in flow: positioned with no
    /// non-zero `z`, or stacking with `z` 0 or none.
    pub fn level0(&self) -> bool {
        let nonzero = matches!(self.z, Some(z) if z != 0);
        (self.positioned || self.stacks) && !nonzero
    }

    fn traps(&self, isolated: bool) -> bool {
        self.stacks || isolated
    }
}

/// What a node lets escape into its parent's painting (§2.2).
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct Potentials {
    /// A non-zero `z-index` that nothing between traps.
    pub z: bool,
    /// Something at level 0 that nothing between traps, not under a
    /// positioned box within the node.
    pub level0: bool,
    /// Its children's ranks come from `order` ([`place_by_order`]). They mean
    /// nothing outside it, so a host that flattens boxes keeps this one.
    pub ordered: bool,
}

/// One child's record, once its parent's list is decided.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct Child {
    /// Its own facts.
    pub own: Own,
    /// Whether its parent's list isolates it.
    pub isolated: bool,
    /// What its own children let escape into it.
    pub potentials: Potentials,
}

/// What `child` contributes to its parent's potentials.
pub fn contribution(child: &Child) -> Potentials {
    let Child {
        own,
        isolated,
        potentials,
    } = *child;
    if own.outside {
        return Potentials::default();
    }
    let open = !own.traps(isolated);
    Potentials {
        z: matches!(own.z, Some(z) if z != 0) || (open && potentials.z),
        // An isolated box is a stacking context at level 0 itself.
        level0: own.level0() || isolated || (open && !own.positioned && potentials.level0),
        ordered: false,
    }
}

/// A node's potentials: the OR of its children's contributions.
pub fn potentials(children: &[Child]) -> Potentials {
    children
        .iter()
        .map(contribution)
        .fold(Potentials::default(), |a, c| Potentials {
            z: a.z || c.z,
            level0: a.level0 || c.level0,
            ordered: false,
        })
}

/// Which of a parent's children the web isolates, left to right (§2.3):
/// (z) a non-stacking child that lets a non-zero `z-index` escape; (a) a
/// static, non-stacking child that lets something at level 0 escape, after
/// a sibling that is positioned, stacks, is isolated or leaks; (b) a static,
/// non-stacking child after a sibling that leaks.
pub fn decide(children: &[(Own, Potentials)]) -> Vec<bool> {
    children
        .iter()
        .map(placement())
        .map(|p| p.isolated)
        .collect()
}

/// A child's place among its siblings (§2.4), as an integer twice the rank:
/// a non-zero `z` is `2z`, rank ½ is 1, in flow is 0. Lossless, and the
/// encoding the Apple batch carries.
pub fn rank(own: &Own, isolated: bool) -> i64 {
    match own.z {
        Some(z) if z != 0 => 2 * i64::from(z),
        _ if own.outside => 0,
        _ if own.positioned || own.stacks || isolated => 1,
        _ => 0,
    }
}

/// One node's answer.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct Placed {
    /// The web isolates it.
    pub isolated: bool,
    /// Twice its rank among its siblings ([`rank`]).
    pub rank: i64,
    /// It stacks only by policy ([`Own::policy`]): the web writes
    /// `isolation: isolate` for it whether or not it is isolated.
    pub policy: bool,
}

/// Each child's answer when none has an `order`.
pub fn place(children: &[(Own, Potentials)]) -> Vec<Placed> {
    children.iter().map(placement()).collect()
}

fn placement() -> impl FnMut(&(Own, Potentials)) -> Placed {
    // Whether an earlier sibling is positioned, stacks, is isolated or leaks;
    // and whether one leaks.
    let (mut layered, mut leaked) = (false, false);
    move |(own, pot)| {
        let free = !own.stacks && !own.outside;
        let stat = !own.positioned;
        let isolated =
            free && (pot.z || (stat && pot.level0 && (layered || leaked)) || (stat && leaked));
        let leaks = stat && free && !isolated && pot.level0;
        layered |= !own.outside && (own.positioned || own.stacks || isolated || leaks);
        leaked |= leaks;
        Placed {
            isolated,
            rank: rank(own, isolated),
            policy: own.policy,
        }
    }
}

/// Each child's answer when `order` places some of them. Within a stacking level, siblings
/// paint in order-modified document order (CSS Display 3, "Display Order"). Numbering the
/// distinct pairs of level and `order` keeps one rank for a host to sort by. A child in flow
/// with no `order` stays at 0, and none has level 0's 1. As in [`rank`], a rank from a
/// `z-index` is even. The others are odd, so a host can tell a raised panel from an item.
pub fn place_by_order(children: &[(Own, Potentials)]) -> Vec<Placed> {
    let mut sorted: Vec<usize> = (0..children.len()).collect();
    sorted.sort_by_key(|&i| children[i].0.order);
    let mut out = alloc::vec![Placed::default(); children.len()];
    let mut place = placement();
    let mut levels = Vec::with_capacity(children.len() + 1);
    levels.push((0, 0));
    for i in sorted {
        out[i] = place(&children[i]);
        levels.push((out[i].rank, children[i].0.order));
    }
    levels.sort_unstable();
    levels.dedup();
    let at = |pair| levels.partition_point(|&level| level < pair) as i64;
    let zero = at((0, 0));
    for (placed, (own, _)) in out.iter_mut().zip(children) {
        let from_z = placed.rank & 1 == 0 && placed.rank != 0;
        placed.rank = match at((placed.rank, own.order)) - zero {
            0 => 0,
            place => 2 * place + i64::from(!from_z),
        };
    }
    out
}

/// Whether the platform button paints a stacking context for its look and state.
pub fn button_policy(style: &str, disabled: bool) -> bool {
    style.ends_with("glass") || disabled && !matches!(style, "bordered" | "gray")
}

/// Full stacking excludes metadata, SVG elements and top-layer boxes.
/// Keep the property reads lazy so the scene only reads the columns it needs.
#[macro_export]
macro_rules! outside_paint_order {
    ($kind:expr, $tag:expr, $popover:expr $(,)?) => {
        $kind.is_some_and(|k| k.is_metadata() || k.is_svg_element())
            || $tag.is_some_and(|s| s == "dialog")
            || $popover
    };
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A box outside the painting neither isolates nor counts as an earlier sibling.
    #[test]
    fn siblings_ignore_a_box_outside_the_painting() {
        let own = |order| Own {
            order,
            ..Own::default()
        };
        let level0 = Potentials {
            level0: true,
            ..Potentials::default()
        };
        let rows = |orders: [i32; 3]| {
            let outside = Own {
                outside: true,
                positioned: true,
                ..own(orders[0])
            };
            let escapes = Potentials { z: true, ..level0 };
            [
                (outside, escapes),
                (own(orders[1]), level0),
                (own(orders[2]), Potentials::default()),
            ]
        };
        let answers = |placed: Vec<Placed>| -> Vec<_> {
            placed.iter().map(|p| (p.isolated, p.rank)).collect()
        };
        let written = rows([0; 3]);
        assert_eq!(decide(&written), [false, false, true]);
        assert_eq!(
            answers(place(&written)),
            [(false, 0), (false, 0), (true, 1)]
        );
        let mut reversed = rows([-2, -1, 0]);
        reversed.reverse();
        assert_eq!(
            answers(place_by_order(&reversed)),
            [(true, 3), (false, -1), (false, -3)]
        );
    }
}
