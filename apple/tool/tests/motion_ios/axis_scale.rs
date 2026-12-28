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
    let turns = [1, 0, 2, 3].map(|position| {
        let mut spin = anim((None, Some(0.0)), (None, Some(360.0)), None);
        spin.duration_ms = 900.0;
        spin.infinite = true;
        spin.easing = WireEasing::Steps { count: 9, position };
        wire(&[spin], &[])
    });
    let stepped = |direction, position, pause, delay| {
        let mut spin = anim((None, Some(0.0)), (None, Some(120.0)), None);
        spin.duration_ms = 1000.0;
        spin.iterations = if direction >= 2 { 2.0 } else { 1.0 };
        spin.direction = direction;
        spin.paused = pause;
        spin.delay_ms = delay;
        spin.easing = WireEasing::Steps { count: 2, position };
        wire(&[spin], &[])
    };
    let reverse = [1, 0, 2, 3].map(|position| stepped(1, position, false, 250.0));
    let alternate = stepped(3, 1, false, 0.0);
    let onward = [1, 0, 2, 3].map(|position| stepped(2, position, false, 250.0));
    let holds = [
        stepped(1, 1, true, 0.0),
        stepped(1, 1, true, -500.0),
        stepped(0, 0, true, 250.0),
        stepped(1, 0, true, -1000.0),
    ];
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
        "checkAxisScale(session, snap, turns: {turns:?}, reverse: {reverse:?}, alternate: {alternate:?}, onward: {onward:?}, holds: {holds:?}, shrink: {:?}, turning: {turning:?}, flip: {flip:?}, over: {over:?}, paused: {:?}, even: {even:?}, shrinkExit: {:?}, evenExit: {:?})",
        shrink(None),
        shrink(Some(100.0)),
        exit(small),
        exit(Some([0.5; 2])),
    )
}
