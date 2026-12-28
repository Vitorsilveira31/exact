//! The list that both programs show, and the script that scrolls it.
use crate::support::{Harness, Mono};
use exact_core_engine::{CoreEngine, HostInputs};
use exact_engine_api::{Engine, Viewport};
use exact_painted::Read;
use exact_uniform::Picture;
use exact_uniform_text::BundledShaper;
use std::{cell::RefCell, fmt::Write as _, rc::Rc};

pub const WINDOW: [u32; 2] = [1280, 800];
pub const COLUMNS: usize = 5;
pub const CARDS: usize = 400;
/// The height of a row with the gap below it.
pub const ROW: f64 = 375. + 24.;

/// How far down the list is after `t` seconds of flings of 3,000 points, down and back up.
/// `appkit.swift` has the same script.
pub fn offset(t: f64, reach: f64) -> f64 {
    let fling = (t / 1.2).floor();
    let part = (1. - (-(t - fling * 1.2) / 0.35).exp()) / (1. - (-1.2f64 / 0.35).exp());
    let at = (fling + part) * 3000. % (2. * reach);
    if at > reach { 2. * reach - at } else { at }
}

/// The title, the price and the price before, if any, of a card. `appkit.swift` has the same.
fn card(i: usize) -> (String, String, Option<String>) {
    let name = [
        "Meadow", "Cairn", "Thicket", "Cove", "Harbor", "Juniper", "Slate", "Ember",
    ][i % 8];
    let cloth = ["Twill", "Canvas", "Flannel", "Corduroy", "Wool"][i % 5];
    let long = [" in Weathered Stone and Oat", "", ""][i % 3];
    let price = 60 + i * 37 % 190;
    let cents = i * 53 % 100;
    let before = i
        .is_multiple_of(4)
        .then(|| format!("${}.{cents:02}", price + 35));
    (
        format!("{name} {cloth} Jacket {i:03}{long}"),
        format!("${price}.{cents:02}"),
        before,
    )
}

fn source() -> String {
    let [width, height] = WINDOW;
    let mut out = format!(
        "component List:\n  view:\n    scroll width={width} height={height} background-color=\"#ffffff\":\n      column padding=24 gap=24:\n"
    );
    for i in 0..CARDS {
        if i % COLUMNS == 0 {
            out.push_str("        row gap=18 flex-shrink=0 height=375:\n");
        }
        let (title, price, before) = card(i);
        write!(
            out,
            r##"          column width=232 gap=6 flex-shrink=0:
            image "{i}" width=232 height=309 flex-shrink=0 object-fit="cover" border-radius=8 alt="" background-color="#f4f1ec"
            text "{title}" font-size=14 line-height="18px" height=36 line-clamp=2 overflow="hidden" color="#1c1b19"
            row gap=6 align-items="baseline":
              text "{price}" font-size=15 font-weight=700 color="#1c1b19"
"##
        )
        .unwrap();
        if let Some(before) = before {
            writeln!(
                out,
                r##"              text "{before}" font-size=13 color="#6e6a63" text-decoration-line="line-through""##
            )
            .unwrap();
        }
    }
    out
}

/// The list as the engine lays it out.
pub fn read() -> Read {
    let host = HostInputs {
        viewport: Viewport {
            width: WINDOW[0] as f32,
            height: WINDOW[1] as f32,
            font: 17.,
        },
        platform: Box::new(Mono),
        column: exact_core_plan::StyleColumn::Web,
    };
    let mut engine = CoreEngine::new(contract::compile(&source()).unwrap(), 1, host).unwrap();
    let driver = || {
        let shaper = Rc::new(RefCell::new(BundledShaper::default()));
        exact_core_layout::driver_all_with_inline(shaper)
    };
    engine.set_tier2_layout_factory(Box::new(driver), Box::new(()));
    engine.open("/").unwrap();
    let mut session = Harness {
        engine,
        scene: Default::default(),
        last_revision: None,
    };
    session.sync_scene();
    exact_painted::read(session.snapshot()).unwrap()
}

/// 24 pictures of 600 by 800, which stand for the decoded photographs of a shop.
/// `appkit.swift` has the same.
pub fn photographs() -> Vec<Picture> {
    let photograph = |i: u32| {
        let pixel = |x: u32, y: u32| {
            let ring = (x * x + y * y) / (2000 + i * 300) % 2;
            [x * 255 / 600, y * 255 / 800, i * 10 + ring * 15, 255].map(|channel| channel as u8)
        };
        Picture {
            size: [600, 800],
            pixels: (0..600 * 800)
                .flat_map(|at| pixel(at % 600, at / 600))
                .collect(),
        }
    };
    (0..24).map(photograph).collect()
}
