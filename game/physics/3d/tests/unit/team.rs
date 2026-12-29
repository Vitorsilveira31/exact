use super::*;
use crate::fallback_tests::common::{body, circle, scene, stack, Sim};
use exact_game_math::{Pose, Vec3};
use std::num::NonZeroUsize;

const TICKS: u32 = 40;

/// Each tick's save of a pile on a kinematic floor that slides, with a joint in every
/// tenth column and balls that fall on it and bounce, solved by `workers` threads.
fn saves(workers: usize, fault: Option<Fault>) -> Vec<Vec<u8>> {
    let mut sim: Sim = scene();
    set_workers(&mut sim, NonZeroUsize::new(workers).unwrap());
    let floor = sim.edit(|w| {
        let (floor, boxes) = stack(w, 10, 6, true);
        for pair in boxes.as_chunks::<20>().0.iter().map(|c| [c[0], c[1]]) {
            let joint = w.spawn(());
            let row = Joint3D {
                endpoints: pair.map(EntityKey::from_entity),
                rest_length: 1.04,
                hertz: 4.,
                damping_ratio: 0.7,
                ..Default::default()
            };
            set(w, joint, row);
        }
        for i in 0..24 {
            let ball = body(w, i as f32 * 0.43, 7.5, 2, circle(0.3));
            w.insert(
                ball,
                Material {
                    friction: 0.3,
                    restitution: 0.6,
                },
            );
            set(
                w,
                ball,
                Velocity3D {
                    linear: [0., -8., 0.],
                    ..Default::default()
                },
            );
        }
        floor
    });
    FAULT.set(fault);
    let saves = (0..TICKS)
        .map(|tick| {
            sim.edit(|w| {
                let mut pose: Pose = w.require::<Transform>(floor).0;
                pose.translation += Vec3::new(0.01 * (tick % 3) as f32, 0., 0.);
                w.insert(floor, KinematicTarget { active: 1, pose });
            });
            sim.step(1);
            sim.save_uncompressed()
        })
        .collect();
    FAULT.set(None);
    saves
}

/// The first tick at which two runs differ.
fn differ(a: &[Vec<u8>], b: &[Vec<u8>]) -> Option<usize> {
    a.iter().zip(b).position(|(a, b)| a != b)
}

#[test]
fn a_world_is_the_same_whatever_the_number_of_threads() {
    let alone = saves(1, None);
    assert_eq!(LED.get(), 0, "one worker solved its step as a team");
    for workers in [2, 3, 8] {
        LED.set(0);
        assert_eq!(differ(&alone, &saves(workers, None)), None, "{workers}");
        assert_eq!(LED.get(), 0xff, "a phase the pile never reached");
    }
}

#[test]
fn seeded_a_worker_that_keeps_stale_gaps_and_a_lost_patch_are_refused() {
    let alone = saves(1, None);
    for fault in [Fault::StaleGaps, Fault::LostPatch] {
        let tick = differ(&alone, &saves(3, Some(fault)));
        assert!(tick.is_some(), "{fault:?} changed nothing");
    }
}

/// The step ends in a panic, whether the caller or another worker meets it: neither
/// waits for the other.
#[test]
fn a_worker_that_panics_leaves_no_other_waiting() {
    for _ in 0..8 {
        let step = std::panic::AssertUnwindSafe(|| saves(3, Some(Fault::Panic)));
        assert!(std::panic::catch_unwind(step).is_err());
    }
}
