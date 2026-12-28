//! Replay the upright fixtures in screen coordinates reflected across the diagonal.
//! Keep the expected results independent of the production axis conversions.
use super::allocations;
use exact_motion::gesture::reorder::{ReorderAxis, ReorderViewport};
use exact_motion::gesture::{
    AutoScrollHint, GestureProgramEvent, LiftedVisual, PointerPhase, ReorderHandleDesc,
    ReorderListDesc,
};
use exact_motion::Engine;

#[path = "reorder.rs"]
mod reorder;

#[derive(Clone, Default)]
struct ReorderSession {
    runtime: exact_motion::gesture::GestureRuntime,
}

impl std::ops::Deref for ReorderSession {
    type Target = exact_motion::gesture::ReorderSession;
    fn deref(&self) -> &Self::Target {
        self.runtime.reorder()
    }
}

impl std::ops::DerefMut for ReorderSession {
    fn deref_mut(&mut self) -> &mut Self::Target {
        self.runtime.reorder_mut()
    }
}

fn transpose(mut port: ReorderViewport) -> ReorderViewport {
    port.origin.swap(0, 1);
    port.size.swap(0, 1);
    port
}

impl ReorderSession {
    fn new() -> Self {
        Self::default()
    }

    fn sync_lists(
        &mut self,
        mut lists: Vec<ReorderListDesc>,
        handles: Vec<ReorderHandleDesc>,
        engine: &mut Engine,
        now: f64,
    ) -> Vec<GestureProgramEvent> {
        for list in &mut lists {
            list.axis = ReorderAxis::Horizontal;
            list.viewport_origin.swap(0, 1);
            list.viewport_size.swap(0, 1);
        }
        self.runtime
            .reorder_mut()
            .sync_lists(lists, handles, engine, now)
    }

    fn step_pointer_root(
        &mut self,
        id: u32,
        phase: PointerPhase,
        x: f64,
        y: f64,
        now: f64,
        hits: &[u64],
        slop: f64,
        engine: &mut Engine,
    ) -> (bool, Vec<GestureProgramEvent>) {
        self.runtime
            .reorder_mut()
            .step_pointer_root(id, phase, y, x, now, hits, slop, engine)
    }

    fn measure_armed_row(&mut self, measure: impl FnOnce(u64) -> Option<ReorderViewport>) -> bool {
        self.runtime
            .reorder_mut()
            .measure_armed_row(|id| measure(id).map(transpose))
    }

    fn refresh_viewports(
        &mut self,
        mut measure: impl FnMut(u64) -> Option<ReorderViewport>,
        handle: Option<u64>,
        now: f64,
        engine: &mut Engine,
    ) -> Option<Vec<GestureProgramEvent>> {
        self.runtime.reorder_mut().refresh_viewports(
            |id| measure(id).map(transpose),
            handle,
            now,
            engine,
        )
    }

    fn lifted_visual(&self, engine: &Engine) -> Option<LiftedVisual> {
        let mut v = self.runtime.reorder().lifted_visual(engine)?;
        v.origin_rect.swap(0, 1);
        v.origin_rect.swap(2, 3);
        std::mem::swap(&mut v.dx, &mut v.dy);
        Some(v)
    }

    fn key_position(&self) -> Option<[f64; 2]> {
        let [x, y] = self.runtime.reorder().key_position()?;
        Some([y, x])
    }

    fn sibling_offset(&self, row: u64, engine: &Engine) -> f64 {
        let [x, y] = self.runtime.reorder().sibling_shift(row, engine);
        assert_eq!(y, 0.);
        x
    }

    fn autoscroll_hint(&self) -> Option<AutoScrollHint> {
        let hint = self.runtime.reorder().autoscroll_hint()?;
        assert_eq!(hint.axis, 0);
        Some(hint)
    }
}

struct GestureRuntime(ReorderSession);

impl GestureRuntime {
    fn new() -> Self {
        Self(ReorderSession::new())
    }
    fn reorder(&self) -> &ReorderSession {
        &self.0
    }
    fn reorder_mut(&mut self) -> &mut ReorderSession {
        &mut self.0
    }
    fn next_deadline(&self) -> Option<f64> {
        self.0.runtime.next_deadline()
    }
    fn advance(
        &mut self,
        now: f64,
        engine: &mut Engine,
    ) -> Result<Vec<GestureProgramEvent>, exact_motion::gesture::GestureError> {
        self.0.runtime.advance(now, engine)
    }
}

#[test]
fn strip_reorder_scrolls_to_a_newly_mounted_clip_in_either_direction() {
    use exact_motion::gesture::{GestureCommitKind, ReorderSession};
    for axis in [ReorderAxis::Horizontal, ReorderAxis::HorizontalRtl] {
        let rtl = axis == ReorderAxis::HorizontalRtl;
        let screen = |x: f64| if rtl { 220. - x } else { x };
        let mut session = ReorderSession::new();
        let mut engine = Engine::new();
        let snapshot = |end, scroll| {
            let (mut list, handles) = super::reorder::make_list(
                10,
                "strip",
                None,
                0.,
                100.,
                220.,
                72.,
                scroll,
                2000,
                0..end,
                90.,
                100,
                200,
                &["A", "B", "C", "D"],
            );
            list.axis = axis;
            list.gap = 8.;
            list.document_x = 100.;
            list.content_extent = 314. + 1997. * 98. - 8.;
            list.max_scroll_y = list.content_extent - 220.;
            for (slot, (start, width)) in
                list.slots
                    .iter_mut()
                    .zip([(0., 60.), (68., 90.), (166., 140.), (314., 90.)])
            {
                slot.y = start;
                slot.height = width;
            }
            (vec![list], handles)
        };
        let (lists, handles) = snapshot(3, 0.);
        session.sync_lists(lists, handles, &mut engine, 0.);
        session.step_pointer_root(
            1,
            PointerPhase::Down,
            screen(30.),
            120.,
            0.,
            &[200],
            8.,
            &mut engine,
        );
        session.step_pointer_root(
            1,
            PointerPhase::Move,
            screen(210.),
            120.,
            0.1,
            &[],
            8.,
            &mut engine,
        );
        let hint = session.autoscroll_hint().unwrap();
        assert_eq!(hint.axis, 0);
        assert_eq!(hint.velocity_dp_s < 0., rtl);
        let (lists, handles) = snapshot(4, 66.);
        session.sync_lists(lists, handles, &mut engine, 0.2);
        session.advance(1., &mut engine);
        let lift = session.lifted_visual(&engine).unwrap();
        assert_eq!(
            lift.origin_rect,
            [if rtl { 160. } else { 0. }, 100., 60., 72.]
        );
        assert_eq!(lift.target_before_key.as_deref(), Some("D"));
        let [x, y] = session.sibling_shift(101, &engine);
        assert_eq!(y, 0.);
        assert!((x - if rtl { 68. } else { -68. }).abs() < 0.1);
        let (_, events) = session.step_pointer_root(
            1,
            PointerPhase::Up,
            screen(210.),
            120.,
            1.1,
            &[],
            8.,
            &mut engine,
        );
        let drops = super::reorder::commits(&events);
        assert_eq!(drops.len(), 1);
        let GestureCommitKind::ReorderDrop(drop) = &drops[0].kind else {
            panic!()
        };
        assert_eq!(drop.item_key, "A");
        assert_eq!(drop.before_key.as_deref(), Some("D"));
    }
}

#[test]
fn rtl_reorder_spaces_selected_clips_by_their_own_widths() {
    use exact_motion::gesture::ReorderSession;
    let mut session = ReorderSession::new();
    let mut engine = Engine::new();
    let (mut list, handles) = super::reorder::make_list(
        10,
        "strip",
        None,
        0.,
        0.,
        220.,
        72.,
        0.,
        2,
        0..2,
        60.,
        100,
        200,
        &["A", "B"],
    );
    list.axis = ReorderAxis::HorizontalRtl;
    list.gap = 8.;
    list.several = true;
    list.slots[0].selected = true;
    list.slots[1].selected = true;
    list.slots[1].height = 90.;
    list.slots[1].y = 68.;
    list.content_extent = 158.;
    list.max_scroll_y = 0.;
    session.sync_lists(vec![list], handles, &mut engine, 0.);
    session.step_pointer_root(
        1,
        PointerPhase::Down,
        200.,
        20.,
        0.,
        &[200],
        8.,
        &mut engine,
    );
    session.step_pointer_root(1, PointerPhase::Move, 180., 20., 0.1, &[], 8., &mut engine);
    session.advance(1., &mut engine);
    let (_, row, x) = session.companions(&engine).next().unwrap();
    assert_eq!(row, Some(101));
    assert!((x + 98.).abs() < 0.1);
}
