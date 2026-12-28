//! How a page looks while it plays its `::view-transition-new` or `::view-transition-old`
//! (LLP 1013 D3).
use exact_motion::{Property, Value};
use exact_scene::motion::decode_base64_wire;

/// The translation in dp and in hundredths of the page, the scale, the angle and the opacity
/// after `seconds`. The last animation that sets a property wins, as in CSS.
pub(crate) fn sample(wire: &str, seconds: f64) -> Option<[f64; 8]> {
    let motion = decode_base64_wire(wire).ok()?.exit;
    let list: Vec<_> = motion.iter().map(crate::keyframes::animation).collect();
    let value = |property, rest: Value| {
        list.iter().fold(rest, |now, a| {
            a.sample(seconds, property, now).unwrap_or(now)
        })
    };
    let at = value(Property::Translate, Value::four(0., 0., 0., 0.));
    let scale = value(Property::Scale, Value::new(1., 1.));
    Some([
        at.x,
        at.y,
        at.z,
        at.w,
        scale.x,
        scale.y,
        value(Property::Rotate, Value::scalar(0.)).x,
        value(Property::Opacity, Value::scalar(1.)).x,
    ])
}

#[cfg(test)]
mod tests {
    use super::*;
    use exact_scene::motion::{encode_base64_motion, WireAnim, WireEasing, WireStop};

    const EMPTY: WireStop = WireStop {
        offset: 0.,
        easing: None,
        opacity: None,
        translate: None,
        scale: None,
        rotate: None,
        background: None,
    };

    fn anim(delay_ms: f32, fill_mode: u8, stop: WireStop) -> WireAnim {
        WireAnim {
            name: "enter".into(),
            duration_ms: 200.,
            delay_ms,
            iterations: 1.,
            infinite: false,
            paused: false,
            direction: 0,
            fill_mode,
            easing: WireEasing::Linear,
            stops: vec![stop],
        }
    }

    #[test]
    fn seeded_page_plays_each_property_from_its_keyframes_to_its_place() {
        let fades = WireStop {
            opacity: Some(0.),
            translate: Some([8., 0., 0., 50.]),
            ..EMPTY
        };
        let turns = WireStop {
            scale: Some([0.5, 2.]),
            rotate: Some(90.),
            ..EMPTY
        };
        // The second starts late and, without a fill, leaves the page alone until then.
        let list = [anim(0., 3, fades), anim(100., 0, turns)];
        let wire = encode_base64_motion(&[], &list, None).unwrap();
        for (seconds, look) in [
            (0., [8., 0., 0., 50., 1., 1., 0., 0.]),
            (0.1, [4., 0., 0., 25., 0.5, 2., 90., 0.5]),
            (0.2, [0., 0., 0., 0., 0.75, 1.5, 45., 1.]),
            (0.3, [0., 0., 0., 0., 1., 1., 0., 1.]),
        ] {
            let round = |n: f64| (n * 1000.).round() / 1000.;
            assert_eq!(
                sample(&wire, seconds).unwrap().map(round),
                look,
                "{seconds}"
            );
        }
        assert_eq!(sample("not a wire", 0.), None);
    }
}
