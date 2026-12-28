//! A shader canvas on a clock that the test moves (LLP 1181).
use exact_gpu_shader::{Canvas, Shader, pipeline, wgsl};
use exact_gpu_surface::{Arg, Args, Command, Frame, Input, Pipeline, Stage};
use std::time::Duration;

struct Fog;
impl Shader for Fog {
    const ARGS: &'static [Arg] = &[
        Arg::string("src").loose(),
        Arg::number("playbackRate").loose(),
        Arg::number("maxFps").loose(),
        Arg::number("renderScale").loose(),
        Arg::number("level").loose(),
        Arg::number("count").loose(),
        Arg::list("tint").loose(),
    ];
    const PIPELINES: &'static [Pipeline] = &[pipeline(wgsl!("fog.wgsl"), "fog", true)];
    const SIZE: usize = 48;
    const MEMBERS: &'static [(&'static str, &'static str, usize)] = &[
        ("time", "f32", 0),
        ("level", "f32", 4),
        ("resolution", "vec2f", 8),
        ("tint", "vec3f", 16),
        ("count", "i32", 28),
        ("devicePixelRatio", "f32", 32),
    ];
}
/// A shader with no uniform struct.
struct Flat;
impl Shader for Flat {
    const ARGS: &'static [Arg] = &[Arg::string("src")];
    const PIPELINES: &'static [Pipeline] = &[pipeline(wgsl!("flat.wgsl"), "flat", false)];
    const SIZE: usize = 0;
    const MEMBERS: &'static [(&'static str, &'static str, usize)] = &[];
}

const SECOND: Duration = Duration::from_secs(1);

#[derive(Clone)]
struct Given {
    rate: f64,
    max_fps: f64,
    scale: f64,
    level: f64,
    count: f64,
    tint: Vec<f64>,
}
const fn given() -> Given {
    Given {
        rate: 1.0,
        max_fps: 0.0,
        scale: 1.0,
        level: 0.5,
        count: -3.0,
        tint: Vec::new(),
    }
}
fn args(given: Given) -> Args {
    let tint = match given.tint.as_slice() {
        [] => vec![0.1, 0.2, 0.3],
        _ => given.tint,
    };
    Args::default()
        .with_string("src", "assets/fog.wgsl")
        .with_number("playbackRate", given.rate)
        .with_number("maxFps", given.max_fps)
        .with_number("renderScale", given.scale)
        .with_number("level", given.level)
        .with_number("count", given.count)
        .with_list("tint", tint)
}
fn fog(first: Given) -> Stage<Canvas<Fog>> {
    let mut stage = Stage::new().unwrap();
    stage.args(&args(first)).unwrap();
    stage
}
/// The uniform bytes of each frame that drew.
fn uniforms(frames: &[Frame]) -> Vec<&[u8]> {
    let drew = frames.iter().map(|frame| {
        frame.commands.iter().find_map(|command| match command {
            Command::WriteBuffer { bytes, .. } => {
                Some(&frame.bytes[bytes.offset as usize..][..bytes.length as usize])
            }
            _ => None,
        })
    });
    drew.flatten().collect()
}
fn float(bytes: &[u8], at: usize) -> f32 {
    f32::from_le_bytes(bytes[at..at + 4].try_into().unwrap())
}
fn last(stage: &Stage<Canvas<Fog>>, at: usize) -> f32 {
    float(uniforms(stage.frames()).last().unwrap(), at)
}

#[test]
fn a_canvas_fills_the_uniform_struct_and_says_that_it_is_ready() {
    let mut stage = fog(given());
    stage.resize([320, 240], 1.5);
    stage.run(Duration::ZERO).unwrap();
    let frames = uniforms(stage.frames());
    let floats = [0, 4, 8, 12, 16, 20, 24, 32].map(|at| float(frames[0], at));
    assert_eq!(floats, [0.0, 0.5, 320.0, 240.0, 0.1, 0.2, 0.3, 1.5]);
    assert_eq!(frames[0][28..32], (-3i32).to_le_bytes());
    assert_eq!(
        stage.record().as_deref(),
        Some(r#"{"ready":true,"error":""}"#)
    );
}

#[test]
fn time_goes_on_from_its_value_when_the_rate_changes() {
    let mut stage = fog(given());
    stage.run(SECOND).unwrap();
    let before = last(&stage, 0);
    assert!((before - 1.0).abs() < 0.02, "{before}");
    stage
        .args(&args(Given {
            rate: 0.25,
            ..given()
        }))
        .unwrap();
    stage.run(SECOND).unwrap();
    let after = last(&stage, 0);
    assert!(
        (after - before - 0.25).abs() < 0.02,
        "{before} then {after}"
    );
    let frames = uniforms(stage.frames());
    let steps = frames.windows(2).map(|w| float(w[1], 0) - float(w[0], 0));
    assert!(steps.clone().all(|step| (0.0..0.02).contains(&step)));

    stage
        .args(&args(Given {
            rate: 0.0,
            ..given()
        }))
        .unwrap();
    stage.run(SECOND).unwrap();
    let held = last(&stage, 0);
    let drawn = stage.frames().len();
    stage.run(SECOND).unwrap();
    assert_eq!(stage.frames().len(), drawn);
    stage.args(&args(given())).unwrap();
    stage.run(Duration::ZERO).unwrap();
    assert_eq!(last(&stage, 0), held);
}

#[test]
fn a_hidden_canvas_and_removed_animations_hold_time_and_draw_no_frame() {
    let mut stage = fog(given());
    stage.run(SECOND).unwrap();
    for (stop, go) in [
        (Input::Visibility(false), Input::Visibility(true)),
        (Input::Message("hold"), Input::Message("run")),
    ] {
        let hides = matches!(stop, Input::Visibility(_));
        stage.input(stop);
        stage.run(Duration::from_millis(17)).unwrap();
        let (held, drawn) = (last(&stage, 0), stage.frames().len());
        stage.run(3 * SECOND).unwrap();
        assert_eq!(stage.frames().len(), drawn);
        if !hides {
            // The canvas still draws what the app changes.
            stage
                .args(&args(Given {
                    level: 0.75,
                    ..given()
                }))
                .unwrap();
            stage.run(SECOND).unwrap();
            assert_eq!(stage.frames().len(), drawn + 1);
            assert_eq!((last(&stage, 0), last(&stage, 4)), (held, 0.75));
        }
        stage.input(go);
        stage.run(SECOND).unwrap();
        let gained = last(&stage, 0) - held;
        assert!((0.9..1.05).contains(&gained), "{gained}");
    }
}

#[test]
fn a_shader_without_time_draws_once() {
    let mut stage = Stage::<Canvas<Flat>>::new().unwrap();
    let src = Args::default().with_string("src", "assets/flat.wgsl");
    stage.args(&src).unwrap();
    stage.run(SECOND).unwrap();
    assert_eq!(stage.frames().len(), 1);
    stage.lose();
    stage.run(SECOND).unwrap();
    assert_eq!(stage.frames().len(), 1);
}

#[test]
fn max_fps_limits_a_running_shader_and_no_other_picture() {
    let mut stage = fog(Given {
        max_fps: 30.0,
        ..given()
    });
    stage.run(SECOND).unwrap();
    let drawn = uniforms(stage.frames()).len();
    assert!((29..=31).contains(&drawn), "{drawn}");
    assert!((last(&stage, 0) - 1.0).abs() < 0.05);
    // A change while the shader runs waits for the next frame that the limit allows.
    for step in 0..60 {
        let level = f64::from(step) / 60.0;
        let changed = Given {
            max_fps: 30.0,
            level,
            ..given()
        };
        stage.args(&args(changed)).unwrap();
        stage.run(SECOND / 60).unwrap();
    }
    let more = uniforms(stage.frames()).len() - drawn;
    assert!((29..=31).contains(&more), "{more}");
    for level in [0.1, 0.2, 0.3] {
        let still = Given {
            rate: 0.0,
            max_fps: 1.0,
            level,
            ..given()
        };
        stage.args(&args(still)).unwrap();
        stage.run(Duration::from_millis(17)).unwrap();
        assert_eq!(last(&stage, 4), level as f32);
    }
}

#[test]
fn a_refused_argument_keeps_the_last_good_value_and_names_itself() {
    let mut stage = fog(given());
    stage.run(Duration::ZERO).unwrap();
    stage.record();
    let nan = f64::NAN;
    for (bad, why) in [
        (
            Given {
                scale: 0.0,
                ..given()
            },
            "renderScale: expected a number above 0 and at most 1",
        ),
        (
            Given {
                max_fps: 0.5,
                ..given()
            },
            "maxFps: expected a whole number of at least 0",
        ),
        (
            Given {
                rate: -1.0,
                ..given()
            },
            "playbackRate: expected a number of at least 0",
        ),
        (
            Given {
                level: 1e39,
                ..given()
            },
            "level: expected a finite number",
        ),
        (
            Given {
                count: 0.5,
                ..given()
            },
            "count: expected a whole number from -2147483648 to 2147483647",
        ),
        (
            Given {
                tint: vec![1.0],
                ..given()
            },
            "tint: expected a list of 3 numbers",
        ),
        (
            Given {
                tint: vec![1.0, nan, 1.0],
                ..given()
            },
            "tint: expected a finite number",
        ),
    ] {
        stage.args(&args(bad)).unwrap();
        stage.run(Duration::from_millis(17)).unwrap();
        let record = format!(r#"{{"ready":true,"error":"{why}"}}"#);
        assert_eq!(stage.record(), Some(record));
        assert_eq!((last(&stage, 4), last(&stage, 24)), (0.5, 0.3));
        assert_eq!(
            uniforms(stage.frames()).last().unwrap()[28..32],
            (-3i32).to_le_bytes()
        );
    }
    stage.args(&args(given())).unwrap();
    assert_eq!(
        stage.record().as_deref(),
        Some(r#"{"ready":true,"error":""}"#)
    );
}

#[test]
fn an_argument_of_another_type_is_named_and_the_others_arrive() {
    let wire = |level: (&str, &[u8])| {
        let one = 1.0f64.to_le_bytes();
        let tint = [0.1f64, 0.2, 0.3].map(f64::to_le_bytes).concat();
        let rows: [(&str, &str, &[u8]); 7] = [
            ("src", "string", b"assets/fog.wgsl"),
            ("playbackRate", "number", &one),
            ("maxFps", "number", &one),
            ("renderScale", "number", &one),
            ("level", level.0, level.1),
            ("count", "number", &one),
            ("tint", "list", &tint),
        ];
        let fields = rows
            .iter()
            .flat_map(|(name, kind, value)| [name.as_bytes(), kind.as_bytes(), value]);
        let bytes: Vec<u8> = fields
            .flat_map(|f| [&(f.len() as u32).to_le_bytes(), f].concat())
            .collect();
        Args::read("fog", Fog::ARGS, &bytes).unwrap()
    };
    let mut stage = Stage::<Canvas<Fog>>::new().unwrap();
    stage
        .args(&wire(("value that may be absent", &[])))
        .unwrap();
    stage.run(Duration::ZERO).unwrap();
    let why = r#"{"ready":true,"error":"level: expected a finite number"}"#;
    assert_eq!(stage.record().as_deref(), Some(why));
    assert_eq!((last(&stage, 4), last(&stage, 24)), (0.0, 0.3));
    stage
        .args(&wire(("number", &0.75f64.to_le_bytes())))
        .unwrap();
    stage.run(SECOND).unwrap();
    let good = r#"{"ready":true,"error":""}"#;
    assert_eq!(stage.record().as_deref(), Some(good));
    assert_eq!(last(&stage, 4), 0.75);
}

#[test]
fn a_new_device_gets_a_picture_before_the_limit_allows_the_next() {
    let mut stage = fog(Given {
        max_fps: 1.0,
        ..given()
    });
    stage.run(SECOND / 10).unwrap();
    assert_eq!(stage.frames().len(), 1);
    stage.lose();
    stage.run(SECOND / 10).unwrap();
    assert_eq!(uniforms(stage.frames()).len(), 1);
}
