//! A number's mix at its ends: `self` at `t = 0` and `to` at `t = 1` for every pair
//! of finite numbers, a finite mix between any two, and between ordinary numbers the
//! bits `a + (b - a) * t` gives, which every pinned frame and track was made with.

use exact_game_math::{Lerp, Pose, Quat, Vec3};

type Check = Result<(), String>;
type Mix = fn(f32, f32, f32) -> f32;

/// Pairs at the boundaries: far apart in size, at the largest finite numbers, and
/// below the smallest normal one.
const PAIRS: [(f32, f32); 9] = [
    (1e8, 1.0),
    (1.0, 1e8),
    (-f32::MAX, f32::MAX),
    (f32::MAX, -f32::MAX),
    (f32::MAX, f32::MAX),
    (1e-45, 3e-45),
    (3e-45, -1e-38),
    (0.1, 0.7),
    (-0.0, 5.0),
];

fn check_ends(mix: Mix) -> Check {
    for (a, b) in PAIRS {
        let (at0, at1) = (mix(a, b, 0.0), mix(a, b, 1.0));
        if at0.to_bits() != a.to_bits() || at1.to_bits() != b.to_bits() {
            return Err(format!("{a} to {b}: {at0} at 0 and {at1} at 1"));
        }
        for t in [0.25f32, 0.5, 0.75, 1.0 - f32::EPSILON / 2.0] {
            let m = mix(a, b, t);
            let (lo, hi) = (a.min(b), a.max(b));
            if !(m.is_finite() && lo <= m && m <= hi) {
                return Err(format!("{a} to {b} at {t}: {m}, outside the ends"));
            }
        }
    }
    let half = mix(-f32::MAX, f32::MAX, 0.5);
    if half != 0.0 {
        return Err(format!("the middle of -MAX and MAX is {half}"));
    }
    Ok(())
}

#[test]
fn a_number_mixes_to_its_ends_and_between_them() {
    check_ends(|a, b, t| a.lerp(b, t)).unwrap();
}

#[test]
fn seeded_a_mix_that_loses_its_far_end_is_refused() {
    let e = check_ends(|a, b, t| a + (b - a) * t).unwrap_err();
    assert!(
        e.contains("100000000 to 1: 100000000 at 0 and 0 at 1"),
        "{e}"
    );
}

/// A small generator, so the cases are the same on every run and architecture.
fn next(state: &mut u64) -> u32 {
    *state = state
        .wrapping_mul(6364136223846793005)
        .wrapping_add(1442695040888963407);
    (*state >> 32) as u32
}

/// A finite number of moderate size from 32 random bits: exponents in 2^-40..2^40.
fn moderate(bits: u32) -> f32 {
    let exponent = 87 + (bits >> 23) % 80;
    f32::from_bits((bits & 0x807f_ffff) | exponent << 23)
}

/// Any finite number from 32 random bits.
fn any(bits: u32) -> f32 {
    let exponent = (bits >> 23) % 255;
    f32::from_bits((bits & 0x807f_ffff) | exponent << 23)
}

#[test]
fn between_ordinary_numbers_a_mix_keeps_its_bits() {
    let mut state = 7;
    for n in 0..2_000_000 {
        let number = if n % 2 == 0 { moderate } else { any };
        let (a, b) = (number(next(&mut state)), number(next(&mut state)));
        let t = (next(&mut state) >> 8).max(1) as f32 / (1u32 << 24) as f32;
        if !(b - a).is_finite() {
            continue;
        }
        let (got, was) = (a.lerp(b, t), a + (b - a) * t);
        assert_eq!(got.to_bits(), was.to_bits(), "{a} to {b} at {t}");
    }
}

/// The finding's trigger, through a pose drawn between two ticks.
#[test]
fn a_pose_drawn_at_its_next_tick_is_that_tick() {
    let pose = |x: f32| Pose {
        translation: Vec3::new(x, 0.0, 0.0),
        rotation: Quat::IDENTITY,
        scale: Vec3::ONE,
    };
    let (a, b) = (pose(1e8), pose(1.0));
    assert_eq!(Pose::between(a, b, 1.0, false).translation.x, 1.0);
    assert_eq!(a.lerp(b, 1.0).translation.x, 1.0);
    assert_eq!(Vec3::splat(1e8).lerp(Vec3::ONE, 1.0), Vec3::ONE);
    assert_eq!([1e8f32, -1e8].lerp([1.0, 2.0], 1.0), [1.0, 2.0]);
}

type Look = fn(Vec3, Vec3, Vec3) -> Pose;

/// An eye, a target, an up, and the direction +Y must lean to: `up` itself, but where
/// the look is along it, -Z, or +X when `up` is along Z.
const LOOKS: [[Vec3; 4]; 6] = [
    [Vec3::new(9.4, 4.45, 10.6), Vec3::ZERO, Vec3::Y, Vec3::Y],
    [Vec3::new(0.0, 5.0, 0.0), Vec3::ZERO, Vec3::Y, NORTH],
    [Vec3::ZERO, Vec3::new(0.0, 5.0, 0.0), Vec3::Y, NORTH],
    [Vec3::ZERO, Vec3::Z, Vec3::Z, Vec3::X],
    [Vec3::X, Vec3::new(-3.0, 0.0, 0.5), Vec3::Z, Vec3::Z],
    [Vec3::ONE, Vec3::new(1.0, 1.0, -7.0), Vec3::ONE, Vec3::ONE],
];
const NORTH: Vec3 = Vec3::new(0.0, 0.0, -1.0);

/// Each look puts its target straight ahead, along -Z, unmirrored and the right way up.
fn check_look(look: Look) -> Check {
    for [eye, target, up, top] in LOOKS {
        let pose = look(eye, target, up);
        let turn = |axis: Vec3| pose.rotation.rotate(axis);
        let ahead = (target - eye).normalize_or_zero();
        let miss = (turn(-Vec3::Z) - ahead).length();
        if pose.translation != eye || miss > 1e-5 {
            return Err(format!("{eye:?} misses {target:?} by {miss}"));
        }
        if turn(Vec3::Y).dot(top) < 0.5 {
            return Err(format!("{eye:?} to {target:?} leans away from {top:?}"));
        }
    }
    let still = look(Vec3::ONE, Vec3::ONE, Vec3::Y);
    if still.rotation != Quat::IDENTITY {
        return Err(format!("no direction gave {:?}", still.rotation));
    }
    Ok(())
}

#[test]
fn a_look_points_forward_at_its_target() {
    check_look(Pose::looking_at).unwrap();
}

#[test]
fn seeded_looks_the_wrong_way_or_without_a_fallback_are_refused() {
    let seeds: [(Look, &str); 2] = [
        (
            |eye, target, up| Pose::looking_at(eye, eye - (target - eye), up),
            "misses",
        ),
        (
            |eye, target, up| {
                let back = (eye - target).normalize_or_zero();
                let right = up.cross(back).normalize_or_zero();
                Pose {
                    translation: eye,
                    rotation: Quat::from_columns(right, back.cross(right), back),
                    ..Pose::IDENTITY
                }
            },
            "leans",
        ),
    ];
    for (seed, why) in seeds {
        let found = check_look(seed).unwrap_err();
        assert!(found.contains(why), "{found}");
    }
}
