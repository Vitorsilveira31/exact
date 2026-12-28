//! The rules of `Surface`, held on a clock that the test moves (LLP 1009).
use exact_gpu_surface::*;
use std::time::Duration;

const REST: Duration = Duration::from_secs(60);

struct Bar {
    waker: Waker,
    heard: Vec<String>,
    buffer: Option<VertexBuffer>,
    draws: usize,
    devices: usize,
    /// How many of the next draws wake themselves.
    wakes: usize,
    next: Next,
    time: Duration,
}
impl Surface for Bar {
    const PIPELINES: &'static [Pipeline] = &[Pipeline {
        wgsl: wgsl!("bar.wgsl"),
        vertex: "corner",
        fragment: "fill",
        instance: &[VertexFormat::Float32x4, VertexFormat::Unorm8x4],
        bindings: &[],
        topology: Topology::TriangleStrip,
        blend: Blend::Over,
    }];
    fn new(cx: &mut Cx) -> Result<Self, Refusal> {
        Ok(Self {
            waker: cx.waker(),
            heard: vec![],
            buffer: None,
            draws: 0,
            devices: 0,
            wakes: 0,
            next: Next::Rest,
            time: Duration::ZERO,
        })
    }
    fn device(&mut self, gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        self.devices += 1;
        self.buffer = Some(gpu.vertex_buffer(20)?);
        Ok(())
    }
    fn input(&mut self, input: Input<'_>, cx: &mut Cx) {
        match input {
            Input::Message("wake") => self.wakes = 1,
            Input::Message("later") => self.next = Next::At(REST + REST / 2),
            Input::Message(json) => cx.publish(json).unwrap(),
            _ => {}
        }
        self.heard.push(match input {
            Input::Pointer(p) => format!("{:?}", p.phase),
            Input::Key(k) => format!("{} {}", k.code, k.down),
            other => format!("{other:?}"),
        });
    }
    fn draw(&mut self, view: &View, gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        self.draws += 1;
        self.time = view.time;
        if self.wakes > 0 {
            self.wakes -= 1;
            self.waker.wake();
        }
        let buffer = self.buffer.ok_or("device runs before draw")?;
        gpu.write(buffer, 0, &[7; 20])?;
        gpu.pass([0.0; 4], |pass| {
            pass.pipeline(0);
            pass.vertices(buffer);
            pass.draw(4, 1);
        })?;
        Ok(std::mem::replace(&mut self.next, Next::Rest))
    }
}
fn rested() -> Stage<Bar> {
    let mut stage = Stage::new().unwrap();
    stage.run(REST).unwrap();
    stage
}

#[test]
fn a_surface_at_rest_draws_once_in_a_minute() {
    let stage = rested();
    assert_eq!((stage.surface().draws, stage.frames().len()), (1, 1));
}

#[test]
fn wakes_before_a_draw_ask_for_one() {
    let mut stage = rested();
    for wakes in [1, 100] {
        let before = stage.surface().draws;
        let waker = stage.surface().waker.clone();
        std::thread::spawn(move || (0..wakes).for_each(|_| waker.wake()))
            .join()
            .unwrap();
        stage.run(REST).unwrap();
        assert_eq!(stage.surface().draws, before + 1, "{wakes} wakes");
    }
}

#[test]
fn a_wake_during_a_draw_asks_for_one_more() {
    let mut stage = rested();
    stage.input(Input::Message("wake"));
    stage.run(REST).unwrap();
    assert_eq!(stage.surface().draws, 3);
}

#[test]
fn next_names_when_to_draw_again() {
    let mut stage = rested();
    stage.input(Input::Message("later"));
    stage.run(REST / 4).unwrap();
    assert_eq!(stage.surface().draws, 2);
    stage.run(REST).unwrap();
    assert_eq!(stage.surface().draws, 3);
    assert_eq!(stage.surface().time, REST + REST / 2);
}

#[test]
fn a_new_device_gets_the_same_commands() {
    let mut stage = rested();
    let text = |stage: &Stage<Bar>| format!("{:?}", stage.frames());
    let before = text(&stage);
    stage.lose();
    stage.run(REST).unwrap();
    assert_eq!((stage.surface().devices, stage.frames().len()), (2, 1));
    let after = text(&stage).replace("generation: 1", "generation: 0");
    assert_eq!(after, before);
}

#[test]
fn a_resize_draws_and_a_hidden_surface_does_not() {
    let mut stage = rested();
    stage.resize([64, 32], 1.0);
    stage.run(REST).unwrap();
    assert_eq!(stage.surface().draws, 2);
    stage.hide(true);
    stage.surface().waker.wake();
    stage.input(Input::Focus(false));
    stage.run(REST).unwrap();
    assert_eq!(stage.surface().draws, 2);
    stage.hide(false);
    stage.hide(false);
    assert_eq!(
        stage.surface().heard,
        ["Visibility(false)", "Focus(false)", "Visibility(true)"]
    );
    stage.run(REST).unwrap();
    assert_eq!(stage.surface().draws, 3);
}

#[test]
fn a_frame_uploads_the_bytes_written_and_no_others() {
    let mut stage = rested();
    stage.surface().waker.wake();
    stage.run(REST).unwrap();
    assert_eq!(stage.frames()[1].bytes, [7; 20]);
}

#[test]
fn losing_focus_ends_what_is_held() {
    let mut stage = rested();
    let pointer = |phase| Input::Pointer(Pointer::new(phase, [1.0; 2]));
    let key = |down| Input::Key(Key { code: "KeyA", down });
    for input in [
        pointer(Phase::Move),
        key(false),
        pointer(Phase::Down),
        key(true),
        Input::Focus(false),
        pointer(Phase::Down),
        pointer(Phase::Up),
    ] {
        stage.input(input);
    }
    let heard = stage.surface().heard.join(", ");
    assert_eq!(heard, "Down, KeyA true, Cancel, KeyA false, Focus(false)");
}

#[test]
fn the_app_reads_the_newest_object() {
    let mut stage = rested();
    stage.input(Input::Message("{\"a\":1}"));
    stage.input(Input::Message("{\"a\":2}"));
    assert_eq!(stage.record().as_deref(), Some("{\"a\":2}"));
    assert_eq!(stage.record(), None);
}

struct Raw;
impl Surface for Raw {
    const PIPELINES: &'static [Pipeline] = &[];
    fn new(_cx: &mut Cx) -> Result<Self, Refusal> {
        Ok(Self)
    }
    fn device(&mut self, gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        let handle = gpu.handle();
        let source = device::ByteRange {
            offset: 0,
            length: 0,
        };
        let module = Command::CreateShaderModule(handle, source, Default::default());
        gpu.frame().commands.push(module);
        Ok(())
    }
    fn draw(&mut self, _view: &View, _gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        Ok(Next::Rest)
    }
}

#[test]
fn a_shader_outside_pipelines_is_refused() {
    let why = Stage::<Raw>::new().unwrap().run(REST).unwrap_err();
    let expected = "Declare this shader in PIPELINES. Native release builds hold no WGSL.";
    assert_eq!(why.0, expected);
}

/// Keeps the glyphs that it takes at the start.
struct Word(Box<dyn Glyphs>, Option<Bitmap>);
impl Surface for Word {
    const PIPELINES: &'static [Pipeline] = &[];
    fn new(cx: &mut Cx) -> Result<Self, Refusal> {
        Ok(Self(cx.glyphs(), None))
    }
    fn device(&mut self, _gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        Ok(())
    }
    fn draw(&mut self, view: &View, _gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        let font = Font {
            family: "ui-monospace",
            weight: 400,
            italic: false,
            size: 10.0 * view.scale,
        };
        assert_eq!(self.0.metrics(&font).advance, 12.0);
        self.1 = self.0.rasterize("a", &font);
        Ok(Next::Rest)
    }
}
#[test]
fn a_stage_draws_a_cluster_as_a_box() {
    let mut stage = Stage::<Word>::new().unwrap();
    stage.run(Duration::ZERO).unwrap();
    let drawn = stage.surface().1.as_ref().unwrap();
    assert_eq!((drawn.size, drawn.top), ([12, 20], 20));
    assert_eq!(drawn.pixels, Pixels::Alpha(vec![255; 240]));
}
