//! How long `ScreenHud` takes to read N changed looks.
#![cfg(not(target_arch = "wasm32"))]

mod common;

use common::{new_renderer, view};
use exact_game_2d::{hud_list, HudRect, Sprites};
use exact_game_core::math::Vec2;
use exact_game_core::*;
use std::time::{Duration, Instant};

#[derive(Clone, Copy, Debug, PartialEq, Data)]
struct Count(u32, u32);

components! { resources: [Count] }

struct Rects;

impl Game for Rects {
    type Args = u32;

    fn registration() -> Registration {
        Registration::new()
            .list(list())
            .list(exact_game_2d::list())
            .list(hud_list())
            .list(exact_game_render_core::list())
    }

    fn setup(w: &mut World, count: &u32) {
        w.insert_resource(Count(*count, 0));
    }

    fn tick(w: &mut World, _: &Input, _: &u32) {
        w.resource_mut::<Count>().1 += 1;
    }

    fn present(_: &Read, _: &mut Present, _: &Settings) {}

    fn view(w: &Read, v: &mut ViewTick) {
        let Count(count, tick) = *w.resource::<Count>();
        for i in 0..count {
            let at = Vec2::new((i % 64) as f32, (i / 64) as f32);
            v.instance(&[i])
                .look(HudRect::new(at, Vec2::splat(1.), [tick as u8, 0, 0, 255]));
        }
    }
}

fn sync_time(count: u32) -> Duration {
    let settings = Settings::default();
    let mut sim = Sim::new::<Rects>(count, 1, Identity::default()).unwrap();
    let mut view = view(640, 400, 1.);
    let mut renderer = new_renderer(Sprites::screen_hud(), 1);
    let mut times: Vec<_> = (0..21)
        .map(|_| {
            sim.advance(1, &settings);
            sim.view(&mut view, &settings);
            let start = Instant::now();
            renderer.sync(&sim, &[&view]);
            start.elapsed()
        })
        .skip(1)
        .collect();
    times.sort();
    times[times.len() / 2]
}

#[test]
#[ignore = "a timing: run in release with --ignored --nocapture"]
fn changing_eight_times_as_many_rects_stays_below_quadratic_cost() {
    // Allow three times linear growth for tree depth, cache misses and host load.
    let small = sync_time(500);
    let large = sync_time(4000);
    println!("500 rects took {small:?}, 4000 took {large:?}");
    assert!(large < small * 24);
}
