use super::*;
use exact_engine_api::{Touch, TouchPhase};

/// Return an observed refusal for replay, or why the test cannot find the point to drag. A session error leaves the test unconfirmed.
pub(super) fn run(
    client: &Client,
    step: &Step,
    node: u32,
    mount: u32,
) -> Result<Option<Unmeasured>, String> {
    let Step::Drag {
        target,
        dx,
        dy,
        from,
        press,
        over,
        hold,
        ..
    } = step
    else {
        unreachable!()
    };
    let measures = ["left", "top", "width", "height"].map(|key| (target.clone(), key.into()));
    let Answer::Layout(frame) = call(client, Op::Layout(measures.into()))? else {
        return Err("could not read the drag frame".into());
    };
    let [left, top, width, height]: [f64; 4] = match frame {
        Ok(frame) => frame.try_into().map_err(|_| "missing drag frame")?,
        Err(Unmeasured::Absent(why)) => return Err(why),
        Err(unknown) => return Ok(Some(unknown)),
    };
    let (x, y) = from.unwrap_or((width / 2., height / 2.));
    for &ms in [press, over, hold].into_iter().flatten() {
        if ms < 0. || !ms.is_finite() {
            return Err("drag durations must be finite and nonnegative".into());
        }
    }
    let end = (x + dx, y + dy);
    for (phase, (x, y), delays) in [
        (TouchPhase::Down, (x, y), [None, None]),
        (TouchPhase::Move, end, [*press, *over]),
        (TouchPhase::Up, end, [*hold, None]),
    ] {
        for ms in delays.into_iter().flatten() {
            advance(client, TestClock::Advance(ms))?;
            settle(client)?;
        }
        let event = Event::Touch(Touch {
            node,
            mount,
            phase,
            offset: [x, y],
            client: [x + left, y + top],
        });
        match call(client, Op::Input(event))? {
            Answer::Verdict(Verdict::Accepted) => settle(client)?,
            Answer::Verdict(Verdict::Dropped | Verdict::CommitRefused) => {
                let why = format!("touch {phase:?} refused on {target:?}");
                return Ok(Some(Unmeasured::Absent(why)));
            }
            _ => return Err(format!("could not deliver touch {phase:?} to {target:?}")),
        }
    }
    Ok(None)
}

/// A plain drag moves content with the finger. A timed gesture or a particular
/// starting point needs the host's gesture recognizer and hit testing.
pub(super) fn scroll(
    client: &Client,
    step: &Step,
    node: u32,
    horizontal: bool,
    by: [f64; 2],
) -> Result<Answer, String> {
    let Step::Drag {
        from: None,
        press: None,
        over: None,
        hold: None,
        ..
    } = step
    else {
        return Ok(Answer::TestPointerMount(None));
    };
    let [along, across] = if horizontal { by } else { [by[1], by[0]] };
    let event = if across == 0. {
        Event::Scroll {
            node,
            motion: exact_engine_api::ScrollMotion::By(-along),
            position: None,
        }
    } else {
        Event::Pan { node, by }
    };
    call(client, Op::Input(event))
}
