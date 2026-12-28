use super::*;

impl LayoutJob {
    /// A turn that only gives `leaf` another source changes the content widths of no boxes but
    /// those around it: the others keep those of the turn before.
    pub(super) fn keep_widths_beside(&mut self, leaf: NodeKey) {
        let turn = self.tree.turn();
        let Some(work) = &mut self.state.spare_work else {
            return;
        };
        if work.memos_of.0 .0 + 1 < turn.0 {
            return;
        }
        work.memos_of.0 = turn;
        let mut around = Some(leaf);
        while let Some(node) = around {
            work.intrinsic_memos.set_aside(node);
            around = self.tree.parent(node);
        }
    }

    /// Records the layout a root's last run accepted.
    pub(super) fn record_root(
        &mut self,
        node: NodeKey,
        solver: Solver,
        space: SpaceId,
        id: FragmentId,
    ) {
        let input = CacheInput::Box(CacheKind::Layout, space, self.tree.epoch(node));
        let run = self.state.last_root_run_serial;
        let run = (run != 0).then_some(run);
        let answer = FrameAnswer::Layout(id);
        self.asking()
            .record_observation(None, node, solver, input, answer, run);
    }

    /// Run a single isolated question on `node` (preserving `space.layout_root`) without
    /// updating `self.state.accepted` or running `ReceiptDiffJob`. `joins` is the
    /// serial its run shares with those of the parent's other questions.
    pub(super) fn run_isolated<'a>(
        &'a mut self,
        node: NodeKey,
        solver: Solver,
        kind: QuestionKind,
        joins: Option<u64>,
        slices: &'a LayoutCheckpoints,
        counts: &'a mut RevalidationResult,
    ) -> impl core::future::Future<Output = Result<FrameAnswer, LayoutRefusal>> + 'a {
        self.state.last_root_run_serial = 0;
        let mut work = self.state.work();
        work.joins = joins;
        work.preserve_layout_root = true;
        // A polled layout records each answer in the step that produced it. A second
        // flush over unrecorded answers must wait for the same settle (LLP 1186.006 D2).
        let deferred = self.state.deferred.roots.contains(&node);
        work.record_observations = !deferred
            && (!slices.unbounded()
                || self.state.accepted_roots.contains_key(&node)
                || self.state.caches.observation(&node).is_some());
        if !work.record_observations && !deferred {
            self.state.deferred.roots.push(node);
        }
        let env = match &kind {
            QuestionKind::Layout(space) | QuestionKind::Measure(space) => space.env,
            QuestionKind::Intrinsic(input) => input.env,
        };
        let turn = self.tree.turn();
        let (made, made_env) = work.memos_of;
        // A turn that only changes a root changes few content widths.
        let resizes = self.state.deferred.collecting.is_some() && made.0 + 1 == turn.0;
        let settles = self.state.deferred.settling.is_some();
        let kept = !settles && env == made_env && (made == turn || resizes);
        work.keep_memos(&self.state.arena, kept, (turn, env));
        if resizes {
            work.intrinsic_memos.forget_root(&self.tree, node);
        }
        // Ask before creating the future so it need not hold the question's space.
        let root_q = Question { solver, node, kind };
        let asked = if self.state.bookmarks.get(&node).is_some()
            && !self.tree.style(node).display.is_grid_lanes()
        {
            self.ask(&mut work, root_q, None)
        } else {
            work.pending_ask = Some(root_q);
            Ok(())
        };
        if asked.is_ok() {
            self.state.current = Some(work);
        }
        async move {
            asked?;
            let step = |budget: &mut Budget| {
                let before = budget.spent;
                let answer = self.step_until_answer(budget, counts);
                counts.spent = counts.spent.saturating_add(budget.spent - before);
                answer.transpose()
            };
            slices.advance(step).await
        }
    }

    /// The box whose solver refused last in this transaction, and why.
    pub fn refused(&self) -> Option<(NodeKey, LayoutRefusal)> {
        self.state.refused
    }

    /// How many boxes edits have asked for their widths to find that those stay.
    #[cfg(debug_assertions)]
    #[doc(hidden)]
    pub fn widths_asked_alone(&self) -> u32 {
        self.state.widths_asked_alone
    }

    /// Step an isolated `Work` until its root stack finishes and yields `FrameAnswer`.
    pub(super) fn step_until_answer(
        &mut self,
        budget: &mut Budget,
        counts: &mut RevalidationResult,
    ) -> Result<Option<FrameAnswer>, LayoutRefusal> {
        while budget.remaining > 0 {
            let Some(w) = self.state.current.as_mut() else {
                return Err(LayoutRefusal::UnsupportedSpace);
            };
            if w.pending_ask.is_some() {
                let mut w = self.state.current.take().unwrap();
                let q = w.pending_ask.take().unwrap();
                if let Err(e) = self.ask(&mut w, q, Some(budget)) {
                    self.state.refused = w.stack.last().map(|frame| (frame.node, e));
                    self.state.retire(w);
                    return Err(e);
                }
                let (cold_q, cold_leaf) = w.cold_obs.take_counts();
                if cold_q != 0 {
                    counts.child_questions = counts.child_questions.saturating_add(cold_q);
                    #[cfg(debug_assertions)]
                    {
                        budget.layout_work.child_questions =
                            budget.layout_work.child_questions.saturating_add(cold_q);
                        counts.measured_leaf_questions =
                            counts.measured_leaf_questions.saturating_add(cold_leaf);
                    }
                    #[cfg(not(debug_assertions))]
                    let _ = cold_leaf;
                }
                if w.stack.is_empty() {
                    let ans = w.answer.take().expect("isolated question answered")?;
                    self.state.recycle_work(w);
                    return Ok(Some(ans));
                }
                self.state.current = Some(w);
                continue;
            }
            if w.stack.is_empty() {
                let mut w = self.state.current.take().unwrap();
                let ans = w.answer.take().expect("isolated question answered")?;
                self.state.recycle_work(w);
                return Ok(Some(ans));
            }
            // A frame that waits for what its box saved takes a charge for each part read.
            if w.resuming.get_mut().is_some() {
                let mut w = self.state.current.take().unwrap();
                budget.charge(1);
                self.state.enter(&self.tree, &mut w);
                self.state.current = Some(w);
                continue;
            }
            let next = self.state.step_frame(&self.tree, budget);
            match next {
                FrameStep::Continue => {}
                FrameStep::Ask(q) => {
                    counts.child_questions = counts.child_questions.saturating_add(1);
                    #[cfg(debug_assertions)]
                    {
                        budget.layout_work.child_questions += 1;
                        counts.measured_leaf_questions +=
                            u32::from(self.tree.has_measured_leaf(q.node));
                    }
                    // Consume the previous answer now, even if the next question
                    // has to wait for a fresh budget.
                    let w = self.state.current.as_mut().unwrap();
                    w.clear_answer(&self.state.arena);
                    w.pending_ask = Some(q);
                }
                FrameStep::Refuse(error) => {
                    let w = self.state.current.take().unwrap();
                    self.state.refused = w.stack.last().map(|frame| (frame.node, error));
                    self.state.retire(w);
                    return Err(error);
                }
                FrameStep::Shape(inputs) => {
                    let mut w = self.state.current.take().unwrap();
                    if self.shape_sync(&mut w, inputs) {
                        self.state.current = Some(w);
                    } else {
                        self.state.retire(w);
                        return Err(LayoutRefusal::UnlinkedSolver("shaping"));
                    }
                }
                FrameStep::Finish(answer) => {
                    let mut w = self.state.current.take().unwrap();
                    self.asking().finish_frame(&mut w, answer);
                    if w.stack.is_empty() {
                        let answer = w.answer.take().unwrap()?;
                        self.state.recycle_work(w);
                        return Ok(Some(answer));
                    }
                    self.state.current = Some(w);
                }
            }
        }
        Ok(None)
    }

    /// Mark every box above a boundary that held. The walk does not stop at a marked
    /// box: a box asked since its mark is unmarked while boxes above it still are.
    pub(super) async fn mark_patched_ancestors(
        &mut self,
        child: NodeKey,
        mut node: Option<NodeKey>,
        slices: &LayoutCheckpoints,
    ) {
        // The overlay looks the parent's bookmark up, once.
        if let (Some(parent), Some(i)) = (node, self.tree.child_index(child)) {
            self.state.bookmarks.overlay(&parent, i);
        }
        let mut walked = 0;
        while let Some(id) = node {
            self.child_changed(id);
            let Some(obs) = self.state.caches.observation(&id) else {
                break;
            };
            node = obs.parent();
            if obs.held != Held::Below {
                self.state.save_observed_for_txn(id);
                self.state.any_patched_descendant = true;
                self.state.caches.observation_mut(&id).unwrap().held = Held::Below;
            }
            walked += 1;
            if walked % LEVELS == 0 {
                slices.charge().await;
            }
        }
    }

    /// Read the currently accepted fragment for `node` (works for both layout roots and
    /// short-circuited subtrees). Public for tests.
    ///
    /// What is recorded of the box can be of another layout: one that its parent tried, or one
    /// from before the parent answered from an earlier layout. So it is found in the layout of
    /// the box above it, and kept with those above until the next operation: reading many
    /// boxes takes a step for each, whatever their depth.
    /// A box moved or given another `position` in the open turn can have none until its layout.
    pub fn accepted_fragment(&self, node: NodeKey) -> Option<FragmentId> {
        if !self.tree.contains(node) {
            return None;
        }
        let mut placed = self.state.placed.borrow_mut();
        let (mut path, mut at) = (alloc::vec![], node);
        while !placed.contains_key(&at) {
            if let Some(root) = self.state.accepted_roots.get(&at) {
                placed.insert(at, Some(root.2));
                break;
            }
            path.push(at);
            at = self.tree.parent(at)?;
        }
        for &next in path.iter().rev() {
            let found = self.placed_above(next, &placed);
            placed.insert(next, found);
        }
        placed[&node]
    }

    /// Finds `node` in the layout of the nearest box above it that has one, or, if it is
    /// positioned, of any box above it: its containing block places it.
    pub(super) fn placed_above(
        &self,
        node: NodeKey,
        placed: &crate::no_std_collections::HashMap<NodeKey, Option<FragmentId>>,
    ) -> Option<FragmentId> {
        let arena = self.arena();
        let position = self.tree.style(node).position;
        let mut index = self.tree.child_index(node);
        let mut above = self.tree.parent(node);
        while let Some(at) = above {
            if let Some(&Some(fragment)) = placed.get(&at) {
                let found = arena.with(fragment, |f| {
                    let is = |placed: &PlacedChild| {
                        let child = self.published_child(placed.fragment);
                        arena.with(child, |c| c.node == node).then_some(child)
                    };
                    // Hidden boxes before it are not in the list.
                    let before = |i| (0..=i).rev().filter_map(|i| f.children.get(i));
                    let near = index.and_then(|i| before(i).find_map(is));
                    near.or_else(|| f.children.iter().find_map(is))
                });
                if found.is_some() || !matches!(position, Position::Absolute | Position::Fixed) {
                    return found;
                }
            }
            index = None;
            above = self.tree.parent(at);
        }
        None
    }
}
