//! CSS keyframes on the engine that plays the canvas's transitions (LLP 1055 D5).
use exact_motion::animation::Keyframe;
use exact_motion::{
    Animation, Direction, Easing, FillMode, Keyframes, LinearStop, Property, Value,
};
use exact_scene::motion::{WireAnim, WireEasing, WireStop};

fn easing(wire: &WireEasing) -> Easing {
    match wire {
        &WireEasing::Steps { count, position } => Easing::Steps {
            count,
            position: exact_motion::StepPosition::from_wire(position)
                .expect("validated step position"),
        },
        WireEasing::Linear => Easing::Linear,
        WireEasing::Ease => Easing::Ease,
        WireEasing::EaseIn => Easing::EaseIn,
        WireEasing::EaseOut => Easing::EaseOut,
        WireEasing::EaseInOut => Easing::EaseInOut,
        &WireEasing::CubicBezier { x1, y1, x2, y2 } => {
            let [x1, y1, x2, y2] = [x1, y1, x2, y2].map(f64::from);
            Easing::CubicBezier { x1, y1, x2, y2 }
        }
        WireEasing::PiecewiseLinear(stops) => {
            let stop = |&(input, output): &(f32, f32)| LinearStop {
                input: input.into(),
                output: output.into(),
            };
            Easing::PiecewiseLinear(stops.iter().map(stop).collect())
        }
    }
}

fn colour([r, g, b, a]: [u8; 4]) -> Value {
    Value::rgba8(r, g, b, a)
}

/// The delta has already chosen the background of the box's colour scheme.
fn keyframe(stop: &WireStop) -> Keyframe {
    let four = |v: [f32; 4]| {
        let [x, y, z, w] = v.map(f64::from);
        Value::four(x, y, z, w)
    };
    let values = [
        (
            Property::Opacity,
            stop.opacity.map(|v| four([v, 0., 0., 0.])),
        ),
        (Property::Translate, stop.translate.map(four)),
        (
            Property::Scale,
            stop.scale.map(|[x, y]| four([x, y, 0., 0.])),
        ),
        (Property::Rotate, stop.rotate.map(|v| four([v, 0., 0., 0.]))),
        (
            Property::BackgroundColor,
            (stop.background).map(|[rgba, _]| colour(rgba.to_be_bytes())),
        ),
    ];
    Keyframe {
        offset: stop.offset.into(),
        easing: stop.easing.as_ref().map(easing),
        values: (values.into_iter())
            .filter_map(|(property, value)| Some((property, value?)))
            .collect(),
        dark: Vec::new(),
        transform: None,
    }
}

pub(crate) fn animation(wire: &WireAnim) -> Animation {
    Animation {
        name: wire.name.clone(),
        duration: f64::from(wire.duration_ms) / 1000.,
        delay: f64::from(wire.delay_ms) / 1000.,
        easing: easing(&wire.easing),
        iterations: match wire.infinite {
            true => f64::INFINITY,
            false => wire.iterations.into(),
        },
        direction: Direction::from_wire(wire.direction).unwrap_or(Direction::Normal),
        fill: FillMode::from_wire(wire.fill_mode).unwrap_or(FillMode::None),
        paused: wire.paused,
        keyframes: Keyframes(wire.stops.iter().map(keyframe).collect()),
    }
}

/// The drag that a box's keyframes follow, over a range in dp.
#[cfg(any(test, exact_android_drag_timelines))]
#[derive(Clone, Copy)]
pub(crate) struct Follow {
    /// The node whose gesture moves it. Without one the keyframes have no effect.
    pub source: Option<u64>,
    pub horizontal: bool,
    pub range: [f64; 2],
}

#[cfg(any(test, exact_android_keyframes))]
impl crate::gestures::HybridGestureSession {
    /// Play the entry list of an `EXKA` row, or stop at an empty one. An animation that was already
    /// playing under its name goes on. With animations off, a list that ends is over at once and an
    /// endless one never starts. What a drag moves still follows the finger. Returns whether the
    /// list follows a drag, or `None` for a wire or a list that is not valid.
    pub fn play_keyframes(&mut self, node: u64, wire: &str, now: f64, still: bool) -> Option<bool> {
        let mut list = exact_motion::Animations::NONE;
        #[cfg(any(test, exact_android_drag_timelines))]
        let mut follow = None;
        if !wire.is_empty() {
            let motion = exact_scene::motion::decode_base64_wire(wire).ok()?;
            list.0.extend(motion.enter.iter().map(animation));
            #[cfg(any(test, exact_android_drag_timelines))]
            if let Some(t) = motion.timeline.filter(|t| t.consumer != 0) {
                follow = Some(Follow {
                    // A drag has no length to take a percentage of.
                    source: (t.source != 0 && t.percent_mask == 0).then_some(t.source.into()),
                    horizontal: t.horizontal,
                    range: t.range.map(f64::from),
                });
            }
        }
        #[cfg(any(test, exact_android_drag_timelines))]
        let follows = {
            self.follow(node, follow);
            follow.is_some()
        };
        #[cfg(not(any(test, exact_android_drag_timelines)))]
        let follows = false;
        if still && !follows {
            list.0.retain(|a| a.end_time().is_finite());
            for animation in &mut list.0 {
                (animation.duration, animation.delay) = (0., 0.);
            }
        }
        self.set_animations(node, &list, now).then_some(follows)
    }

    /// The ARGB fill that a box with this resting one shows at the last sampled time.
    pub fn sample_fill(&mut self, node: u64, resting: u32) -> u32 {
        let base = colour(resting.rotate_left(8).to_be_bytes());
        match self.sample_over(node, Property::BackgroundColor, base) {
            Some(shown) if shown != base => u32::from_be_bytes(shown.to_rgba8()).rotate_right(8),
            _ => resting,
        }
    }
}

#[cfg(test)]
#[path = "keyframes_tests.rs"]
mod tests;
