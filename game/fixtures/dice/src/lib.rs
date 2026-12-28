//! Five dice. A tap keeps a die or lets it go, and a drag moves it. Each finger
//! holds its own die, whatever the other fingers do.
#![forbid(unsafe_code)]

use exact_game_2d::{Atlas, Shape, Sprites};
use exact_game_core::math::{Pose, Vec2, Vec3};
use exact_game_core::*;
use exact_game_render_core::{Place, Renderer};

#[cfg(not(target_arch = "wasm32"))]
mod hosted;
#[cfg(not(target_arch = "wasm32"))]
pub use hosted::{hosted_world, hosted_world_for};

pub const IDENTITY: Identity = Identity {
    logic: 0x5d1c_e0f5_7a91_44b2,
    content: 0,
};

/// The seed the page, the app and the tests start a world from.
pub const SEED: u64 = 1;

/// The view's height, in units.
pub const HEIGHT: f32 = 12.0;

/// Half a die's side, in units.
pub const HALF: f32 = 1.0;

/// How far a finger travels before its press is a drag and no longer a tap, in units.
pub const SLOP: f32 = 0.4;

#[derive(Clone, Copy, Debug, Default, PartialEq, Data)]
pub struct Args {
    pub paused: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Data)]
pub struct Die {
    pub at: [f32; 2],
    pub kept: bool,
    pub grab: Option<Grab>,
}

/// The finger that holds a die, from its down to its up.
#[derive(Clone, Copy, Debug, PartialEq, Data)]
pub struct Grab {
    pub slot: ContactSlot,
    /// Where the finger went down, and where the die was then.
    pub down: [f32; 2],
    pub from: [f32; 2],
    pub dragged: bool,
}

/// The die at index `n` shows `n + 1` pips.
#[derive(Clone, Copy, Debug, PartialEq, Data)]
pub struct Tray {
    pub dice: [Die; 5],
}

components! {
    resources: [Tray],
}

pub struct Dice;

/// Where the pointer is, in units from the view's centre, up positive.
fn place(p: &Pointer) -> [f32; 2] {
    let [w, h] = p.view_size.map(|side| side.max(1) as f32);
    let [x, y] = p.position.map(|side| side as f32);
    [(x - w / 2.0) / h * HEIGHT, (h / 2.0 - y) / h * HEIGHT]
}

impl Tray {
    fn finger(&mut self, slot: ContactSlot, phase: PointerPhase, at: [f32; 2]) {
        if phase == PointerPhase::Down {
            let inside = |die: &&mut Die| (0..2).all(|i| (at[i] - die.at[i]).abs() <= HALF);
            let free = |die: &&mut Die| die.grab.is_none();
            if let Some(die) = self.dice.iter_mut().rev().filter(free).find(inside) {
                die.grab = Some(Grab {
                    slot,
                    down: at,
                    from: die.at,
                    dragged: false,
                });
            }
            return;
        }
        for die in &mut self.dice {
            let Some(grab) = die.grab.as_mut().filter(|grab| grab.slot == slot) else {
                continue;
            };
            let by = [at[0] - grab.down[0], at[1] - grab.down[1]];
            grab.dragged |= by.iter().any(|d| d.abs() > SLOP);
            if grab.dragged {
                die.at = [grab.from[0] + by[0], grab.from[1] + by[1]];
            }
            if matches!(phase, PointerPhase::Up | PointerPhase::Cancel) {
                die.kept ^= phase == PointerPhase::Up && !grab.dragged;
                die.grab = None;
            }
        }
    }
}

impl Game for Dice {
    type Args = Args;

    fn registration() -> Registration {
        Registration::new()
            .hz(60)
            .pause("paused")
            .list(list())
            .list(exact_game_2d::list())
            .list(exact_game_render_core::list())
    }

    fn setup(w: &mut World, _: &Args) {
        let dice = [
            [-1.4, 4.0],
            [1.4, 2.0],
            [-1.4, 0.0],
            [1.4, -2.0],
            [-1.4, -4.0],
        ]
        .map(|at| Die {
            at,
            kept: false,
            grab: None,
        });
        w.insert_resource(Tray { dice });
    }

    fn tick(w: &mut World, input: &Input, _: &Args) {
        let player = input.player(Player(0));
        // A host without multi-touch delivers its one pointer through `pointers()`.
        let single = player.pointers().map(|p| (ContactSlot::First, p));
        for (slot, p) in player.contacts().chain(single) {
            w.resource_mut::<Tray>().finger(slot, p.phase, place(p));
        }
    }

    fn view(read: &Read, view: &mut ViewTick) {
        view.camera(Camera::new(Pose::IDENTITY, Lens::orthographic(HEIGHT)));
        let [w, h] = view.size_pixels().map(|side| side.max(1) as f32);
        let felt = Shape::rounded_box(
            Vec2::new(w / h, 1.0) * (HEIGHT / 2.0),
            0.0,
            [22, 78, 70, 255],
        );
        view.instance("felt").look(felt.layer(-1));
        let at = |[x, y]: [f32; 2]| {
            Place(Pose {
                translation: Vec3::new(x, y, 0.0),
                ..Pose::IDENTITY
            })
        };
        for (n, die) in (0i32..).zip(&read.resource::<Tray>().dice) {
            // A held die is drawn over the others.
            let layer = n as i16 * 2 + if die.grab.is_some() { 10 } else { 0 };
            let fill = if die.kept {
                [255, 196, 84, 255]
            } else {
                [250, 247, 238, 255]
            };
            let rim = if die.grab.is_some() {
                [255, 112, 82, 255]
            } else {
                [12, 46, 42, 255]
            };
            let body = Shape::rounded_box(Vec2::new(HALF, HALF), 0.25, fill).outline(0.1, rim);
            view.instance(&[n, 0])
                .look(at(die.at))
                .look(body.layer(layer));
            for (i, [x, y]) in (1..).zip(PIPS[n as usize]) {
                let pip = Shape::circle(0.16, [30, 40, 44, 255]).layer(layer + 1);
                view.instance(&[n, i])
                    .look(at([die.at[0] + x * HALF / 2.0, die.at[1] + y * HALF / 2.0]))
                    .look(pip);
            }
        }
    }
}

/// The pips of each face, on a grid whose step is half of `HALF`.
const PIPS: [&[[f32; 2]]; 5] = [
    &[[0.0, 0.0]],
    &[[-1.0, 1.0], [1.0, -1.0]],
    &[[-1.0, 1.0], [0.0, 0.0], [1.0, -1.0]],
    &[[-1.0, 1.0], [1.0, 1.0], [-1.0, -1.0], [1.0, -1.0]],
    &[
        [-1.0, 1.0],
        [1.0, 1.0],
        [0.0, 0.0],
        [-1.0, -1.0],
        [1.0, -1.0],
    ],
];

pub fn producers(renderer: &mut Renderer) {
    renderer.add(Sprites::new(Atlas::flat(1, 1, &[[255; 4]])).shapes());
}

#[cfg(not(target_os = "android"))]
impl exact_game_web::WebGame for Dice {
    fn producers(renderer: &mut Renderer) {
        producers(renderer);
    }

    fn identity() -> Identity {
        IDENTITY
    }

    /// Each die's place in hundredths of a unit, and whether it is kept and held.
    fn inspect(sim: &Sim) -> String {
        let dice = sim.world().resource::<Tray>().dice.map(|die| {
            let [x, y] = die.at.map(|side| (side * 100.0) as i32);
            format!("[{x},{y},{},{}]", die.kept, die.grab.is_some())
        });
        format!("{{\"dice\":[{}]}}", dice.join(","))
    }
}

#[cfg(target_arch = "wasm32")]
exact_game_web::export!(Dice);
