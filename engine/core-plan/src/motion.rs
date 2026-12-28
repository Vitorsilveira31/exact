//! Resolved keyframe animations shared across mounts of a declaring node (`#![no_std]`).
use alloc::borrow::Cow;
use alloc::boxed::Box;

/// Whether a relative `press_opacity` multiplier differs from the resting `1.0` default.
pub fn press_opacity_active(v: f32) -> bool {
    v.is_finite() && (v.clamp(0.0, 1.0) - 1.0).abs() > 1e-6
}

/// Whether a `press_scale` factor is positive and differs from the resting `1.0` default.
pub fn press_scale_active(v: f32) -> bool {
    v.is_finite() && v > 0.0 && (v - 1.0).abs() > 1e-6
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum AnimEasing {
    Linear,
    Ease,
    EaseIn,
    EaseOut,
    EaseInOut,
    /// Binary32 control points `[x1, y1, x2, y2]`.
    CubicBezier([u32; 4]),
    /// Piecewise-linear `linear(...)` stops `[input_bits, output_bits]`.
    PiecewiseLinear(Box<[[u32; 2]]>),
    Steps {
        count: u16,
        position: u8,
    },
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct AnimStop {
    /// Binary32 offset in `[0.0, 1.0]`.
    pub offset: u32,
    pub easing: Option<AnimEasing>,
    /// Binary32 opacity in `[0.0, 1.0]`.
    pub opacity: Option<u32>,
    /// Binary32 `[tx_px, ty_px, tx_pct, ty_pct]`.
    pub translate: Option<[u32; 4]>,
    /// Binary32 scale factors for the width and the height.
    pub scale: Option<[u32; 2]>,
    /// Binary32 angle in degrees.
    pub rotate: Option<u32>,
    /// `[light_rgba, dark_rgba]` packed `0xRRGGBBAA`.
    pub background: Option<[u32; 2]>,
}

impl AnimStop {
    /// Whether the width and the height have factors of their own.
    pub fn scales_axes(&self) -> bool {
        self.scale.is_some_and(|[x, y]| x != y)
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct AnimEntry {
    pub name: Cow<'static, str>,
    /// Binary32 duration in milliseconds.
    pub duration_ms: u32,
    /// Binary32 delay in milliseconds.
    pub delay_ms: u32,
    /// Binary32 iteration count (`0.0` bits when `infinite == true`).
    pub iterations: u32,
    pub infinite: bool,
    pub paused: bool,
    /// `0=normal, 1=reverse, 2=alternate, 3=alternate-reverse`.
    pub direction: u8,
    /// `0=none, 1=forwards, 2=backwards, 3=both`.
    pub fill_mode: u8,
    pub easing: AnimEasing,
    pub stops: Box<[AnimStop]>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct AnimList {
    entries: Box<[AnimEntry]>,
    exit: bool,
}

impl AnimList {
    pub fn new(entries: Box<[AnimEntry]>, exit: bool) -> Self {
        Self { entries, exit }
    }

    pub fn entries(&self) -> &[AnimEntry] {
        &self.entries
    }

    pub fn is_exit(&self) -> bool {
        self.exit
    }
}

pub const IDENTITY_ROTATION: ([f32; 3], f32) = ([0., 0., 1.], 0.);

/// A zero angle establishes a stacking context (CSS Transforms 2).
/// A value of `none` removes that context and resets the gesture angle.
#[derive(Clone, Copy)]
pub enum Rotation {
    Clear,
    Axis([f32; 3], f32),
}

impl Rotation {
    pub fn transform(self) -> ([f32; 3], f32) {
        match self {
            Self::Clear => IDENTITY_ROTATION,
            Self::Axis(axis, angle) => (axis, angle),
        }
    }
}

/// Names index comma-separated tokens in the plan string pool from one.
/// Zero denotes `all` in a scope. Range ends keep their units until layout.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Timeline {
    Source(u32),
    Horizontal(bool),
    /// The translation a gesture gives this node, and whether it reads the horizontal one.
    Drag(u32, bool),
    Scope(Box<[u32]>),
    Consumer(u32),
    Range([u32; 2], u8),
}

#[derive(Default)]
pub struct TimelineInputs<'a> {
    pub source: u32,
    pub horizontal: bool,
    pub drag: bool,
    pub scope: &'a [u32],
    pub consumer: u32,
    pub range: Option<([f32; 2], u8)>,
}

impl Timeline {
    pub(super) fn apply<'a>(&'a self, out: &mut TimelineInputs<'a>) {
        match self {
            Self::Source(id) => out.source = *id,
            Self::Horizontal(x) => out.horizontal = *x,
            // `none` leaves the element to its scroll timeline.
            Self::Drag(0, _) => {}
            Self::Drag(id, x) => (out.source, out.horizontal, out.drag) = (*id, *x, true),
            Self::Scope(ids) => out.scope = ids,
            Self::Consumer(id) => out.consumer = *id,
            Self::Range(edges, mask) => out.range = Some((edges.map(f32::from_bits), *mask)),
        }
    }
}

#[cfg(not(exact_core_no_std))]
fn convert_easing(e: &exact_motion::Easing) -> Option<AnimEasing> {
    use exact_motion::Easing;
    match e {
        Easing::Linear => Some(AnimEasing::Linear),
        Easing::Ease => Some(AnimEasing::Ease),
        Easing::EaseIn => Some(AnimEasing::EaseIn),
        Easing::EaseOut => Some(AnimEasing::EaseOut),
        Easing::EaseInOut => Some(AnimEasing::EaseInOut),
        Easing::CubicBezier { x1, y1, x2, y2 } => {
            let pts = [*x1 as f32, *y1 as f32, *x2 as f32, *y2 as f32];
            (pts.iter().all(|v| v.is_finite())
                && (0.0..=1.0).contains(&pts[0])
                && (0.0..=1.0).contains(&pts[2]))
            .then(|| AnimEasing::CubicBezier(pts.map(f32::to_bits)))
        }
        Easing::PiecewiseLinear(stops) => {
            if !(2..=exact_scene::motion::MAX_LINEAR_STOPS).contains(&stops.len()) {
                return None;
            }
            let mut out = Vec::with_capacity(stops.len());
            for stop in stops {
                let input = finite(stop.input)?;
                if !(0.0..=1.0).contains(&input) {
                    return None;
                }
                out.push([input.to_bits(), finite(stop.output)?.to_bits()]);
            }
            Some(AnimEasing::PiecewiseLinear(out.into_boxed_slice()))
        }
        Easing::Steps { count, position } => {
            (*count <= exact_scene::motion::MAX_STEPS).then_some(AnimEasing::Steps {
                count: *count,
                position: *position as u8,
            })
        }
    }
}

/// The number an author wrote, without the digits that widening an `f32` adds.
#[cfg(not(exact_core_no_std))]
fn decimal(bits: u32) -> f64 {
    let written = f32::from_bits(bits).to_string();
    written.parse().expect("a printed number")
}

/// The inverse of [`convert_easing`].
#[cfg(not(exact_core_no_std))]
fn easing(e: &AnimEasing) -> exact_motion::Easing {
    use exact_motion::{Easing, LinearStop};
    match e {
        AnimEasing::Steps { count, position } => Easing::Steps {
            count: *count,
            position: exact_motion::StepPosition::from_wire(*position)
                .expect("validated step position"),
        },
        AnimEasing::Linear => Easing::Linear,
        AnimEasing::Ease => Easing::Ease,
        AnimEasing::EaseIn => Easing::EaseIn,
        AnimEasing::EaseOut => Easing::EaseOut,
        AnimEasing::EaseInOut => Easing::EaseInOut,
        AnimEasing::CubicBezier([x1, y1, x2, y2]) => Easing::CubicBezier {
            x1: decimal(*x1),
            y1: decimal(*y1),
            x2: decimal(*x2),
            y2: decimal(*y2),
        },
        AnimEasing::PiecewiseLinear(stops) => {
            let stop = |[input, output]: &[u32; 2]| LinearStop {
                input: decimal(*input),
                output: decimal(*output),
            };
            Easing::PiecewiseLinear(stops.iter().map(stop).collect())
        }
    }
}

#[cfg(not(exact_core_no_std))]
impl AnimEntry {
    /// The animation again, for a host that samples it itself.
    pub fn animation(&self) -> exact_motion::Animation {
        use exact_motion::{animation::Keyframe, Animation, Direction, FillMode, Property, Value};
        let color = |rgba: u32| {
            let [r, g, b, a] = rgba.to_be_bytes();
            Value::rgba8(r, g, b, a)
        };
        let keyframe = |stop: &AnimStop| {
            let four = |v: [u32; 4]| {
                let [x, y, z, w] = v.map(decimal);
                Value::four(x, y, z, w)
            };
            let values = [
                (Property::Opacity, stop.opacity.map(|v| four([v, 0, 0, 0]))),
                (Property::Translate, stop.translate.map(four)),
                (Property::Scale, stop.scale.map(|[x, y]| four([x, y, 0, 0]))),
                (Property::Rotate, stop.rotate.map(|v| four([v, 0, 0, 0]))),
                (
                    Property::BackgroundColor,
                    stop.background.map(|[light, _]| color(light)),
                ),
            ];
            let dark = stop.background.filter(|[light, dark]| light != dark);
            Keyframe {
                offset: decimal(stop.offset),
                easing: stop.easing.as_ref().map(easing),
                // An entry with a `transform` list is refused when it is read.
                transform: None,
                values: (values.into_iter())
                    .filter_map(|(property, value)| Some((property, value?)))
                    .collect(),
                dark: (dark.into_iter())
                    .map(|[_, dark]| (Property::BackgroundColor, color(dark)))
                    .collect(),
            }
        };
        Animation {
            name: self.name.to_string(),
            duration: decimal(self.duration_ms) / 1000.,
            delay: decimal(self.delay_ms) / 1000.,
            easing: easing(&self.easing),
            iterations: match self.infinite {
                true => f64::INFINITY,
                false => decimal(self.iterations),
            },
            direction: Direction::from_wire(self.direction).unwrap_or(Direction::Normal),
            fill: FillMode::from_wire(self.fill_mode).unwrap_or(FillMode::None),
            paused: self.paused,
            keyframes: exact_motion::Keyframes(self.stops.iter().map(keyframe).collect()),
        }
    }
}

#[cfg(not(exact_core_no_std))]
fn finite(value: f64) -> Option<f32> {
    let value = value as f32;
    value.is_finite().then_some(value)
}

/// The animations `text` names, each with the last `keyframes` rule of its name.
#[cfg(not(exact_core_no_std))]
pub fn named_animations(plan: &exact_plan::Plan, text: &str) -> Option<exact_motion::Animations> {
    let mut animations = exact_motion::Animations::parse(text).ok()?;
    if animations.0.len() > exact_motion::MAX_ANIMATIONS {
        return None;
    }
    for animation in &mut animations.0 {
        let row = plan
            .keyframes
            .iter()
            .rev()
            .find(|row| plan.str(row.name) == animation.name)?;
        animation.keyframes = exact_motion::Keyframes::parse(plan.str(row.css)).ok()?;
    }
    Some(animations)
}

#[cfg(not(exact_core_no_std))]
pub fn parse_keyframe_animation(
    plan: &exact_plan::Plan,
    is_exit: bool,
    value: &exact_plan::Value,
) -> Option<crate::Declaration> {
    use crate::Declaration;
    use exact_motion::Property;
    use exact_plan::Value;

    if matches!(value, Value::Option(None)) {
        return Some(Declaration::EmptyAnim(is_exit));
    }
    let text = value.as_str()?.trim();
    if ["", "none", "unset", "initial"]
        .iter()
        .any(|k| text.eq_ignore_ascii_case(k))
    {
        return Some(Declaration::EmptyAnim(is_exit));
    }
    let parsed = named_animations(plan, text)?;
    if parsed.0.is_empty() {
        return Some(Declaration::EmptyAnim(is_exit));
    }
    let mut entries = Vec::with_capacity(parsed.0.len());
    for anim in parsed.0 {
        if anim.name.len() > u16::MAX as usize {
            return None;
        }
        if anim.keyframes.0.len() > exact_motion::MAX_KEYFRAMES {
            return None;
        }
        if is_exit && (anim.paused || !anim.end_time().is_finite()) {
            return None;
        }
        let direction = anim.direction as u8;
        let fill_mode = anim.fill as u8;
        if direction > 3 || fill_mode > 3 {
            return None;
        }
        let duration_ms = finite(anim.duration * 1000.)?;
        let delay_ms = finite(anim.delay * 1000.)?;
        let infinite = anim.iterations == f64::INFINITY;
        let iterations = if infinite {
            0.
        } else {
            finite(anim.iterations)?
        };
        // Reject negative values even when they round to negative zero.
        if anim.duration < 0. || anim.iterations < 0. {
            return None;
        }
        let easing = convert_easing(&anim.easing)?;
        let mut stops = Vec::with_capacity(anim.keyframes.0.len());
        let mut prev_offset = 0.0f32;
        for frame in anim.keyframes.0.iter() {
            let offset = frame.offset as f32;
            if !(prev_offset..=1.0).contains(&offset) || frame.transform.is_some() {
                return None;
            }
            prev_offset = offset;
            let stop_easing = match &frame.easing {
                None => None,
                Some(e) => Some(convert_easing(e)?),
            };
            let mut stop = AnimStop {
                offset: offset.to_bits(),
                easing: stop_easing,
                opacity: None,
                translate: None,
                scale: None,
                rotate: None,
                background: None,
            };
            for (prop, val) in &frame.values {
                match prop {
                    Property::Opacity => {
                        stop.opacity = Some(finite(val.x)?.clamp(0., 1.).to_bits())
                    }
                    Property::Translate => {
                        let coords = [
                            finite(val.x)?,
                            finite(val.y)?,
                            finite(val.z)?,
                            finite(val.w)?,
                        ];
                        stop.translate = Some(coords.map(f32::to_bits));
                    }
                    Property::Scale => {
                        stop.scale = Some([finite(val.x)?.to_bits(), finite(val.y)?.to_bits()])
                    }
                    Property::Rotate => stop.rotate = Some(finite(val.x)?.to_bits()),
                    Property::BackgroundColor => {
                        let light = u32::from_be_bytes(val.to_rgba8());
                        let dark = frame
                            .dark
                            .iter()
                            .find(|(p, _)| *p == Property::BackgroundColor)
                            .map_or(light, |(_, dv)| u32::from_be_bytes(dv.to_rgba8()));
                        stop.background = Some([light, dark]);
                    }
                    _ => return None,
                }
            }
            stops.push(stop);
        }
        entries.push(AnimEntry {
            name: Cow::Owned(anim.name),
            duration_ms: duration_ms.to_bits(),
            delay_ms: delay_ms.to_bits(),
            iterations: iterations.to_bits(),
            infinite,
            paused: anim.paused,
            direction,
            fill_mode,
            easing,
            stops: stops.into_boxed_slice(),
        });
    }
    Some(Declaration::KeyframeAnims(AnimList::new(
        entries.into_boxed_slice(),
        is_exit,
    )))
}

#[cfg(test)]
mod tests {
    use super::*;
    use exact_motion::{Animations, Keyframes};

    #[test]
    fn stepped_turns_keep_the_css_timing_and_infinite_iteration() {
        let mut builder = exact_plan::builder::PlanBuilder::new(1, 1);
        builder.keyframes("spinStep", "from { rotate: 0deg } to { rotate: 360deg }");
        let plan = builder.finish().unwrap();
        for timing in [
            "steps(9)",
            "steps(9, end)",
            "steps(9, jump-end)",
            "steps(9, start)",
            "steps(9, jump-start)",
            "steps(9, jump-none)",
            "steps(9, jump-both)",
            "step-end",
            "step-start",
        ] {
            let text = format!("spinStep 900ms {timing} infinite");
            let value = exact_plan::Value::str(&text);
            let Some(crate::Declaration::KeyframeAnims(list)) =
                parse_keyframe_animation(&plan, false, &value)
            else {
                panic!("refused {text}");
            };
            let actual = list.entries()[0].animation();
            assert_eq!(actual, named_animations(&plan, &text).unwrap().0[0]);
        }
    }

    #[test]
    fn seeded_animation_entry_reads_back_as_the_author_wrote_it() {
        let css = "0% { opacity: 0.1; background-color: light-dark(#102030, #405060cc); \
                   animation-timing-function: ease-in } \
                   30% { translate: 10% 4.7px } to { opacity: 1; scale: 1.1 2 }";
        let text = "move 1.2s linear(0, 0.3 20%, 1) 0.3s 2.5 alternate both paused";
        let mut builder = exact_plan::builder::PlanBuilder::new(1, 1);
        builder.keyframes("move", css);
        let plan = builder.finish().unwrap();
        let value = exact_plan::Value::str(text);
        let Some(crate::Declaration::KeyframeAnims(list)) =
            parse_keyframe_animation(&plan, false, &value)
        else {
            panic!("the animation parses");
        };
        let mut wanted = Animations::parse(text).unwrap().0.remove(0);
        wanted.keyframes = Keyframes::parse(css).unwrap();
        assert_eq!(list.entries()[0].animation(), wanted);
    }
}
