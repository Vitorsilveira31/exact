//! Draws the canvas of `@exact/shader`: one WGSL fragment shader over the whole canvas
//! (LLP 1181). The build writes a [`Shader`] for each canvas of an app.
#![forbid(unsafe_code)]

use exact_gpu_surface::device::{BufferDesc, BufferUsage};
use exact_gpu_surface::{
    Arg, Args, BindGroup, Binding, BindingKind, BindingLayout, BindingResource, Blend, Buffer,
    Command, Cx, Gpu, Handle, Input, Next, Pipeline, Refusal, Stages, Surface, Topology, View,
};
use std::marker::PhantomData;
use std::time::Duration;

/// What the build knows of one canvas and its shader.
pub trait Shader {
    /// The arguments that the canvas passes.
    const ARGS: &'static [Arg];
    /// [`pipeline`] of the shader.
    const PIPELINES: &'static [Pipeline];
    /// The bytes of the uniform struct. 0 is a shader without one.
    const SIZE: usize;
    /// The members of the uniform struct: the name, the WGSL type and the offset.
    const MEMBERS: &'static [(&'static str, &'static str, usize)];
}

/// One triangle that covers the canvas.
#[doc(hidden)]
#[macro_export]
macro_rules! vertex {
    () => {
        "
@vertex fn exact_shader_vertex(@builtin(vertex_index) i:u32)->@builtin(position) vec4<f32>{return vec4<f32>(f32(i&1u)*4.0-1.0,f32(i&2u)*2.0-1.0,0.0,1.0);}
"
    };
}

/// Names the app's WGSL file by its path from the source file that calls this. The vertex entry
/// follows its text, so that a message about the shader has the line of the app's file.
#[cfg(not(exact_baked_shaders))]
#[macro_export]
macro_rules! wgsl {
    ($file:literal) => {
        ::exact_gpu_surface::Shader {
            file: $file,
            text: ::core::option::Option::Some(::core::concat!(
                ::core::include_str!($file),
                $crate::vertex!()
            )),
        }
    };
}
#[cfg(exact_baked_shaders)]
pub use exact_gpu_surface::wgsl;

/// The one pipeline of a shader. `uniforms` says whether it has a uniform struct.
pub const fn pipeline(
    wgsl: exact_gpu_surface::Shader,
    fragment: &'static str,
    uniforms: bool,
) -> Pipeline {
    const UNIFORMS: &[BindingLayout] = &[BindingLayout {
        binding: 0,
        visibility: Stages::Fragment,
        kind: BindingKind::Uniform,
    }];
    Pipeline {
        wgsl,
        vertex: "exact_shader_vertex",
        fragment,
        instance: &[],
        bindings: if uniforms { UNIFORMS } else { &[] },
        topology: Topology::TriangleList,
        blend: Blend::Replace,
    }
}

/// `time`, in seconds. It gains `rate` of them in each second that passes between two frames, so a
/// changed rate goes on from the value `time` has reached.
#[derive(Default)]
struct Timeline {
    time: f64,
    last: Option<Duration>,
}
impl Timeline {
    fn advance(&mut self, now: Duration, rate: f64) {
        if let Some(last) = self.last.replace(now) {
            self.time += now.saturating_sub(last).as_secs_f64() * rate;
        }
    }
}

/// The surface of one shader canvas. It publishes the `ShaderState` that `exactSurface` reads.
///
/// The host sends `hold` while the system removes animations, and `run` once it does not.
pub struct Canvas<S> {
    shader: PhantomData<S>,
    timeline: Timeline,
    held: bool,
    rate: f64,
    max_fps: f64,
    /// The next frame that `maxFps` allows.
    due: Duration,
    /// The uniform struct, which keeps the last good value of each argument.
    bytes: Vec<u8>,
    refused: Option<String>,
    uniforms: Option<(Handle<Buffer>, Handle<BindGroup>)>,
}

impl<S: Shader> Canvas<S> {
    fn moving(&self) -> bool {
        self.rate > 0.0 && !self.held && S::MEMBERS.iter().any(|(name, ..)| *name == "time")
    }
    fn fill(&mut self, name: &str, value: &[f32]) {
        if let Some((_, _, at)) = S::MEMBERS.iter().find(|(member, ..)| *member == name) {
            put(&mut self.bytes, *at, value.iter().map(|n| n.to_le_bytes()));
        }
    }
    fn take(&mut self, name: &str, args: &Args) -> Result<(), &'static str> {
        let number = args.number(name).ok();
        let hold = |holds: fn(f64) -> bool, expected| number.filter(|n| holds(*n)).ok_or(expected);
        match name {
            // The build reads `src` and `alphaMode`.
            "src" | "alphaMode" => return Ok(()),
            // The host sizes the canvas's buffer by it.
            "renderScale" => {
                hold(|n| n > 0.0 && n <= 1.0, "a number above 0 and at most 1")?;
                return Ok(());
            }
            "maxFps" => {
                let max = hold(
                    |n| n >= 0.0 && n.fract() == 0.0,
                    "a whole number of at least 0",
                )?;
                if max != std::mem::replace(&mut self.max_fps, max) {
                    self.due = Duration::ZERO;
                }
                return Ok(());
            }
            "playbackRate" => {
                self.rate = hold(|n| n >= 0.0 && n.is_finite(), "a number of at least 0")?;
                return Ok(());
            }
            _ => {}
        }
        let Some((_, kind, at)) = S::MEMBERS.iter().find(|(member, ..)| *member == name) else {
            return Ok(());
        };
        let finite = |n: &f64| (*n as f32).is_finite();
        let whole = |n: &f64| n.fract() == 0.0;
        match *kind {
            "f32" => {
                let n = number.filter(finite).ok_or("a finite number")?;
                put(&mut self.bytes, *at, [(n as f32).to_le_bytes()]);
            }
            "i32" => {
                let range = f64::from(i32::MIN)..=f64::from(i32::MAX);
                let n = number.filter(|n| whole(n) && range.contains(n));
                let n = n.ok_or("a whole number from -2147483648 to 2147483647")?;
                put(&mut self.bytes, *at, [(n as i32).to_le_bytes()]);
            }
            "u32" => {
                let n = number.filter(|n| whole(n) && (0.0..=f64::from(u32::MAX)).contains(n));
                let n = n.ok_or("a whole number from 0 to 4294967295")?;
                put(&mut self.bytes, *at, [(n as u32).to_le_bytes()]);
            }
            vector => {
                let (count, expected) = match vector {
                    "vec2f" => (2, "a list of 2 numbers"),
                    "vec3f" => (3, "a list of 3 numbers"),
                    _ => (4, "a list of 4 numbers"),
                };
                let list = args.list(name).ok().filter(|list| list.len() == count);
                let list = list.ok_or(expected)?;
                if !list.iter().all(finite) {
                    return Err("a finite number");
                }
                put(
                    &mut self.bytes,
                    *at,
                    list.iter().map(|n| (*n as f32).to_le_bytes()),
                );
            }
        }
        Ok(())
    }
}

fn put(bytes: &mut [u8], at: usize, value: impl IntoIterator<Item = [u8; 4]>) {
    for (place, four) in bytes[at..].chunks_exact_mut(4).zip(value) {
        place.copy_from_slice(&four);
    }
}

impl<S: Shader> Surface for Canvas<S> {
    const ARGS: &'static [Arg] = S::ARGS;
    const PIPELINES: &'static [Pipeline] = S::PIPELINES;

    fn new(_: &mut Cx) -> Result<Self, Refusal> {
        Ok(Self {
            shader: PhantomData,
            timeline: Timeline::default(),
            held: false,
            rate: 1.0,
            max_fps: 0.0,
            due: Duration::ZERO,
            bytes: vec![0; S::SIZE],
            refused: None,
            uniforms: None,
        })
    }

    fn device(&mut self, gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        self.due = Duration::ZERO;
        if S::SIZE == 0 {
            return Ok(());
        }
        let (layout, buffer, group) = (gpu.layout(0)?, gpu.handle(), gpu.handle());
        let size = S::SIZE as u64;
        let usage = BufferUsage::UNIFORM | BufferUsage::COPY_DST;
        let resource = BindingResource::Buffer(buffer, 0, size);
        let entry = Binding {
            binding: 0,
            resource,
        };
        gpu.frame().commands.extend([
            Command::CreateBuffer(buffer, BufferDesc { size, usage }),
            Command::CreateBindGroup(group, layout, vec![entry]),
        ]);
        self.uniforms = Some((buffer, group));
        Ok(())
    }

    fn args(&mut self, args: &Args, cx: &mut Cx) -> Result<(), Refusal> {
        let mut refused = String::new();
        for arg in S::ARGS {
            if let Err(expected) = self.take(arg.name, args) {
                refused = format!("{}: expected {expected}", arg.name);
            }
        }
        if self.refused.as_ref() != Some(&refused) {
            // An argument's name and these sentences hold nothing that JSON escapes.
            cx.publish(format!(r#"{{"ready":true,"error":"{refused}"}}"#))?;
            self.refused = Some(refused);
        }
        Ok(())
    }

    fn input(&mut self, input: Input<'_>, _: &mut Cx) {
        match input {
            Input::Message(text) => self.held = text == "hold",
            Input::Visibility(false) => self.timeline.last = None,
            _ => {}
        }
    }

    fn draw(&mut self, view: &View, gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        const SLACK: Duration = Duration::from_millis(1);
        let moving = self.moving();
        let now = view.time;
        if !moving {
            self.timeline.last = None;
        } else {
            // The limit is for a running animation. Any other picture is due at once.
            if self.max_fps > 0.0 {
                if now + SLACK < self.due {
                    return Ok(Next::At(self.due - SLACK));
                }
                let interval = Duration::from_secs_f64(1.0 / self.max_fps);
                let due = self.due + interval;
                self.due = if due < now { now + interval } else { due };
            }
            self.timeline.advance(now, self.rate);
        }
        self.fill("time", &[self.timeline.time as f32]);
        self.fill("resolution", &view.size.map(|n| n as f32));
        self.fill("devicePixelRatio", &[view.scale]);
        let group = self.uniforms.map(|(buffer, group)| {
            gpu.write(buffer, 0, &self.bytes)?;
            Ok::<_, Refusal>(group)
        });
        let group = group.transpose()?;
        gpu.pass([0.0; 4], |pass| {
            pass.pipeline(0);
            if let Some(group) = group {
                pass.bind(group);
            }
            pass.draw(3, 1);
        })?;
        Ok(match (moving, self.max_fps > 0.0) {
            (false, _) => Next::Rest,
            (true, false) => Next::Frame,
            (true, true) => Next::At(self.due.saturating_sub(SLACK)),
        })
    }
}
