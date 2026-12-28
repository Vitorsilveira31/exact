//! Five fingers through the Android host drag five dice: the shell's samples, at a
//! density that is not one, pass the crossing, the adapter, the pump and the mount
//! into the world. Where no Vulkan device opens, the check says it was not run.
#![cfg(all(target_os = "linux", exact_game_multi_touch))]

mod hosted;

use exact_android_shell::{Input, Lifecycle, Phase, PointerSample, RawViewFacts};
use exact_game_android::{Registered, VulkanSurface};
use exact_game_bake::{expected_table, BakeSpec, RendererKind, TargetKind};
use exact_game_core::Sim;
use exact_game_dice::{Tray, HEIGHT};
use exact_game_host::{HostTime, MAX_INPUTS};
use exact_game_hosted::HostedWorld;
use exact_game_mount::{Posted, UnsentKind};
use hosted::*;
use std::time::{Duration, Instant};

const DENSITY: f32 = 2.625;
const SIDE: u32 = 630;

fn spec() -> BakeSpec {
    BakeSpec {
        name: "dice",
        renderer: RendererKind::Standard,
        producers: exact_game_dice::producers,
        make_world: |caps, eager| exact_game_dice::hosted_world_for(None, caps, eager),
        view: exact_game_android::host_facts(raw(SIDE, SIDE).derive().unwrap()),
        frames: 8,
        period_ns: PERIOD,
        probes: &[],
        compute_shaders: None,
        render_shaders: None,
    }
}

/// Each die's place in hundredths of a unit, then 1 if it is held.
fn record(sim: &Sim) -> Option<String> {
    let dice = sim.world().resource::<Tray>().dice.map(|die| {
        let [x, y] = die.at.map(|side| (side * 100.0).round());
        format!("{x} {y} {}", u8::from(die.grab.is_some()))
    });
    Some(dice.join(","))
}

/// Drags the five dice at once, each a unit down, and lifts the fingers in another
/// order. The pump takes the inputs that `carried` admits.
fn five(carried: fn(&Input) -> bool) -> Option<Result<(), String>> {
    let (executor, device) = vulkan_or_skip("five fingers")?;
    let game = Game {
        registered: Registered {
            name: "dice",
            hosted: |args, bundle| -> Result<HostedWorld, _> {
                Ok(exact_game_dice::hosted_world(args, bundle)?.with_record(record))
            },
            bundle_sha256: None,
            hosted_with_assets: None,
        },
        spec,
        table: || expected_table(&spec(), TargetKind::Vulkan).unwrap(),
    };
    let (dir, saves) = saves("fingers");
    let host = host(executor, VulkanSurface::default(), saves, 1);
    let options = Options {
        read: false,
        observe: false,
        ..Options::default()
    };
    let mut run = open(&game, &bundle(&game), host, device, options).unwrap();
    let facts = RawViewFacts {
        density: DENSITY,
        ..raw(SIDE, SIDE)
    };
    assert!(run.main.update_facts(&run.window, facts));
    for edge in [Lifecycle::Resume, Lifecycle::WindowFocus(true)] {
        let (wall, now) = crossing_clocks();
        assert!(run.main.lifecycle(edge, wall, now));
    }
    let carry = |run: &mut Run<Host>| {
        let mut batch = run.frame.drain();
        batch.inputs.retain(carried);
        let applied = run.pump.apply(batch, &mut run.handle);
        applied.map(|_| ()).map_err(|why| why.0)
    };
    let until = |run: &mut Run<Host>, want: &str| -> Result<(), String> {
        let deadline = Instant::now() + Duration::from_secs(10);
        let mut last = String::new();
        while Instant::now() < deadline {
            carry(run)?;
            run.turn().map_err(|why| why.0)?;
            if let Some(record) = run.handle.take_record() {
                last = record.text;
                if last == want {
                    return Ok(());
                }
            }
        }
        Err(format!("the dice are {last}, not {want}"))
    };
    let from = [
        [-1.4, 4.0],
        [1.4, 2.0],
        [-1.4, 0.0],
        [1.4, -2.0],
        [-1.4, -4.0],
    ];
    let shown = |down: f32, held: [u8; 5]| {
        let dice: Vec<_> = from
            .iter()
            .zip(held)
            .map(|([x, y], held)| format!("{} {} {held}", x * 100.0, (y - down) * 100.0))
            .collect();
        dice.join(",")
    };
    let send = |run: &Run<Host>, n: usize, phase: Phase, down: f32| {
        let pixels = |v: f32| (v / HEIGHT + 0.5) * SIDE as f32;
        let sample = PointerSample {
            id: n as i32,
            phase,
            at_ns: crossing_clocks().1,
            x_px: pixels(from[n][0]),
            y_px: pixels(down - from[n][1]),
            density: 1.0,
            primary: n == 0 && phase == Phase::Down,
        };
        assert!(run.main.input(Input::Pointer(sample)), "{sample:?}");
    };
    let result = (|| {
        until(&mut run, &shown(0.0, [0; 5]))?;
        for n in 0..5 {
            send(&run, n, Phase::Down, 0.0);
        }
        until(&mut run, &shown(0.0, [1; 5]))?;
        for n in [3, 0, 4, 1, 2] {
            send(&run, n, Phase::Move, 1.0);
        }
        until(&mut run, &shown(1.0, [1; 5]))?;
        // The app's posts fill the queue before the next tick.
        let refused = (0..=MAX_INPUTS).find_map(|_| {
            let (at, text) = (HostTime(crossing_clocks().1), "{}".into());
            run.handle.input(Posted::Post { at, text }).err()
        });
        assert_eq!(refused.unwrap().kind, UnsentKind::Capacity);
        for n in [2, 0] {
            send(&run, n, Phase::Up, 1.0);
        }
        carry(&mut run)?;
        if run.pump.waiting() != 0 {
            return Err("a release waits behind the app's posts".into());
        }
        until(&mut run, &shown(1.0, [0, 1, 0, 1, 1]))?;
        for edge in [Lifecycle::Stop, Lifecycle::Start] {
            let (wall, now) = crossing_clocks();
            assert!(run.main.lifecycle(edge, wall, now));
        }
        until(&mut run, &shown(1.0, [0; 5]))?;
        // The stop released the fingers still down. Their later samples do not block a new down.
        send(&run, 1, Phase::Move, 2.0);
        send(&run, 1, Phase::Up, 2.0);
        send(&run, 1, Phase::Down, 1.0);
        until(&mut run, &shown(1.0, [0, 1, 0, 0, 0]))?;
        let (wall, now) = crossing_clocks();
        assert!(run.main.lifecycle(Lifecycle::WindowFocus(false), wall, now));
        until(&mut run, &shown(1.0, [0; 5]))
    })();
    drop(run);
    let _ = std::fs::remove_dir_all(dir);
    Some(result)
}

#[test]
fn five_fingers_drag_five_dice_on_android() {
    let _driver = one_at_a_time();
    if let Some(played) = five(|_| true) {
        played.unwrap();
    }
}

#[test]
fn seeded_a_carrier_that_keeps_the_first_finger_alone_is_refused() {
    let _driver = one_at_a_time();
    let first = |input: &Input| !matches!(input, Input::Pointer(sample) if sample.id != 0);
    if let Some(played) = five(first) {
        assert!(played.unwrap_err().starts_with("the dice are"));
    }
}
