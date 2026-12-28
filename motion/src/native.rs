//! A transition as the numbers a native presenter reads once: no CSS text and
//! no curve that a platform animation cannot play.

use crate::{Easing, TimingFunction, Transition, TransitionProperty};

/// One declaration for a native animation, in seconds.
#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub struct NativeTiming {
    /// `linear`, `ease`, `ease-in`, `ease-out`, `ease-in-out`, a spring, then `cubic-bezier()`.
    pub curve: u32,
    /// How long the change runs. A spring's is its settle time.
    pub duration: f32,
    /// How long the change waits. A negative delay starts it partway.
    pub delay: f32,
    /// The spring constant of curve 5.
    pub stiffness: f32,
    /// The damping of curve 5.
    pub damping: f32,
    /// The mass of curve 5.
    pub mass: f32,
    /// The control points of curve 6: `x1`, `y1`, `x2`, `y2`.
    pub points: [f32; 4],
}

impl Transition {
    /// `None` for `steps()`, `linear()` and any number an `f32` cannot hold.
    pub fn native(&self) -> Option<NativeTiming> {
        let mut t = NativeTiming {
            duration: self.duration as f32,
            delay: self.delay as f32,
            ..Default::default()
        };
        if !t.delay.is_finite() || !t.duration.is_finite() {
            return None;
        }
        t.curve = match self.timing {
            TimingFunction::Easing(Easing::Linear) => 0,
            TimingFunction::Easing(Easing::Ease) => 1,
            TimingFunction::Easing(Easing::EaseIn) => 2,
            TimingFunction::Easing(Easing::EaseOut) => 3,
            TimingFunction::Easing(Easing::EaseInOut) => 4,
            TimingFunction::Easing(Easing::CubicBezier { x1, y1, x2, y2 }) => {
                t.points = [x1, y1, x2, y2].map(|n| n as f32);
                if !t.points[1].is_finite() || !t.points[3].is_finite() {
                    return None;
                }
                6
            }
            TimingFunction::Spring(spring) => {
                t.stiffness = spring.stiffness as f32;
                t.damping = spring.damping as f32;
                t.mass = spring.mass as f32;
                if !t.stiffness.is_finite()
                    || t.stiffness <= 0.0
                    || !t.damping.is_finite()
                    || !t.mass.is_finite()
                    || t.mass <= 0.0
                {
                    return None;
                }
                t.duration = spring.settle_time(1., 0.) as f32;
                5
            }
            _ => return None,
        };
        Some(t)
    }
}

/// Decode a native curve. A spring uses its physical parameters in place of a duration.
pub fn transition(
    property: TransitionProperty,
    curve: i32,
    duration: f64,
    delay: f64,
    parameters: [f64; 4],
) -> Option<Transition> {
    use crate::{Easing, SpringConfig};
    let timing = match curve {
        0 => TimingFunction::Easing(Easing::Linear),
        1 => TimingFunction::Easing(Easing::Ease),
        2 => TimingFunction::Easing(Easing::EaseIn),
        3 => TimingFunction::Easing(Easing::EaseOut),
        4 => TimingFunction::Easing(Easing::EaseInOut),
        5 => TimingFunction::Spring(SpringConfig {
            stiffness: parameters[0],
            damping: parameters[1],
            mass: parameters[2],
        }),
        6 => {
            let [x1, y1, x2, y2] = parameters;
            TimingFunction::Easing(Easing::CubicBezier { x1, y1, x2, y2 })
        }
        _ => return None,
    };
    Some(Transition {
        property,
        duration: if curve == 5 { 0.0 } else { duration },
        delay,
        timing,
    })
}
