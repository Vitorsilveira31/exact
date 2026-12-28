//! A chain of wrappers: blocks as large as the box around them that hold one child each.
use super::*;

/// How many wrappers one call lays out.
const CHAIN: usize = 4;

/// Lays out `first`, a wrapper, and those it holds in one go. Each gives its child the space that
/// it got itself, so that only the box in the last one is a question. The box around `first` is
/// `width` wide, and held it at `index` in its layout `prev`. At the same width as then it can
/// stand, and `None` leaves it to the usual way, as it does any other chain. `Some(None)` declines.
#[inline(never)]
pub(super) fn solve_wrappers(
    first: (NodeKey, &NodeInfo<'_>),
    (prev, index, width): (Option<FragmentId>, usize, U),
    sp: &ConstraintSpace,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
    depth: u8,
) -> Option<Option<(FragmentId, u64, ChildSummary)>> {
    let (tree, arena, calc) = (ctx.tree, ctx.arena, ctx.tree.calc_table());
    let height = sp.percent_basis[1]?;
    if prev.is_some_and(|prev| arena.with(prev, |f| f.size.width) == width) {
        return None;
    }
    let whole = ConstraintSpace {
        available: [width, height].map(Available::Definite),
        percent_basis: [Some(width), Some(height)],
        env: sp.env,
        ..Default::default()
    };
    if width <= Z
        || height <= Z
        || budget.remaining < 7 * CHAIN as u32
        || *sp != whole
        || depth >= cold.depth()
        || cold.is_declined(first.0, || false)
        || tree.text_style(first.0).properties.is_some()
    {
        return None;
    }
    // What an edit held below a wrapper is put in its answers before it runs again.
    if let Some(id) = cold.lookup_cached(ctx, first, sp) {
        return Some((arena.read_child(id, first.1.style)).map(|child| (id, 0, child)));
    }
    let mut chain = [(first.0, *first.1); CHAIN];
    let mut len = 1;
    let (ch, cinfo) = loop {
        let ch = chain[len - 1].1.children[0];
        let info = tree.node_info(ch);
        let next =
            len < CHAIN && info.is_wrapper() && usize::from(depth) + len < cold.depth().into();
        if !next || cold.is_declined(ch, || false) || tree.text_style(ch).properties.is_some() {
            break (ch, info);
        }
        cold.renew(tree, ch);
        chain[len] = (ch, info);
        len += 1;
    };
    let cs = cinfo.style;
    if cs.display == Display::None || cs.inset != [LengthValue::Auto; 4] || cs.uses_stretch(1) {
        return None;
    }
    let m = block_margins(cs, Some(width), calc).ok()?;

    let in_slot = |parent, index, node| Some(arena.prev_child_at(parent, index, node)?.0);
    let mut earlier = prev.and_then(|prev| in_slot(prev, index, first.0));
    for next in &chain[1..len] {
        earlier = earlier.and_then(|earlier| in_slot(earlier, 0, next.0));
    }
    let strut = margin(MarginStrut::default(), m.top);
    let space = in_flow_space(cs, &cinfo, m, width, Some(height), strut, sp.env, calc);
    let slot = earlier.map(|earlier| (earlier, 0));
    let last = depth + len as u8 - 1;
    let reused = cold.reuse_child(ctx, slot, (ch, &cinfo), &space);
    let solved = match reused {
        Ok((id, _))
            if slot.is_none() && simple_child(tree, ch, &cinfo, cold).is_none()
                || !reusable_child_style_ok(cs, &cinfo) =>
        {
            arena.release(id);
            None
        }
        Ok((id, _)) => arena.read_child(id, cs).map(|child| (id, 0, child)),
        Err(earlier) => match simple_child(tree, ch, &cinfo, cold) {
            Some(source) => {
                let child = (ch, &cinfo, source);
                solve_simple_child(child, &space, earlier, ctx, cold, budget, last)
            }
            None => {
                cold.note_misfit(chain[len - 1].0);
                None
            }
        },
    };
    let Some((mut child, mut run, answer)) = solved else {
        if cold.take_transient_decline() {
            cold.mark_transient_decline();
        } else {
            chain[..len].iter().for_each(|b| cold.mark_declined(b.0));
        }
        return Some(None);
    };

    // The page's top margin leaves every wrapper, whose height keeps the bottom one in.
    let lead = if answer.self_collapsing {
        sum(margin(join(strut, answer.end_margin_strut), m.bottom))
    } else {
        let own = answer
            .bfc_block_offset
            .filter(|_| !space.new_formatting_context);
        own.unwrap_or(sum(strut))
    };
    let mut offset = point(margin_start(cs, m, width, answer.size.width), Z);
    let mut content = ScrollContent::default();
    content.include(answer.overflow, offset);
    let size = LayoutSize { width, height };
    let overflow = content.border_overflow(size);
    let baselines = Baselines {
        first: answer.baselines.first,
        last: super::super::alignment_baseline(cs.display, answer.baselines),
        ..Default::default()
    };
    let mut below = (ch, cs.display.child_solver());
    for (node, info) in chain[..len].iter().rev() {
        // At another width than before, its run is a new one.
        let serial = cold.alloc_serial();
        if cold.recording_obs() {
            cold.record_obs(ColdObs::layout(
                (*node, Solver::Block, serial),
                (below.0, below.1, run),
                child,
            ));
        }
        let mut children = ChildList::with_hint(1);
        children.push_retained(
            arena,
            PlacedChild {
                fragment: child,
                offset,
            },
        );
        let fragment = Fragment {
            node: *node,
            size,
            children,
            baselines,
            overflow,
            bfc_block_offset: Some(lead),
            proof: HeightProof::Definite,
            ..Default::default()
        };
        child = arena.insert_box(None, sp, info, fragment);
        cold.set_last_serial(serial);
        (offset, below, run) = (point(Z, Z), (*node, Solver::Block), serial);
        budget.charge(6);
        #[cfg(debug_assertions)]
        {
            budget.layout_work.child_questions += 1;
        }
    }
    let answer = ChildSummary {
        size,
        overflow,
        baselines,
        self_collapsing: false,
        end_margin_strut: MarginStrut::default(),
        bfc_block_offset: Some(lead),
        proof: HeightProof::Definite,
    };
    Some(Some((child, run, answer)))
}
