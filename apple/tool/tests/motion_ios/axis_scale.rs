use super::wire;
use exact_scene::motion::{WireAnim, WireEasing, WireStop};

type Pose = (Option<[f32; 2]>, Option<f32>);

fn anim(from: Pose, to: Pose, paused_at: Option<f32>) -> WireAnim {
    let stop = |offset, (scale, rotate)| WireStop {
        offset,
        easing: None,
        opacity: None,
        translate: None,
        scale,
        rotate,
        background: None,
    };
    WireAnim {
        name: "shrink".into(),
        duration_ms: 200.0,
        delay_ms: -paused_at.unwrap_or_default(),
        iterations: 1.0,
        infinite: false,
        paused: paused_at.is_some(),
        direction: 0,
        fill_mode: 3,
        easing: WireEasing::Linear,
        stops: vec![stop(0.0, from), stop(1.0, to)],
    }
}

pub(super) fn checks() -> String {
    let small = Some([0.4, 0.55]);
    let full = Some([1.0, 1.0]);
    let shrink = |paused| wire(&[anim((full, None), (small, None), paused)], &[]);
    let turning = wire(&[anim((full, Some(0.0)), (small, Some(30.0)), None)], &[]);
    let flip = wire(
        &[anim(
            (Some([-1.0, 1.0]), Some(0.0)),
            (small, Some(30.0)),
            None,
        )],
        &[],
    );
    let over = wire(
        &[anim(
            (Some([-1.0, -0.5]), Some(0.0)),
            (Some([-0.4, -0.3]), Some(30.0)),
            None,
        )],
        &[],
    );
    let even = wire(&[anim((full, None), (Some([0.5; 2]), None), None)], &[]);
    let exit = |to| wire(&[], &[anim((None, None), (to, None), None)]);
    format!(
        "checkAxisScale(session, snap, shrink: {:?}, turning: {turning:?}, flip: {flip:?}, over: {over:?}, paused: {:?}, even: {even:?}, shrinkExit: {:?}, evenExit: {:?})",
        shrink(None),
        shrink(Some(100.0)),
        exit(small),
        exit(Some([0.5; 2])),
    )
}
