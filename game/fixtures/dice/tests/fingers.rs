//! Fingers on dice: through the core's input, a save and a replay.
use exact_game_core::{InputEvent, InputKind, Player, Pointer, PointerPhase, Sim};
use exact_game_dice::{Args, Dice, Tray, HEIGHT, IDENTITY, SEED};
use PointerPhase::{Down, Move, Up};

/// A view of a hundred pixels to the unit.
const VIEW: [u32; 2] = [1200, 1200];

fn start() -> Sim {
    Sim::new::<Dice>(Args::default(), SEED, IDENTITY).unwrap()
}

fn tray(sim: &Sim) -> Tray {
    *sim.world().resource::<Tray>()
}

fn pointer(phase: PointerPhase, [x, y]: [f32; 2]) -> Pointer {
    let pixels = |v: f32| (v * VIEW[1] as f32 / HEIGHT) as i32 + VIEW[1] as i32 / 2;
    Pointer {
        position: [pixels(x), pixels(-y)],
        view_size: VIEW,
        view: 0,
        phase,
        ray: None,
    }
}

fn send(sim: &mut Sim, kind: InputKind) {
    let (at, player) = (sim.tick(), Player(0));
    sim.input(InputEvent { at, player, kind }).unwrap();
}

#[test]
fn one_pointer_plays_where_the_host_has_no_multi_touch() {
    let mut sim = start();
    let before = tray(&sim);
    for phase in [Down, Up] {
        send(
            &mut sim,
            InputKind::Pointer(pointer(phase, before.dice[2].at)),
        );
    }
    sim.step(1);
    let mut kept = before;
    kept.dice[2].kept = true;
    assert_eq!(tray(&sim), kept);
    for (phase, at) in [
        (Down, before.dice[1].at),
        (Move, [0.4, 3.0]),
        (Up, [0.4, 3.0]),
    ] {
        send(&mut sim, InputKind::Pointer(pointer(phase, at)));
    }
    sim.step(1);
    let [x, y] = tray(&sim).dice[1].at;
    assert!((x - 0.4).abs() < 0.02 && (y - 3.0).abs() < 0.02, "{x} {y}");
    assert!(!tray(&sim).dice[1].kept, "a drag is no tap");
}

#[cfg(exact_game_multi_touch)]
mod several {
    use super::*;
    use exact_game_core::{ContactSlot, Tick};
    use exact_game_replay::{Capsule, Recorder, Replay};
    use PointerPhase::Cancel;

    /// Five fingers land on five dice in one tick, each drags its own by its own
    /// amount, and they leave in another order. A copy loaded from a save made while
    /// all five are down goes on alike, and so does a replay. `slot` is the slot the
    /// host gives each finger.
    fn five(slot: fn(usize) -> ContactSlot) -> Result<(), String> {
        let mut live = start();
        let from = tray(&live).dice.map(|die| die.at);
        let to = |n: usize| [from[n][0] + 0.5 + n as f32 * 0.1, from[n][1] - 0.5];
        let steps: [(PointerPhase, &[usize], usize); 5] = [
            (Down, &[0, 1, 2, 3, 4], 5),
            (Move, &[4, 0, 3, 1, 2], 5),
            (Up, &[3, 0], 3),
            (Cancel, &[4], 2),
            (Up, &[1, 2], 0),
        ];
        let mut recorder = Recorder::start(&live, 1).unwrap();
        let mut loaded: Option<Sim> = None;
        let mut hashes = Vec::new();
        for (phase, fingers, held) in steps {
            for sim in [Some(&mut live), loaded.as_mut()].into_iter().flatten() {
                for &n in fingers {
                    let at = if phase == Down { from[n] } else { to(n) };
                    send(sim, InputKind::Contact(slot(n), pointer(phase, at)));
                }
                sim.step(1);
            }
            recorder.observe(&live).unwrap();
            hashes.push(live.hash());
            if let Some(loaded) = &loaded {
                assert_eq!(loaded.hash(), live.hash());
            }
            let dice = tray(&live).dice;
            let seen = dice.iter().filter(|die| die.grab.is_some()).count();
            if seen != held {
                return Err(format!("{seen} dice are held after {phase:?}, not {held}"));
            }
            if phase == Move {
                loaded = Some(Sim::load::<Dice>(&live.save()).unwrap());
            }
        }
        for (n, die) in tray(&live).dice.iter().enumerate() {
            let [x, y] = to(n);
            if (die.at[0] - x).abs() > 0.02 || (die.at[1] - y).abs() > 0.02 || die.kept {
                return Err(format!("die {n} is {die:?}, not at [{x}, {y}]"));
            }
        }
        let capsule = Capsule::decode(&recorder.finish().unwrap().encode()).unwrap();
        let mut replay = Replay::open::<Dice>(&capsule, IDENTITY).unwrap();
        for (tick, hash) in (1..).zip(hashes) {
            replay.step_to(Tick(tick)).unwrap();
            assert_eq!(replay.sim().hash(), hash, "the replay parts at tick {tick}");
        }
        Ok(())
    }

    #[test]
    fn five_fingers_drag_five_dice_through_a_save_and_a_replay() {
        five(|n| ContactSlot::ALL[n]).unwrap();
    }

    #[test]
    fn seeded_a_host_that_gives_every_finger_the_first_two_slots_is_refused() {
        let why = five(|n| ContactSlot::ALL[n % 2]).unwrap_err();
        assert!(why.contains("dice are held"), "{why}");
    }

    /// A page with devices hands each contact over with its slot above the phase.
    #[cfg(not(target_os = "android"))]
    #[test]
    fn the_pages_device_calls_name_each_contacts_slot() {
        use exact_game_web::devices;
        let mut page = exact_game_web::Session::new(1, 0);
        page.bytes = exact_game_core::data::encode(&Args::default());
        page.bytes.extend(SEED.to_le_bytes());
        assert_eq!(page.make::<Dice>(), 0, "{}", page.message);
        assert_eq!(page.attach(0, 1200.0, 1200.0, 1.0), 0, "{}", page.message);
        assert_eq!(devices::install(&mut page, Default::default()), 0);
        let from = tray(&start()).dice.map(|die| die.at);
        for (phase, down) in [(0, 0.0), (1, 1.0), (2, 1.0)] {
            for slot in [4, 2, 0, 3, 1] {
                let [x, y] = from[slot];
                let at = [600.0 + x * 100.0, 600.0 - (y - down) * 100.0].map(f64::from);
                let sent = devices::pointer(&mut page, at, [0.0; 2], (slot as u32) << 2 | phase);
                assert_eq!(sent, 0, "{}", page.message);
            }
            assert_eq!(page.advance(1), 0, "{}", page.message);
        }
        let dice = page.shared().read(tray).unwrap().dice;
        for (die, [x, y]) in dice.iter().zip(from) {
            assert!((die.at[0] - x).abs() < 0.02 && (die.at[1] - y + 1.0).abs() < 0.02);
            assert!(die.grab.is_none());
        }
        assert_ne!(devices::pointer(&mut page, [0.0; 2], [0.0; 2], 16 << 2), 0);
    }
}
