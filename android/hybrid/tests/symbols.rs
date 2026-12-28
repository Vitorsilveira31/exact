//! End-to-end Android HWUI symbol publication, Material/template path resolution,
//! tint forwarding, and W1 seam seed (`LLP 1224.000` D2).

#![cfg(all(exact_native, exact_typography, exact_canvas_images))]

#[cfg(exact_dynamic_colours)]
mod wire;

#[cfg(exact_dynamic_colours)]
use exact_android::{FixedMeasure, Session};
use exact_core_engine::{CoreEngine, HostInputs};
use exact_core_plan::StyleColumn;
#[cfg(exact_dynamic_colours)]
use exact_engine_api::SafeAreaInsets;
use exact_engine_api::{Engine, Measurement, Metrics, StyledPlatform, Viewport};
use exact_scene::{ImageSource, Snapshot};
use std::path::Path;

struct FixedStyled;
impl StyledPlatform for FixedStyled {
    fn measure(&self, _measurement: &Measurement<'_>) -> Metrics {
        Metrics {
            width: 40.0,
            height: 18.0,
            baseline: 14.0,
        }
    }
}

#[cfg(exact_dynamic_colours)]
#[test]
fn plant_life_symbols_and_forma_icons_encode_to_tinted_android_vectors() {
    let root = Path::new(env!("CARGO_MANIFEST_DIR"))
        .parent()
        .unwrap()
        .parent()
        .unwrap();
    let plan = contract::compile_path(&root.join("apps/plant-life/app.contract"))
        .expect("compile apps/plant-life with app.forma icons");
    let bytes = plan.encode();

    let viewport = Viewport {
        width: 390.0,
        height: 844.0,
        font: 16.0,
    };
    let mut session = Session::boot(&bytes, 1, viewport, SafeAreaInsets::default(), FixedMeasure)
        .expect("boot plant-life hybrid session");
    let delta = session.take_and_acknowledge_delta().expect("initial delta");
    let mut scene = wire::Mirror::default();
    scene.apply(&delta);
    let mut tints = Vec::new();
    for (id, image) in &scene.nodes {
        // `KIND_IMAGE` in Scene.kt. The delta has its own numbers, not those of the scene.
        if image.kind != 6 {
            continue;
        }
        let url = &image.image_url;
        assert!(
            url.starts_with(exact_android::symbols::VECTOR_PREFIX),
            "image {id} has no vector payload in {url:?}"
        );
        assert!(
            url.contains('M'),
            "image {id} has no Move segment in {url:?}"
        );
        assert!(image.has_text_color, "image {id} has no tint");
        assert_ne!(image.text_color, 0, "image {id} lost its authored tint");
        tints.push(image.text_color);
    }
    assert!(
        tints.len() >= 8,
        "expected at least 8 plant-life HUD image nodes, got {}",
        tints.len()
    );
    assert!(
        tints.contains(&0xFFF5CB5C),
        "missing gold coin tint in {tints:#x?}"
    );
    assert!(
        tints.contains(&0xFF8EE09C),
        "missing leaf green tint in {tints:#x?}"
    );
    assert!(
        tints.contains(&0xFF7CC4FA),
        "missing water blue tint in {tints:#x?}"
    );
}

#[test]
fn seeded_apple_mode_collapses_forma_icon_while_portable_mode_preserves_it() {
    let root = Path::new(env!("CARGO_MANIFEST_DIR"))
        .parent()
        .unwrap()
        .parent()
        .unwrap();
    let plan = contract::compile_path(&root.join("apps/plant-life/app.contract"))
        .expect("compile apps/plant-life");
    let viewport = Viewport {
        width: 390.0,
        height: 844.0,
        font: 16.0,
    };

    let mut apple_engine = CoreEngine::new(
        plan.clone(),
        1,
        HostInputs {
            viewport,
            platform: Box::new(FixedStyled),
            column: StyleColumn::Web,
        },
    )
    .expect("boot apple-default CoreEngine");
    let _ = apple_engine.open("/").expect("open apple-default");
    let apple_rev = apple_engine
        .take_revision()
        .expect("take apple-default revision")
        .expect("initial apple-default revision");
    let mut apple_snap = Snapshot::default();
    apple_snap.apply(&apple_rev).expect("apply apple revision");
    let apple_sources: Vec<String> = apple_rev
        .images
        .iter()
        .filter(|r| r.kind == 2)
        .filter_map(|r| {
            apple_snap
                .row::<ImageSource>(r.node)
                .map(|(_, s)| s.clone())
        })
        .collect();
    assert!(
        apple_sources.iter().any(|s| s == "dollarsign.circle.fill"),
        "Apple default publication must preserve SF Symbol name dollarsign.circle.fill, got {apple_sources:?}"
    );
    assert!(
        exact_android::symbols::encode_symbol("dollarsign.circle.fill").is_none(),
        "seeded collapsed SF name without portable_symbols must fail Android encoding"
    );

    let mut android_engine = CoreEngine::new(
        plan,
        2,
        HostInputs {
            viewport,
            platform: Box::new(FixedStyled),
            column: StyleColumn::Web,
        },
    )
    .expect("boot portable CoreEngine");
    android_engine.set_portable_symbols(true);
    let _ = android_engine.open("/").expect("open portable");
    let android_rev = android_engine
        .take_revision()
        .expect("take portable revision")
        .expect("initial portable revision");
    let mut android_snap = Snapshot::default();
    android_snap
        .apply(&android_rev)
        .expect("apply portable revision");
    let portable_sources: Vec<String> = android_rev
        .images
        .iter()
        .filter(|r| r.kind == 2)
        .filter_map(|r| {
            android_snap
                .row::<ImageSource>(r.node)
                .map(|(_, s)| s.clone())
        })
        .collect();
    let coin_token = portable_sources
        .iter()
        .find(|s| s.starts_with("icon|dollarsign.circle.fill|"))
        .expect("portable publication must preserve icon|dollarsign.circle.fill|... token");
    let encoded = exact_android::symbols::encode_symbol(coin_token)
        .expect("Android encoder must resolve portable icon token");
    assert!(encoded.starts_with("exact-vec:0,0,24,24,3:"));
}

#[test]
fn history_draws_from_a_literal_and_a_bound_source() {
    let plan = contract::compile(
        r#"component App:
  state icon = "symbol:history"
  view:
    column:
      image "symbol:history"
      image icon
"#,
    )
    .unwrap();
    for (portable, expected) in [(false, "clock.arrow.circlepath"), (true, "history")] {
        let host = HostInputs {
            viewport: Viewport {
                width: 390.,
                height: 844.,
                font: 16.,
            },
            platform: Box::new(FixedStyled),
            column: StyleColumn::Web,
        };
        let mut engine = CoreEngine::new(plan.clone(), 1, host).unwrap();
        engine.set_portable_symbols(portable);
        engine.open("/").unwrap();
        let revision = engine.take_revision().unwrap().unwrap();
        let mut scene = Snapshot::default();
        scene.apply(&revision).unwrap();
        assert_eq!(revision.images.len(), 2);
        for image in &revision.images {
            assert_eq!(image.kind, 2);
            let (_, name) = scene.row::<ImageSource>(image.node).unwrap();
            assert_eq!(name, expected);
            if portable {
                assert!(exact_android::symbols::encode_symbol(name).is_some());
            }
        }
    }
}

#[test]
fn common_roles_draw_material_symbols_on_android_only() {
    use exact_android::symbols::encode_symbol;
    use exact_schema::{symbol, symbol_path, symbol_path_in, SymbolSet};

    // The subpaths are a shape's separate parts and its holes.
    for (role, alias, subpaths) in [
        ("add", "plus", 1),
        ("camera", "photo-camera", 4),
        ("chooser", "unfold-more", 2),
        ("close", "xmark", 1),
        ("filter", "filter-list", 3),
        ("forward-chevron", "chevron-right", 1),
        ("heart", "favorite-border", 2),
        ("info", "info.circle", 4),
        ("info-fill", "info.circle.fill", 3),
        ("minus", "remove", 1),
        ("person", "person.crop.circle", 5),
        ("person-fill", "person.crop.circle.fill", 3),
        ("play", "play", 2),
        ("play-fill", "play-arrow", 1),
        ("search", "magnifyingglass", 2),
        ("settings", "gear", 3),
        ("share", "square.and.arrow.up", 4),
    ] {
        let vector = encode_symbol(role).unwrap();
        let path = vector
            .strip_prefix("exact-vec:0,0,24,24,3:")
            .unwrap_or_else(|| panic!("{role} is not a filled 24-unit shape: {vector}"));
        assert_eq!(path.matches("Z;").count(), subpaths, "{role}: {path}");
        for number in path.split([';', ',', 'M', 'L', 'C', 'Z']) {
            let inside = number.is_empty() || (0.0..=24.0).contains(&number.parse().unwrap());
            assert!(inside, "{role} leaves its box at {number}");
        }

        let apple = format!("sf/{}", symbol(role).unwrap().0);
        for name in [alias, &apple] {
            assert_eq!(encode_symbol(name).as_ref(), Some(&vector), "{name}");
        }
        let neutral = symbol_path(role).unwrap();
        assert_eq!(symbol_path_in(role, SymbolSet::Fluent), Some(neutral));
        assert_ne!(symbol_path_in(role, SymbolSet::Material), Some(neutral));
    }
    assert_eq!(
        encode_symbol("minus").as_deref(),
        Some("exact-vec:0,0,24,24,3:M5,13;L5,11;L19,11;L19,13;L5,13;Z;")
    );
}

/// The pixels whose middle an even-odd fill of `role` covers, as rows of `#` and `.`.
fn silhouette(role: &str, pixels: usize) -> Vec<String> {
    let vector = exact_android::symbols::encode_symbol(role).unwrap();
    let path = vector.strip_prefix("exact-vec:0,0,24,24,3:").unwrap();
    let mut edges = Vec::new();
    let (mut start, mut at) = ([0f32; 2], [0f32; 2]);
    for part in path.split(';').filter(|part| !part.is_empty()) {
        let n: Vec<f32> = part[1..]
            .split(',')
            .filter_map(|n| n.parse().ok())
            .collect();
        match &part[..1] {
            "M" => (start, at) = ([n[0], n[1]], [n[0], n[1]]),
            "C" => {
                let from = at;
                for step in 1..=16 {
                    let t = step as f32 / 16.;
                    let u = 1. - t;
                    let to = [0, 1].map(|i| {
                        u * u * u * from[i]
                            + 3. * u * t * (u * n[i] + t * n[i + 2])
                            + t * t * t * n[i + 4]
                    });
                    edges.push((at, to));
                    at = to;
                }
            }
            _ => {
                let to = if n.is_empty() { start } else { [n[0], n[1]] };
                edges.push((at, to));
                at = to;
            }
        }
    }
    let middle = |i: usize| (i as f32 + 0.5) * 24. / pixels as f32;
    let covered = |x: f32, y: f32| {
        let crossings = edges.iter().filter(|(a, b)| {
            (a[1] > y) != (b[1] > y) && x < a[0] + (y - a[1]) / (b[1] - a[1]) * (b[0] - a[0])
        });
        crossings.count() % 2 == 1
    };
    let row = |y| {
        (0..pixels)
            .map(|x| if covered(middle(x), y) { '#' } else { '.' })
            .collect()
    };
    (0..pixels).map(|y| row(middle(y))).collect()
}

#[test]
fn outlined_roles_have_materials_silhouettes() {
    let roles = ["info", "person", "play", "heart"];
    for (pixels, expected) in [(12, SMALL), (24, LARGE)] {
        let shapes = roles.map(|role| silhouette(role, pixels));
        let rows: Vec<String> = (0..pixels)
            .map(|y| shapes.each_ref().map(|shape| shape[y].as_str()).join(" "))
            .collect();
        assert_eq!(rows, expected, "{pixels} px:\n{}", rows.join("\n"));
    }
    // The heart keeps the filled shape that the other hosts draw.
    assert_eq!(
        exact_schema::symbol_path_in("heart-fill", exact_schema::SymbolSet::Material),
        exact_schema::symbol_path("heart-fill")
    );
}

#[rustfmt::skip]
const SMALL: &[&str] = &[
    "............ ............ ............ ............",
    "....####.... ....####.... ............ ...##..##...",
    "..##....##.. ..##....##.. ............ .##..##..##.",
    "..#......#.. ..#..##..#.. ....##...... .#........#.",
    ".#........#. .#..#..#..#. ....###..... .#........#.",
    ".#...#....#. .#..####..#. ....#..##... .#........#.",
    ".#...#....#. .#........#. ....#..##... ..#......#..",
    ".#...#....#. .#........#. ....###..... ...#....#...",
    "..#......#.. ..########.. ....##...... ....#..#....",
    "..##....##.. ..##....##.. ............ .....##.....",
    "....####.... ....####.... ............ ............",
    "............ ............ ............ ............",
];
#[rustfmt::skip]
const LARGE: &[&str] = &[
    "........................ ........................ ........................ ........................",
    "........................ ........................ ........................ ........................",
    ".........######......... .........######......... ........................ ........................",
    ".......##########....... .......##########....... ........................ ....#######..#######....",
    ".....####......####..... .....####......####..... ........................ ...##################...",
    "....###..........###.... ....###..........###.... ........#............... ...##.....####.....##...",
    "....##............##.... ....##....####....##.... ........##.............. ..##.......##.......##..",
    "...##......##......##... ...##....######....##... ........####............ ..##................##..",
    "...##......##......##... ...##....##..##....##... ........#####........... ..##................##..",
    "..##................##.. ..##....##...##.....##.. ........##.####......... ..##................##..",
    "..##................##.. ..##.....##..##.....##.. ........##...####....... ..###..............###..",
    "..##.......##.......##.. ..##.....######.....##.. ........##....####...... ...##..............##...",
    "..##.......##.......##.. ..##......####......##.. ........##....####...... ....##............##....",
    "..##.......##.......##.. ..##................##.. ........##...####....... ....###..........###....",
    "..##.......##.......##.. ..##................##.. ........##.####......... .....###........###.....",
    "...##......##......##... ...##....######....##... ........#####........... ......###......###......",
    "...##......##......##... ...##..##########..##... ........####............ .......###....###.......",
    "....##............##.... ....#####......#####.... ........##.............. ........###..###........",
    "....###..........###.... ....###..........###.... ........#............... .........######.........",
    ".....####......####..... .....####......####..... ........................ ..........####..........",
    ".......##########....... .......##########....... ........................ ...........##...........",
    ".........######......... .........######......... ........................ ........................",
    "........................ ........................ ........................ ........................",
    "........................ ........................ ........................ ........................",
];

#[test]
fn a_small_view_box_still_draws_a_triangle() {
    let file =
        Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/fixtures/fine-symbol/app.contract");
    let plan = contract::compile_path(&file).unwrap();
    let icon = exact_core_plan::icons::icon_of(&plan, &plan.icons[0]).unwrap();
    let payload = exact_android::symbols::encode_symbol(&icon.form()).unwrap();
    assert_eq!(
        payload,
        "exact-vec:0,0,0.0004,0.0004,1:M0.0002,0;L0.0004,0.0004;L0,0.0004;Z;"
    );
}

#[cfg(exact_dynamic_colours)]
#[test]
fn every_role_draws_at_its_font_size() {
    // The row stretches its items, which a symbol does not follow.
    let mut source = String::from("component App:\n  view:\n    row height=60:\n");
    for role in exact_schema::SYMBOL_ROLES {
        source += &format!("      image \"symbol:{role}\" font-size=20 testId=\"{role}\"\n");
    }
    let bytes = contract::compile(&source).unwrap().encode();
    let viewport = Viewport {
        width: 9000.0,
        height: 844.0,
        font: 16.0,
    };
    let insets = SafeAreaInsets::default();
    let mut session = Session::boot(&bytes, 1, viewport, insets, FixedMeasure).unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    for role in exact_schema::SYMBOL_ROLES {
        let image = scene.nodes.values().find(|n| n.test_id == *role).unwrap();
        assert_eq!(image.frame[2..], [20.0, 20.0], "{role}");
        let vector = image.image_url.strip_prefix("exact-vec:").expect(role);
        assert!(vector.contains(['L', 'C']), "{role}: {vector}");
    }
}
