use std::fs;
use std::path::{Path, PathBuf};
mod fold_probes;
mod layout_publication;
pub use fold_probes::{
    compile_applier_probe, compile_button_hatch_fold_probe, prepare_fold_bridge,
};

pub const CLOCK: &str = include_str!("FoldClock.swift");
pub const STRIPS: &str = concat!(
    include_str!("../../../swift/ScrollPositionAxes.swift"),
    include_str!("../../../swift/ScrollPosition.swift"),
    include_str!("../../../swift/NoLeftwardScrolls.swift"),
    include_str!("../../../swift/Reveal.swift"),
    include_str!("../../../reveal/RevealOffset.swift"),
    include_str!("../ScrollPositionScene.swift"),
    include_str!("InsetStrips.swift"),
    include_str!("LayoutPublication.swift"),
    include_str!("CompactStrip.swift"),
);

pub fn viewport_seeds(
    compile: &dyn Fn(&str, &str, &str) -> PathBuf,
) -> [(PathBuf, &'static str, bool); 98] {
    [
        (
            "late_width_reader",
            "        rememberWidthReaders(self)\n",
            "",
            "missed the safe area before a fold",
        ),
        (
            "keep_requested_reader",
            "        cancelWidthReader(scroll)\n",
            "",
            "an explicit scroll left the old row active",
        ),
        (
            "stale_indicator_band",
            "if visible != indicators { next.visibleTracks = visible }",
            "",
            "stale side moved the indicator",
        ),
        (
            "sheet_window_overlap",
            "if scroll.window == nil, awaitingSheetBounds(route) { overlap = .init() }",
            "",
            "detached sheet borrowed the window overlap",
        ),
        (
            "fixed_sheet_presenter",
            "if previous != size { sampleSheetPresenter(self) }",
            "sampleSheetPresenter(self)",
            "viewport sampled an inactive or unchanged sheet",
        ),
        (
            "strip_start",
            "position.left = saved.x <= halfPixel",
            "position.left = false",
            "leading padding misplaced the start",
        ),
        ("split_bar_origin", "self = y\n", "self = y; frameY = x.frameY\n", "moving below the bar lost the reader"),
        ("wrong_bar_move", "abs(released - moved) < scroll.halfPixel", "true", "a partial bar move changed the reader"),
        ("lost_bar_offset", "shift.y = released", "shift.y = 0", "moving below the bar lost the reader"),
        ("stationary_list", "moved > 0, ", "", "a fractional inset moved a stationary list"),
        (
            "result_title",
            "shift.y = position.leading.y - after.top",
            "shift.y = position.leading.y - before.top",
            "the expanded result title covered the reader",
        ),
        (
            "window_adjustment",
            "scroll.contentInsetAdjustmentBehavior != .never",
            "scroll.contentInsetAdjustmentBehavior == .automatic",
            "window padding moved an adjusted reader",
        ),
        (
            "window_manual",
            "scroll.contentInsetAdjustmentBehavior != .never",
            "true",
            "window padding undid a manual scroll",
        ),
        (
            "window_motion",
            "scroll.contentInsetAdjustmentBehavior != .never, scroll.canRestoreReader",
            "scroll.contentInsetAdjustmentBehavior != .never",
            "window padding replayed live motion",
        ),
        (
            "window_horizontal",
            "horizontal: axes & 1 != 0 ? current : prior",
            "horizontal: prior",
            "window padding lost scrollLeft",
        ),
        (
            "window_vertical",
            "vertical: axes & 2 != 0 ? current : prior",
            "vertical: current",
            "window padding lost scrollLeft",
        ),
        (
            "window_edge",
            "self = y\n",
            "self = y; top = false\n",
            "window padding lost the first row",
        ),
        (
            "search_new_bottom",
            "scrollInsets.floatingSearch[id] = nil\n        _ = takeSearchOrigin(self, id, scroll)",
            "scrollInsets.floatingSearch[id] = nil",
            "header overrode a new bottom request",
        ),
        (
            "find_new_bottom",
            "scrollInsets.floatingSearch[id] = nil",
            "",
            "find overrode a new bottom request",
        ),
        (
            "search_horizontal",
            "if axes & 2 != 0 {",
            "if axes & 1 != 0 { _ = takeSearchOrigin(self, id, scroll) }\n      if axes & 2 != 0 {",
            "header lost its reader on a horizontal request",
        ),
        (
            "unchanged_outlet",
            "settleWindowPlacement(self, from: previous)",
            "_ = previous",
            "unchanged placement kept the temporary window size",
        ),
        (
            "pending_outlet",
            "previous != size && placedViewport == size",
            "previous != size",
            "pending scene replayed an old placement",
        ),
        (
            "new_scene_outlet",
            "previous != size && placedViewport == size",
            "previous != size && acknowledgement == nil",
            "new scene skipped settling a fixed outlet",
        ),
        (
            "indicator_content",
            "let trimExcess = policy?.mode != nil",
            "let trimExcess = policy != nil",
            "indicator changed content",
        ),
        (
            "indicator_credit",
            "trimExcess ? CGFloat(overlap)",
            "policy != nil ? CGFloat(overlap)",
            "indicator changed padding credit",
        ),
        (
            "margin_adjustment",
            "let trimExcess = policy?.mode != nil",
            "let trimExcess = policy?.mode != nil || (policy?.content ?? .zero) != .zero",
            "margin replaced native space",
        ),
        (
            "inline_editor_footer",
            "if position.bottom, reveal != nil,",
            "if false, reveal != nil,",
            "the list carried its footer above the keyboard",
        ),
        (
            "inline_editor_old_column",
            "position.offset.y = scroll.contentOffset.y",
            "_ = scroll.contentOffset.y",
            "the old column pushed the field above the keyboard",
        ),
        (
            "indicator_keyboard",
            "old.keyboard ? CGFloat(old.keyboardDepth) : nil, CGFloat(bottom)",
            "old.keyboard ? old.indicators.bottom : nil, indicators.bottom",
            "changing the indicator policy reclaimed a manual scroll",
        ),
        (
            "clipped_title",
            "bar.setNeedsLayout()",
            "_ = bar",
            "contained list clipped the large title without a bar layout",
        ),
        (
            "title_on_resize",
            "previous.minY != newValue.minY",
            "true",
            "bottom clearance invalidated the large title",
        ),
        (
            "title_on_sibling",
            "controller.contentScrollView(for: .top) === self",
            "true",
            "unselected list invalidated the large title",
        ),
        (
            "double_exchange",
            "let before = beforeExchange ?? after",
            "let before = after",
            "inset exchange moved",
        ),
        (
            "cross_axis_exchange",
            "shift.x == 0 ? after.left : before.left",
            "before.left",
            "credited inset exchange moved",
        ),
        (
            "missing_side_unit",
            "(value * 64).rounded() == (edge * 64).rounded()",
            "abs(value - edge) <= 1.0 / 64",
            "a missing layout unit counted as full clearance",
        ),
        (
            "repeated_list_credit",
            "let safe = listSides[id]",
            "scrollPaddingHook(self, snapshot!.header.revision, id) != nil, let safe = listSides[id]",
            "repeated gallery clearance reads",
        ),
        (
            "repeated_list_insets",
            "let safe = listSides[id]",
            "listSides[id] != nil, let safe = Optional(parent.safeAreaInsets)",
            "repeated parent inset reads for eight galleries",
        ),
        (
            "stale_list_insets",
            "sameLayoutLength(after.left, 0), sameLayoutLength(after.right, 0)",
            "sameLayoutLength(before.left, 0), sameLayoutLength(before.right, 0)",
            "a pixel of side clearance clipped the gallery",
        ),
        (
            "short_list_strip",
            "parent.contentSize.width <= parent.bounds.width,",
            "parent.contentSize.width <= parent.bounds.width, parent.contentSize.height > parent.bounds.height,",
            "a fitting list clipped the gallery at the safe edge",
        ),
        (
            "wide_list_strip",
            "parent.contentSize.width <= parent.bounds.width,",
            "true,",
            "a scrolling parent lent its horizontal clearance",
        ),
        (
            "staged_strip",
            "sides == .zero || limit < saved.x || nearEnd",
            "sides == .zero",
            "sidebar resize expected 21.0",
        ),
        (
            "early_strip_end",
            " || nearEnd {",
            " {",
            "sidebar resize expected 21.0 at 22.0",
        ),
        (
            "near_strip_end",
            "guard moved || previous != nil else { return }",
            "guard moved else { return }",
            "inset exchange requested the fractional end",
        ),
        (
            "strip_before_resize",
            "inset.left - expected) > halfPixel",
            "inset.left - expected) > 0.5",
            "compact gallery at width 350.0 expected 282.",
        ),
        (
            "strip_after_resize",
            "saved.expected) <= halfPixel",
            "saved.expected) <= 0.5",
            "a new scroll lost to an earlier position",
        ),
        (
            "strip_pixel_edge",
            "!left && offset.x >= size.width + inset.right - scroll.bounds.width - tolerance",
            "!left && offset.x >= size.width + inset.right - scroll.bounds.width - 0.5",
            "sidebar resize expected 21.0 at 22.0",
        ),
        (
            "strip_new_extent",
            "guard abs(contentOffset.x + inset.left - expected)",
            "guard saved.size == contentSize, abs(contentOffset.x + inset.left - expected)",
            "inset exchange requested the fractional end",
        ),
        (
            "idle_strip",
            "guard moved || previous != nil else { return }",
            "if !moved && previous == nil { contentOffset.x = bounds.minX }",
            "idle gallery wrote its offset",
        ),
        (
            "gallery_end",
            "prior.sameCardsAtEnd,",
            "false,",
            "taller gallery misplaced reader at 40.0",
        ),
        (
            "gallery_append",
            "right && sameChildren &&",
            "right &&",
            "taller gallery misplaced reader at 110.0",
        ),
        (
            "trailing_strip",
            "guard next.width != bounds.width",
            "guard next.width > bounds.width",
            "sidebar resize expected 56.0",
        ),
        (
            "fitted_strip",
            "bounds.width >= contentSize.width && newValue.width",
            "bounds.width > contentSize.width && newValue.width",
            "sidebar resize expected 0.0",
        ),
        (
            "reset_strip",
            "strip.rememberStripReader(.init(strip, destination: destination))",
            "_ = strip",
            "sidebar resize expected 0.0 at 40.0 points of travel, got 21.0",
        ),
        (
            "compact_rotation",
            "guard fitting || scrolled,",
            "guard fitting,",
            "compact gallery at width 648.0 expected 10.0, got 0.0",
        ),
        (
            "compact_padding",
            "saved.size == contentSize || fits,",
            "saved.size == contentSize,",
            "compact gallery at width 375.0 expected 54.0, got 0.0",
        ),
        (
            "fresh_strip",
            "guard fitting || scrolled,",
            "guard scrolled,",
            "sidebar resize expected 0.0 at 40.0 points of travel, got 40.0",
        ),
        (
            "lost_inspector",
            "target.offset.y = held.y - prior.leading.y",
            "target.offset.y = prior.offset.y",
            "the returning list lost",
        ),
        (
            "fitting_inspector",
            "clamped || atExpected",
            "!(prior.top && prior.atBottom) && (clamped || atExpected)",
            "a fitting inspector lost the reader",
        ),
        (
            "staged_inspector",
            "guard let held = saved else",
            "guard let held = saved, entry.column != 3 else",
            "the narrower inspector lost its recovered travel",
        ),
        (
            "padded_inspector",
            "scrollInsets.inspectorReader = saved",
            "scrollInsets.inspectorReader = nil",
            "inspector padding lost the reader",
        ),
        (
            "changed_inspector",
            "scroll.contentSize.height == prior.size.height + growth",
            "growth.isFinite",
            "the returning list followed an append",
        ),
        (
            "inspector_frame",
            "let resized = reflow || prior.height != scroll.bounds.height",
            "let resized = reflow",
            "inspector height 564.0 expected 33.0",
        ),
        (
            "inspector_extent",
            "guard positions[id] == nil else { return }",
            "",
            "an append during resize restored the previous reader",
        ),
        (
            "return_drag",
            "moved(old.y",
            "!scroll.isDragging && moved(old.y",
            "returned to clamp during dragging",
        ),
        (
            "return_glide",
            "moved(old.y",
            "!scroll.isDecelerating && moved(old.y",
            "returned to clamp during decelerating",
        ),
        (
            "return_bounce",
            "moved(old.y, current.y, -inset.top, size.height + inset.bottom - port.height)",
            "true",
            "edge bounce replaced the saved row",
        ),
        (
            "return_tracking",
            "scroll.readerIsMoving,",
            "(inspector && scroll.isTracking) || scroll.readerIsMoving,",
            "returned to clamp during tracking",
        ),
        (
            "return_detached",
            "views[id] === scroll",
            "true",
            "a detached list replaced the saved row",
        ),
        (
            "swipe_window",
            "bounds.width >= contentSize.width && newValue.width",
            "bounds.width == contentSize.width && newValue.width",
            "compact gallery at width 382.0 expected 190.0, got 276.0",
        ),
        (
            "relative_strip",
            "before.x == after.x ? 0 : 1",
            "0",
            "compact gallery at width 375.0 expected 283.0, got 54.0",
        ),
        (
            "relative_inspector",
            "if axes != 0 { acceptScrollPosition",
            "if axes != 0 && scrollInsets.inspectorReader?.id != id { acceptScrollPosition",
            "relative command restored the old inspector row",
        ),
        (
            "relative_bounce",
            "let before = clamp(current)",
            "let before = current",
            "compact gallery at width 375.0 expected 54.0, got 283.0",
        ),
        (
            "relative_axes",
            "id: id, axes: axes)",
            "id: id, axes: 3)",
            "horizontal scrollBy lost the pending window position",
        ),
        (
            "swipe_drag",
            "if strip && moved(old.x",
            "if strip && !scroll.isDragging && moved(old.x",
            "compact gallery at width 375.0 expected 283.0, got 54.0",
        ),
        (
            "swipe_glide",
            "if strip && moved(old.x",
            "if strip && !scroll.isDecelerating && moved(old.x",
            "compact gallery at width 375.0 expected 283.0, got 54.0",
        ),
        (
            "swipe_bounce",
            "if strip && moved(old.x, current.x, -inset.left, size.width + inset.right - port.width)",
            "if strip",
            "compact gallery at width 375.0 expected 54.0, got 283.0",
        ),
        (
            "swipe_tracking",
            "scroll.readerIsMoving,",
            "(strip && scroll.isTracking) || scroll.readerIsMoving,",
            "compact gallery at width 375.0 expected 54.0, got 283.0",
        ),
        (
            "swipe_report",
            "if sides != stripInsets || contentInsetAdjustmentBehavior != .automatic",
            "if true",
            "compact gallery at width 375.0 expected 54.0, got 283.0",
        ),
        (
            "handoff_inspector",
            "&& route.flatMap({ entryByNode[$0] })?.column == 3",
            "",
            "owner change lost the sheet position",
        ),
        (
            "local_inspector",
            "positions[id] ?? (attached ? .init(scroll) : nil)",
            "positions[id]",
            "local clearance 34.0 expected 20.0",
        ),
        (
            "native_inspector",
            "clamped || atExpected",
            "clamped || (atExpected && scroll.contentInsetAdjustmentBehavior != .always)",
            "native clearance 34.0 left",
        ),
        (
            "early_clearance",
            "let atExpected = abs(distance",
            "let atExpected = !resized && abs(distance",
            "clearance before resize expected 69.0, got 0.0",
        ),
        (
            "interior_inspector",
            "target.bottom = !resized && held.followsEnd",
            "target.bottom = !resized",
            "local clearance 34.0 expected 7.0",
        ),
        (
            "bar_follows_columns",
            ", keepingX: live.offset.x",
            "",
            "the returning bar followed new columns",
        ),
        (
            "bar_snaps_columns",
            "prior, rebase: true, keepingX: live.offset.x",
            ".init(horizontal: live, vertical: prior), rebase: true",
            "the returning bar followed new columns",
        ),
        (
            "pixel_bar",
            "lost > scroll.halfPixel",
            "lost > 0.5",
            "the returning bar lost a pixel",
        ),
        (
            "pixel_top",
            "-inset.top + tolerance",
            "-inset.top + 0.5",
            "the returning bar lost a pixel",
        ),
        (
            "pixel_bottom",
            "inset.bottom - height - tolerance",
            "inset.bottom - height - 0.5",
            "inspector height 489.0 expected 32.",
        ),
        (
            "pixel_interior",
            "abs(distance - reader.expected) < tolerance",
            "abs(distance - reader.expected) <= (resized ? tolerance : 0.5)",
            "lost a one-pixel move to 6.",
        ),
        (
            "pixel_end",
            "reader.expected + tolerance",
            "reader.expected + 0.5",
            "lost a one-pixel move to 20.0",
        ),
        (
            "pixel_clamp",
            "y > limit + tolerance",
            "y > limit + 0.5",
            "inspector height 489.0 expected 33.",
        ),
        (
            "pixel_fitting",
            "limit > tolerance || (saved?.followsEnd",
            "limit > 0.5 || (saved?.followsEnd",
            "local clearance 34.0 expected 34.",
        ),
        (
            "end_inspector",
            "limit > tolerance || (saved?.followsEnd ?? prior.bottom)",
            "limit > tolerance",
            "local clearance 180.0 expected 166.0",
        ),
        (
            "moved_inspector",
            "prior.atBottom && distance <= reader.expected + tolerance",
            "prior.atBottom",
            "the sheet overrode a move to the new end",
        ),
        (
            "repeat_inspector",
            "!sameLayoutLength(restored.x, current.x) || !sameLayoutLength(restored.y, current.y)",
            "position.bottom || restored != current",
            "repeated clearance rewrote the origin",
        ),
        (
            "extra_native",
            "if reported == Float(paid) { return 0 }",
            "if reported == Float(paid) { return paid == 0 ? 0 : CGFloat(reported.ulp) }",
            "withdrawal discarded another writer's contribution",
        ),
        (
            "past_inspector_end",
            "guard let held = saved else",
            "guard let held = saved, resized || !prior.bottom || !held.followsEnd else",
            "native clearance 15.0 left 20.0 from 108.0, expected 1.0",
        ),
        (
            "short_inspector",
            "guard let held = saved else",
            "guard let held = saved, resized else",
            "an inset did not recover travel from a fitting list",
        ),
    ]
    .map(|(name, old, new, expected)| (compile(name, old, new), expected, false))
}

pub fn animated_scroll_seeds(
    compile: &dyn Fn(&str, &str, &str) -> PathBuf,
) -> [(PathBuf, &'static str, bool); 3] {
    [
        (
            "animated_row",
            "scroll.readerIsMoving,",
            "scroll.isDragging || scroll.isDecelerating || (strip && scroll.readerIsMoving),",
            "smooth reveal restored the old inspector row",
        ),
        (
            "animated_card",
            "scroll.readerIsMoving,",
            "scroll.isDragging || scroll.isDecelerating || (inspector && scroll.readerIsMoving),",
            "compact gallery at width 375.0 expected 283.0, got 190.0",
        ),
        (
            "animated_resize",
            "!isTracking && !readerIsMoving",
            "!isTracking && !isDragging && !isDecelerating",
            "compact gallery at width 375.0 expected 111.0, got 190.0",
        ),
    ]
    .map(|(name, old, new, expected)| (compile(name, old, new), expected, false))
}

pub fn compile_seeds(
    tmp: &Path,
    fold_src: &str,
    fold_path: &Path,
    owners: &str,
    owner_path: &Path,
    compile: &dyn Fn(&Path, &Path),
) -> Vec<(PathBuf, &'static str, bool, Option<&'static str>)> {
    let mut seeds = Vec::new();
    let app_path = tmp.join("App.swift");
    let app = fs::read_to_string(&app_path).unwrap();
    let fallback = app.replace(
        "guard let idx = sessions.firstIndex(where: { $0 === session }) else { return }",
        "let idx = sessions.firstIndex(where: { $0 === session }) ?? 0",
    );
    assert_ne!(fallback, app);
    let stolen = tmp.join("embedded_slot");
    fs::write(&app_path, fallback).unwrap();
    compile(fold_path, &stolen);
    fs::write(&app_path, app).unwrap();
    seeds.push((
        stolen,
        "screen took the embedded session's frame",
        false,
        None,
    ));
    for (name, old, new, expected, ios_27_1_only) in [
        (
            "s1_fold_host_all_readable",
            "families == 0 || families & 4 != 0",
            "true",
            "margin-only reader sampled unrelated regions",
            false,
        ),
        (
            "s1_fold_host_seed_regions",
            "out.present = true",
            "out.present = false",
            "ExactLayoutRegions.present = true",
            false,
        ),
        (
            "s1_fold_host_seed_horiz",
            "ySplit = (relY, relY + f.height)",
            "ySplit = nil",
            "tabletop",
            false,
        ),
        (
            "s1_fold_host_seed_anim",
            "animations: layout)",
            "animations: {})\n  layout()",
            "the button laid out outside",
            true,
        ),
        (
            "s1_fold_host_seed_size_guard",
            "guard abs(previous.width - sample.width) < 1 && abs(previous.height - sample.height) < 1 else {",
            "if false {",
            "orientation change animated",
            false,
        ),
        (
            "s1_fold_host_seed_paint_spring",
            "layer.add(spring(keyPath, from: from, duration: duration), forKey: key)",
            "_ = spring(keyPath, from: from, duration: duration)",
            "FoldHost.applyLayout missed paint layer springs",
            true,
        ),
        (
            "s1_fold_host_seed_settle_displayed",
            "displayed = (sample.fold, sample.width, sample.height)",
            "_ = sample",
            "settleDisplayed left a stale fold transition armed",
            false,
        ),
        (
            "s1_fold_host_seed_clear_unchanged_pos",
            "    removeVerified(owned, from: layer)\n    return ([:], from)",
            "    return ([:], from)",
            "FoldHost.applyLayout did not clear unchanged position spring",
            true,
        ),
        (
            "s1_fold_host_seed_instant_frame",
            "return object.superview !== target || replaced.contains(id)",
            "return false",
            "instantFrame gating failed",
            true,
        ),
        (
            "s1_fold_host_seed_visible_ancestor",
            r"sequence(first: view, next: \.superview)",
            "[view]",
            "hidden ancestor wrapper ran a fold spring",
            true,
        ),
        (
            "s1_fold_host_seed_reconcile",
            "      reconcileActiveTargets()",
            "",
            "unanimated horizontal edit did not cancel superseded horizontal fold spring",
            true,
        ),
        (
            "s1_fold_host_seed_paint_tree_sublayers",
            "cancelTrackedLayer(sub, verticalOnly: verticalOnly)",
            "_ = sub",
            "cancelPaintTree left border sublayer spring running",
            true,
        ),
        (
            "s1_fold_host_seed_vertical_only_keeps_x",
            "keyPath: \"position.x\", current: layer.position.x, from: startX,",
            "keyPath: \"position.x\", current: layer.position.x, from: layer.position.x,",
            "verticalOnly height handoff dropped horizontal fold springs",
            true,
        ),
        (
            "s1_fold_host_seed_vertical_drag_claim",
            "verticalDragHolds[key] = VerticalDragHold(view: view, node: node)",
            "_ = (key, view, node)",
            "mid-hold fold animated vertical geometry during active vertical drag",
            true,
        ),
        (
            "s1_fold_host_seed_keep_horizontal_on_repeat",
            "equal(current, savedTarget)",
            "false",
            "repeated verticalOnly cancel restarted horizontal fold springs",
            true,
        ),
        (
            "s1_fold_host_seed_superseded_width_split",
            "let startW = hasSize ? fromSize.width : layer.bounds.size.width",
            "let startW = fromSize.width",
            "vertical handoff restarted a superseded width spring",
            true,
        ),
        (
            "s1_fold_host_seed_parent_child_isolation",
            "where activeTargets[ObjectIdentifier(sub)]?.paintRoot == rootKey {",
            "{",
            "parent policy cancellation removed independent child fold spring",
            true,
        ),
        (
            "s1_fold_host_seed_foreign_paint_key",
            "if let existing = layer.animation(forKey: key), owned[key] !== existing {",
            "if false, let existing = layer.animation(forKey: key), owned[key] !== existing {",
            "schedulePaint overwrote or removed foreign animation reusing a fold key",
            true,
        ),
        (
            "s1_fold_host_seed_tx_delegate_filter",
            "let del = a.delegate, (del as AnyObject) === txDelegate",
            "let _ = txDelegate as Any?",
            "verticalOnly cancel removed synchronous position-preview animation",
            true,
        ),
        (
            "s1_fold_host_seed_keep_horizontal_on_second_fold",
            "        activeTargets[id] = Self.scheduleHorizontalOnly(\n          layer, fromPosition: before.position, fromSize: before.size,\n          existing: existing, paintRoot: paintRoot, duration: duration)",
            "        if let existing { Self.removeVerified(existing.posAnims, from: layer) }\n        activeTargets[id] = Self.scheduleHorizontalOnly(\n          layer, fromPosition: before.position, fromSize: before.size,\n          existing: nil, paintRoot: paintRoot, duration: duration)",
            "pre-commit second Y-only fold dropped or restarted horizontal springs while held",
            true,
        ),
        (
            "s1_fold_host_seed_height_policy_retarget",
            "heightPolicy(node) || isVerticallyHeld(node: node, view: viewForNode(node))",
            "isVerticallyHeld(node: node, view: viewForNode(node))",
            "pre-commit height-policy Y-only fold restarted horizontal springs",
            true,
        ),
        (
            "window_regions",
            "FoldHost.sampleRegions(of: content)",
            "FoldHost.sampleRegions(of: host)",
            "wrong controller regions",
            false,
        ),
    ] {
        let src = fold_src.replacen(old, new, 1);
        assert_ne!(src, fold_src, "missing W1 anchor {old:?}");
        let path = tmp.join(format!("{name}.swift"));
        let out = tmp.join(name);
        fs::write(&path, src).unwrap();
        compile(&path, &out);
        seeds.push((out, expected, ios_27_1_only, None));
    }
    for (name, old, new, expected, case) in [
        (
            "early_page",
            "self.host?.publishPendingViewport()",
            "()",
            "page ran ahead of a pending display resize",
            None,
        ),
        (
            "late_page",
            "if layout, !host.installing,",
            "if false,",
            "Back committed the previous page width",
            None,
        ),
        (
            "old_columns",
            "host.layoutEntries(containersOnly: true)",
            "",
            "detail used its old column",
            None,
        ),
        (
            "early_insets",
            "if layout, !host.installing,",
            "if !host.installing,",
            "Back sampled before layout",
            None,
        ),
        (
            "late_sheet_insets",
            "last != (view.bounds.size, view.safeAreaInsets, view.layoutMargins)",
            "last.0 != view.bounds.size",
            "sheet missed an inset at fixed bounds",
            Some("sheets"),
        ),
        (
            "repeated_sheet_layout",
            "last != (view.bounds.size, view.safeAreaInsets, view.layoutMargins)",
            "last.0 == last.0",
            "unchanged sheet layout reentered the session",
            Some("sheets"),
        ),
        (
            "retired_sheet_viewport",
            "entry.modal_group == group,",
            "",
            "viewport sampled an inactive or unchanged sheet",
            Some("sheets"),
        ),
        (
            "detached_sheet_viewport",
            "page.inPresentedSheet, ",
            "",
            "viewport sampled an inactive or unchanged sheet",
            Some("sheets"),
        ),
        (
            "premature_sheet_presenter",
            "last == (content.bounds.size, content.safeAreaInsets, content.layoutMargins)",
            "last.0 == content.bounds.size",
            "viewport advanced a pending sheet inset",
            Some("sheets"),
        ),
        (
            "late_sheet_presenter",
            "host.scheduleOwnerReport(content, withParent: true)",
            "host.scheduleOwnerReport(content)",
            "viewport missed the front sheet sample",
            Some("sheets"),
        ),
        (
            "repeat_sheet_publication",
            "if withParent { return }",
            "",
            "viewport and sheet did not publish together",
            Some("sheets"),
        ),
        (
            "late_presenting_page",
            "sampleSheetPresenter(self)",
            "()",
            "presenter published before its child",
            Some("sheets"),
        ),
        (
            "unrelated_presenting_page",
            "presenter === controller || presenter === controller.navigationController",
            "presenter === controller || controller.navigationController == nil",
            "unrelated owner resampled the sheet",
            Some("sheets"),
        ),
        (
            "ignore_compact_height",
            "nav.navigationBar.traitCollection.verticalSizeClass != .compact",
            "true",
            "compact height lost the inline gap",
            None,
        ),
        (
            "ignore_prior_title",
            "if mode == .automatic,",
            "if false,",
            "automatic title lost the inline gap",
            None,
        ),
        (
            "window_depth",
            "content.bounds.intersection(content.convert(rect, from: host)).height",
            "content.convert(content.bounds, to: host).intersection(rect).height",
            "keyboard depth outside sheet coordinates",
            Some("sheets"),
        ),
    ] {
        let src = owners.replace(old, new);
        assert_ne!(src, owners, "missing W1 anchor {old:?}");
        fs::write(owner_path, src).unwrap();
        let out = tmp.join(name);
        compile(fold_path, &out);
        seeds.push((out, expected, false, case));
    }
    layout_publication::compile_seeds(tmp, owners, fold_path, compile, &mut seeds);
    seeds
}
