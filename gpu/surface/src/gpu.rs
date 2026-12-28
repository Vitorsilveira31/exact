use crate::{Pipeline, Refusal, Rows};
use exact_gpu_device::*;
use std::collections::BTreeMap;

/// What outlives a frame in one device generation.
#[derive(Default)]
pub(crate) struct State {
    generation: u32,
    format: Option<Format>,
    keys: Vec<ShaderKey>,
    issued: u32,
    pipelines: Vec<Handle<RenderPipeline>>,
    /// None for a pipeline that binds nothing.
    layouts: Vec<Option<Handle<BindGroupLayout>>>,
    pub(crate) target: Option<Target>,
    views: BTreeMap<Handle<TextureView>, Handle<Texture>>,
    groups: BTreeMap<Handle<BindGroup>, Vec<Handle<Texture>>>,
}
#[derive(Clone, Copy)]
pub(crate) struct Target {
    pub(crate) texture: Handle<Texture>,
    pub(crate) size: [u32; 2],
    view: Handle<TextureView>,
}

impl State {
    pub(crate) fn new(generation: u32, format: Format, keys: Vec<ShaderKey>) -> Self {
        Self {
            generation,
            format: Some(format),
            keys,
            ..Self::default()
        }
    }
    fn handle<K>(&mut self) -> Handle<K> {
        let index = self.issued;
        self.issued += 1;
        Handle::new(index, self.generation)
    }
    /// Learns which textures each bind group reads, for the passes that use it.
    fn read(&mut self, commands: &[Command]) -> Result<(), Refusal> {
        for command in commands {
            match command {
                Command::CreateTextureView(view, texture)
                | Command::CreateTextureViewMip {
                    handle: view,
                    texture,
                    ..
                } => {
                    self.views.insert(*view, *texture);
                }
                Command::CreateBindGroup(group, _, entries) => {
                    let textures = entries.iter().filter_map(|entry| match &entry.resource {
                        BindingResource::Texture(view) => self.views.get(view).copied(),
                        _ => None,
                    });
                    self.groups.insert(*group, textures.collect());
                }
                Command::Destroy(Kind::TextureView, h) => {
                    self.views.remove(&Handle::new(h.index, h.generation));
                }
                Command::Destroy(Kind::BindGroup, h) => {
                    self.groups.remove(&Handle::new(h.index, h.generation));
                }
                Command::CreateShaderModule(..) => return Err(undeclared()),
                #[cfg(not(target_arch = "wasm32"))]
                Command::CreateBakedShaderModule(..) => return Err(undeclared()),
                _ => {}
            }
        }
        Ok(())
    }
}
fn undeclared() -> Refusal {
    "Declare this shader in PIPELINES. Native release builds hold no WGSL.".into()
}

fn append(frame: &mut Frame, bytes: &[u8]) -> Result<ByteRange, Refusal> {
    let end = u32::try_from(frame.bytes.len() + bytes.len());
    end.map_err(|_| "Write less than 4 GiB in one frame.")?;
    let offset = frame.bytes.len() as u32;
    frame.bytes.extend_from_slice(bytes);
    Ok(ByteRange {
        offset,
        length: bytes.len() as u32,
    })
}

/// A buffer that [`Gpu::vertex_buffer`] made. It is dead after a device loss.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct VertexBuffer {
    pub handle: Handle<Buffer>,
    pub size: u64,
}
impl From<VertexBuffer> for Handle<Buffer> {
    fn from(buffer: VertexBuffer) -> Self {
        buffer.handle
    }
}

/// One frame's commands. It holds the declared pipelines and the canvas's picture.
pub struct Gpu<'a> {
    state: &'a mut State,
    frame: &'a mut Frame,
    pipelines: &'static [Pipeline],
    /// None in [`Surface::device`](crate::Surface::device), which has no picture.
    size: Option<[u32; 2]>,
    read: usize,
    pub(crate) drawn: bool,
    pub(crate) described: Option<Rows>,
}
impl<'a> Gpu<'a> {
    pub(crate) fn new(
        state: &'a mut State,
        frame: &'a mut Frame,
        pipelines: &'static [Pipeline],
        size: Option<[u32; 2]>,
    ) -> Self {
        let read = frame.commands.len();
        Self {
            state,
            frame,
            pipelines,
            size,
            read,
            drawn: false,
            described: None,
        }
    }
    /// Makes the declared pipelines, before the surface's own resources.
    pub(crate) fn declare(&mut self) -> Result<(), Refusal> {
        for (index, pipeline) in self.pipelines.iter().enumerate() {
            let shader = self.handle();
            let requires = Capabilities::default();
            let module = match (self.state.keys.get(index), pipeline.wgsl.text) {
                #[cfg(not(target_arch = "wasm32"))]
                (Some(key), _) => Command::CreateBakedShaderModule(shader, *key, requires),
                (_, Some(text)) => Command::CreateShaderModule(
                    shader,
                    append(self.frame, text.as_bytes())?,
                    requires,
                ),
                _ => return Err(format!("{} has no baked shader.", pipeline.wgsl.file).into()),
            };
            let bindings = pipeline.bindings;
            let group = (!bindings.is_empty()).then(|| self.handle());
            let layout = self.handle();
            let handle = self.handle();
            let desc = PipelineDesc {
                layout,
                shader,
                vertex_entry: append(self.frame, pipeline.vertex.as_bytes())?,
                fragment_entry: Some(append(self.frame, pipeline.fragment.as_bytes())?),
                vertices: pipeline.vertices(),
                targets: vec![ColorTarget {
                    format: self.format(),
                    blend: pipeline.blend.state(),
                    write_mask: 15,
                }],
                depth: None,
                topology: pipeline.topology,
                strip_index: None,
                samples: SampleCount::One,
                cull: Cull::None,
                front: FrontFace::Ccw,
            };
            let group_layout =
                group.map(|group| Command::CreateBindGroupLayout(group, bindings.to_vec()));
            self.frame.commands.push(module);
            self.frame.commands.extend(group_layout);
            self.frame.commands.extend([
                Command::CreatePipelineLayout(layout, group.into_iter().collect()),
                Command::CreateRenderPipeline(handle, desc),
            ]);
            self.state.pipelines.push(handle);
            self.state.layouts.push(group);
        }
        self.read = self.frame.commands.len();
        Ok(())
    }
    /// The pixel format of the canvas.
    pub fn format(&self) -> Format {
        self.state.format.expect("a frame follows its device")
    }
    /// A new handle for a command that creates a resource.
    pub fn handle<K>(&mut self) -> Handle<K> {
        self.state.handle()
    }
    /// The raw commands of this frame, for what the other methods do not cover. Make handles
    /// with [`Self::handle`], and end every pass that you begin.
    pub fn frame(&mut self) -> &mut Frame {
        self.frame
    }
    /// The layout of a pipeline's [`bindings`](Pipeline::bindings), which a bind group needs.
    pub fn layout(&self, pipeline: usize) -> Result<Handle<BindGroupLayout>, Refusal> {
        let layout = self.state.layouts.get(pipeline).copied();
        let layout = layout.ok_or_else(|| absent(pipeline))?;
        layout.ok_or_else(|| format!("PIPELINES[{pipeline}] declares no bindings.").into())
    }
    /// A buffer of `size` bytes for the instances that a pipeline reads.
    pub fn vertex_buffer(&mut self, size: u64) -> Result<VertexBuffer, Refusal> {
        let handle = self.handle();
        let usage = BufferUsage::VERTEX | BufferUsage::COPY_DST;
        let desc = BufferDesc { size, usage };
        self.frame
            .commands
            .push(Command::CreateBuffer(handle, desc));
        Ok(VertexBuffer { handle, size })
    }
    /// Uploads these bytes and no others. `offset` and the length are multiples of 4.
    pub fn write(
        &mut self,
        buffer: impl Into<Handle<Buffer>>,
        offset: u64,
        bytes: &[u8],
    ) -> Result<(), Refusal> {
        if bytes.is_empty() {
            return Ok(());
        }
        if !offset.is_multiple_of(4) || !bytes.len().is_multiple_of(4) {
            return Err(
                "Write whole groups of 4 bytes, at an offset that is a multiple of 4.".into(),
            );
        }
        let bytes = append(self.frame, bytes)?;
        self.frame.commands.push(Command::WriteBuffer {
            buffer: buffer.into(),
            offset,
            bytes,
        });
        Ok(())
    }
    /// Replaces the picture: fills it with `clear`, a premultiplied colour from 0 to 1, then
    /// draws what `draw` asks for.
    pub fn pass(
        &mut self,
        clear: [f32; 4],
        draw: impl FnOnce(&mut Pass<'_>),
    ) -> Result<(), Refusal> {
        let size = self
            .size
            .ok_or("Call pass in draw. device has no picture yet.")?;
        self.finish()?;
        let view = self.target(size);
        let begin = self.frame.commands.len();
        self.frame.commands.push(Command::BeginRenderPass(PassDesc {
            colors: vec![ColorAttachment {
                view,
                resolve: None,
                load: ColorLoad::Clear(clear.map(Scalar::new)),
                store: Store::Store,
            }],
            depth: None,
            reads: Vec::new(),
            pass: 0,
        }));
        let mut pass = Pass {
            state: self.state,
            commands: &mut self.frame.commands,
            reads: Vec::new(),
            refused: None,
        };
        draw(&mut pass);
        let Pass { reads, refused, .. } = pass;
        if let Some(why) = refused {
            return Err(why);
        }
        if let Command::BeginRenderPass(desc) = &mut self.frame.commands[begin] {
            desc.reads = reads;
        }
        self.frame.commands.push(Command::EndRenderPass);
        self.drawn = true;
        Ok(())
    }
    /// Says which rows of text the picture shows, for a screen reader to read one by one. Give the
    /// text only while [`View::read`](crate::View::read) is true. A grid of `exact-gpu-cells` does this
    /// during upload.
    pub fn describe(&mut self, rows: Rows) {
        self.described = Some(rows);
    }
    /// Reads the raw commands added since the last pass.
    pub(crate) fn finish(&mut self) -> Result<(), Refusal> {
        self.state.read(&self.frame.commands[self.read..])?;
        self.read = self.frame.commands.len();
        Ok(())
    }
    fn target(&mut self, size: [u32; 2]) -> Handle<TextureView> {
        if let Some(target) = self.state.target {
            if target.size == size {
                return target.view;
            }
            let (view, texture) = (target.view, target.texture);
            self.frame.commands.extend([
                Command::Destroy(Kind::TextureView, Handle::new(view.index, view.generation)),
                Command::Destroy(
                    Kind::Texture,
                    Handle::new(texture.index, texture.generation),
                ),
            ]);
        }
        let (texture, view) = (self.handle(), self.handle());
        let desc = TextureDesc {
            size: Size {
                width: size[0],
                height: size[1],
            },
            format: self.format(),
            usage: TextureUsage::RENDER_ATTACHMENT | TextureUsage::COPY_SRC,
            samples: SampleCount::One,
            layers: 0,
        };
        self.frame.commands.extend([
            Command::CreateTexture(texture, desc),
            Command::CreateTextureView(view, texture),
        ]);
        self.state.target = Some(Target {
            texture,
            size,
            view,
        });
        view
    }
}
fn absent(pipeline: usize) -> Refusal {
    format!("PIPELINES has no entry {pipeline}.").into()
}

/// The draws of one [`Gpu::pass`].
pub struct Pass<'a> {
    state: &'a State,
    commands: &'a mut Vec<Command>,
    reads: Vec<Handle<Texture>>,
    refused: Option<Refusal>,
}
impl Pass<'_> {
    /// Uses `PIPELINES[index]` for the draws that follow.
    pub fn pipeline(&mut self, index: usize) {
        match self.state.pipelines.get(index) {
            Some(handle) => self.commands.push(Command::SetPipeline(*handle)),
            None => self.refused = Some(absent(index)),
        }
    }
    /// Reads instances from the start of `buffer`.
    pub fn vertices(&mut self, buffer: VertexBuffer) {
        self.commands
            .push(Command::SetVertexBuffer(0, buffer.handle, 0, buffer.size));
    }
    /// Binds `@group(0)`.
    pub fn bind(&mut self, group: Handle<BindGroup>) {
        for texture in self.state.groups.get(&group).into_iter().flatten() {
            if !self.reads.contains(texture) {
                self.reads.push(*texture);
            }
        }
        self.commands.push(Command::SetBindGroup(0, group));
    }
    /// Draws `instances` instances of `vertices` corners each.
    pub fn draw(&mut self, vertices: u32, instances: u32) {
        let span = |end| Span { start: 0, end };
        self.commands
            .push(Command::Draw(span(vertices), span(instances)));
    }
}
