//! How an element looks while it plays `-exact-exit-animation` (LLP 1063).
use exact_motion::{Animations, Change, Engine, Property, Value};
use exact_scene::motion::decode_base64_wire;

const NODE: u64 = 1;

/// One element on its way out.
pub(crate) struct Exit {
    engine: Engine,
    size: [f64; 2],
    end: f64,
}

impl Exit {
    /// Start from the element's size and from the place, scale, angle and opacity that it has.
    pub fn play(wire: &str, size: [f64; 2], look: [f64; 6]) -> Option<Self> {
        let exit = decode_base64_wire(wire).ok()?.exit;
        let exit = Animations(exit.iter().map(crate::keyframes::animation).collect());
        let [x, y, scale_x, scale_y, rotate, opacity] = look;
        let mut engine = Engine::new();
        engine.set_translate_box(NODE, Some((size[0], size[1])));
        for (property, value) in [
            (Property::Translate, Value::new(x, y)),
            (Property::Scale, Value::new(scale_x, scale_y)),
            (Property::Rotate, Value::scalar(rotate)),
            (Property::Opacity, Value::scalar(opacity)),
        ] {
            let change = Change {
                node: NODE,
                property,
                value,
                velocity: None,
            };
            engine.observe(change).ok()?;
        }
        let end = engine.play_exit(NODE, &exit).ok()?;
        Some(Self { engine, size, end })
    }

    /// The place, scale, angle and opacity after `seconds`, or none once the element is gone.
    pub fn sample(&mut self, seconds: f64) -> Option<[f64; 6]> {
        if seconds >= self.end {
            return None;
        }
        self.engine.advance(seconds).ok()?;
        let value = |property| self.engine.sampled_value(NODE, property);
        let at = value(Property::Translate)?;
        let scale = value(Property::Scale)?;
        Some([
            at.x + at.z / 100. * self.size[0],
            at.y + at.w / 100. * self.size[1],
            scale.x,
            scale.y,
            value(Property::Rotate)?.x,
            value(Property::Opacity)?.x,
        ])
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use exact_scene::motion::{WireAnim, WireEasing, WireStop};

    const EMPTY: WireStop = WireStop {
        offset: 1.,
        easing: None,
        opacity: None,
        translate: None,
        scale: None,
        rotate: None,
        background: None,
    };

    fn exit(stop: WireStop, infinite: bool) -> Option<Exit> {
        let anim = WireAnim {
            name: "leave".into(),
            duration_ms: 200.,
            delay_ms: 100.,
            iterations: 1.,
            infinite,
            paused: false,
            direction: 0,
            fill_mode: 0,
            easing: WireEasing::Linear,
            stops: vec![stop],
        };
        let wire = exact_scene::motion::encode_base64_motion(&[], &[anim], None).unwrap();
        Exit::play(&wire, [100., 40.], [10., 0., 1., 1., 0., 0.8])
    }

    #[test]
    fn an_exit_starts_from_the_look_that_the_element_had() {
        let stop = WireStop {
            opacity: Some(0.),
            translate: Some([0., 0., 0., 50.]),
            ..EMPTY
        };
        let mut exit = exit(stop, false).unwrap();
        let mut look = |at: f64| {
            let look = exit.sample(at)?;
            Some(look.map(|n| (n * 100.).round() / 100.))
        };
        for waiting in [0., 0.1] {
            assert_eq!(look(waiting), Some([10., 0., 1., 1., 0., 0.8]));
        }
        assert_eq!(look(0.2), Some([5., 10., 1., 1., 0., 0.4]));
        assert_eq!(look(0.31), None);
    }

    #[test]
    fn every_exit_ends() {
        let mut still = exit(EMPTY, false).unwrap();
        assert!(still.sample(0.29).is_some() && still.sample(0.31).is_none());
        assert!(exit(EMPTY, true).is_none());
    }
}
