//! Draws tiles in the colours of a display, once, so that the window system does not convert them each
//! time that it shows them (LLP 1172.023.007 D11).
use exact_gpu_device::*;
use objc2_core_foundation::{CFEqual, CFRetained, CGPoint, CGRect, CGSize};
use objc2_core_graphics::*;

pub const DISPLAY_WGSL: &str = include_str!("display.wgsl");

/// How many values of each channel the shader's table has. What it gives for a value between two is
/// less than a third of a level from the display's own.
const SIDE: usize = 33;
/// The table's rows are half floats of red, green, blue and alpha.
const ROW: usize = SIDE * SIDE * 8;

/// What converts tiles. Its handles are `first`, but for the textures', whose numbers the host gives.
pub struct Display {
    first: u32,
    space: CFRetained<CGColorSpace>,
    /// [`DISPLAY_WGSL`] baked for the device, if tiles are to be converted from sRGB, and the texture
    /// that has the table by then.
    shader: Option<ShaderKey>,
    table: Option<u32>,
    /// What tiles of a size are drawn into before they are converted.
    draft: Option<(u32, [u32; 2])>,
    /// How often [`Self::rest`] was called since a tile was last drawn into it.
    unused: u8,
    made: bool,
}

/// After how many calls the draft is let go of.
const LINGERS: u8 = 4;

pub fn srgb() -> CFRetained<CGColorSpace> {
    CGColorSpace::with_name(Some(unsafe { kCGColorSpaceSRGB })).expect("sRGB")
}

impl Display {
    /// One that leaves tiles in sRGB.
    pub fn new(first: u32) -> Self {
        Self {
            first,
            space: srgb(),
            shader: None,
            table: None,
            draft: None,
            unused: 0,
            made: false,
        }
    }

    /// The colours that tiles have from the next frame on, and whether they are the window's, which
    /// Core Animation takes them to have when nothing says otherwise.
    pub fn space(&self) -> (CFRetained<CGColorSpace>, bool) {
        (self.space.clone(), self.shader.is_some())
    }

    /// Changes them. `shader` names [`DISPLAY_WGSL`] baked for the device. Gives what ends the
    /// textures for the last ones, or none if they are the same.
    pub fn set(&mut self, space: &CGColorSpace, shader: ShaderKey) -> Option<Vec<Command>> {
        if std::ptr::eq(&*self.space, space) || CFEqual(Some(&self.space), Some(space)) {
            return None;
        }
        // SAFETY: the reference is to an object that lives, which this retains.
        self.space = unsafe { CFRetained::retain(space.into()) };
        let converts = !CFEqual(Some(&srgb()), Some(space)) && table(space).is_some();
        self.shader = converts.then_some(shader);
        if !converts {
            self.space = srgb();
        }
        let mut commands = self.let_go();
        commands.extend(self.table.take().into_iter().flat_map(end));
        Some(commands)
    }

    /// An sRGB colour as a tile that is converted has it.
    pub fn colour(&self, colour: [u8; 3]) -> CFRetained<CGColor> {
        let parts = colour.map(|part| f64::from(part) / 255.);
        if self.shader.is_none() {
            return CGColor::new_srgb(parts[0], parts[1], parts[2], 1.);
        }
        let last = (SIDE - 1) as f64;
        let at = parts.map(|part| (part * last).floor().min(last - 1.));
        let mut sum = [0., 0., 0., 1.];
        for corner in 0..8 {
            let far = [0, 1, 2].map(|i| f64::from(corner >> i & 1));
            let weights = [0, 1, 2].map(|i| 1. - (parts[i] * last - at[i] - far[i]).abs());
            let point = [0, 1, 2].map(|i| (at[i] + far[i]) / last);
            let point = CGColor::new_srgb(point[0], point[1], point[2], 1.);
            // SAFETY: there are no options.
            let point = unsafe {
                CGColor::new_copy_by_matching_to_color_space(
                    Some(&self.space),
                    CGColorRenderingIntent::RenderingIntentDefault,
                    Some(&point),
                    None,
                )
            };
            let point = point.expect("a colour of the display");
            // SAFETY: a colour of a space with three channels has three components and alpha.
            let point = unsafe { *CGColor::components(Some(&point)).cast::<[f64; 3]>() };
            for (sum, part) in sum.iter_mut().zip(point) {
                *sum += part * weights.iter().product::<f64>();
            }
        }
        // SAFETY: there are as many components as the space has channels, and alpha.
        unsafe { CGColor::new(Some(&self.space), sum.as_ptr()) }.expect("a colour of the display")
    }

    fn handle<K>(&self) -> Handle<K> {
        Handle::new(self.first, 1)
    }

    /// Makes the passes of a frame that draw a tile draw it converted. `size` gives the size of a
    /// tile's texture by its number, and `next` gives a number that no texture has had.
    pub fn convert(
        &mut self,
        frame: &mut Frame,
        size: impl Fn(u32) -> Option<[u32; 2]>,
        mut next: impl FnMut() -> u32,
    ) {
        let Some(shader) = self.shader else {
            return;
        };
        let mut to = None;
        for mut command in std::mem::take(&mut frame.commands) {
            if let Command::BeginRenderPass(pass) = &mut command
                && let [target] = &mut pass.colors[..]
                && let Some(size) = size(target.view.index)
            {
                let table = self.table(frame, &mut next);
                let draft = self.draft(frame, shader, table, size, &mut next);
                let tile = std::mem::replace(&mut target.view, Handle::new(draft, 1));
                to = Some((tile, draft, table));
            }
            let ends = command == Command::EndRenderPass;
            frame.commands.push(command);
            if ends && let Some((tile, draft, table)) = to.take() {
                let all = |end| Span { start: 0, end };
                frame.commands.extend([
                    Command::BeginRenderPass(PassDesc {
                        colors: vec![ColorAttachment {
                            view: tile,
                            resolve: None,
                            load: ColorLoad::Clear([Scalar::new(0.); 4]),
                            store: Store::Store,
                        }],
                        depth: None,
                        reads: vec![Handle::new(table, 1), Handle::new(draft, 1)],
                        pass: 0,
                    }),
                    Command::SetPipeline(self.handle()),
                    Command::SetBindGroup(0, Handle::new(draft, 1)),
                    Command::Draw(all(3), all(1)),
                    Command::EndRenderPass,
                ]);
            }
        }
    }

    /// Whether it has memory that it needs only to draw.
    pub fn waits(&self) -> bool {
        self.draft.is_some()
    }

    /// Lets go of that memory when no tile was drawn for some calls.
    pub fn rest(&mut self) -> Vec<Command> {
        self.unused += 1;
        match self.unused > LINGERS {
            true => self.let_go(),
            false => vec![],
        }
    }

    fn let_go(&mut self) -> Vec<Command> {
        let Some((index, _)) = self.draft.take() else {
            return vec![];
        };
        let group = Command::Destroy(Kind::BindGroup, Handle::new(index, 1));
        [group].into_iter().chain(end(index)).collect()
    }

    fn table(&mut self, frame: &mut Frame, next: &mut impl FnMut() -> u32) -> u32 {
        if let Some(index) = self.table {
            return index;
        }
        let index = next();
        let size = [SIDE * SIDE, SIDE].map(|side| side as u32);
        let usage = TextureUsage::COPY_DST | TextureUsage::TEXTURE_BINDING;
        frame
            .commands
            .extend(texture(index, size, Format::Rgba16Float, usage));
        let bytes = append(frame, &table(&self.space).expect("a table made before"));
        let all = Rect {
            x: 0,
            y: 0,
            width: size[0],
            height: size[1],
        };
        frame.commands.push(Command::WriteTexture(
            Handle::new(index, 1),
            all,
            bytes,
            ROW as u32,
            0,
        ));
        self.table = Some(index);
        index
    }

    fn draft(
        &mut self,
        frame: &mut Frame,
        shader: ShaderKey,
        table: u32,
        size: [u32; 2],
        next: &mut impl FnMut() -> u32,
    ) -> u32 {
        self.unused = 0;
        if let Some((index, _)) = self.draft.filter(|(_, held)| *held == size) {
            return index;
        }
        let ended = self.let_go();
        frame.commands.extend(ended);
        self.create(frame, shader);
        let index = next();
        let usage = TextureUsage::RENDER_ATTACHMENT | TextureUsage::TEXTURE_BINDING;
        frame
            .commands
            .extend(texture(index, size, Format::Bgra8Unorm, usage));
        let resources = [
            BindingResource::Texture(Handle::new(index, 1)),
            BindingResource::Texture(Handle::new(table, 1)),
            BindingResource::Sampler(self.handle()),
        ];
        let bindings = (0..).zip(resources);
        let bindings = bindings.map(|(binding, resource)| Binding { binding, resource });
        frame.commands.push(Command::CreateBindGroup(
            Handle::new(index, 1),
            self.handle(),
            bindings.collect(),
        ));
        self.draft = Some((index, size));
        index
    }

    fn create(&mut self, frame: &mut Frame, shader: ShaderKey) {
        if std::mem::replace(&mut self.made, true) {
            return;
        }
        let kinds = [
            BindingKind::Texture,
            BindingKind::Texture,
            BindingKind::Sampler,
        ];
        let layout = (0..).zip(kinds).map(|(binding, kind)| BindingLayout {
            binding,
            visibility: Stages::Fragment,
            kind,
        });
        frame.commands.extend([
            Command::CreateSampler(
                self.handle(),
                SamplerDesc {
                    address: AddressMode::ClampToEdge,
                    mag: Filter::Linear,
                    min: Filter::Linear,
                    mipmap: Filter::Nearest,
                    compare: None,
                },
            ),
            Command::CreateBakedShaderModule(self.handle(), shader, Capabilities::default()),
            Command::CreateBindGroupLayout(self.handle(), layout.collect()),
            Command::CreatePipelineLayout(self.handle(), vec![self.handle()]),
        ]);
        let [vertex_entry, fragment_entry] =
            ["vs_display", "fs_display"].map(|entry| append(frame, entry.as_bytes()));
        let pipeline = PipelineDesc {
            layout: self.handle(),
            shader: self.handle(),
            vertex_entry,
            fragment_entry: Some(fragment_entry),
            vertices: vec![],
            targets: vec![ColorTarget {
                format: Format::Bgra8Unorm,
                blend: None,
                write_mask: 15,
            }],
            depth: None,
            topology: Topology::TriangleList,
            strip_index: None,
            samples: SampleCount::One,
            cull: Cull::None,
            front: FrontFace::Ccw,
        };
        let made = Command::CreateRenderPipeline(self.handle(), pipeline);
        frame.commands.push(made);
    }
}

fn append(frame: &mut Frame, bytes: &[u8]) -> ByteRange {
    let offset = frame.bytes.len().next_multiple_of(8);
    frame.bytes.resize(offset, 0);
    frame.bytes.extend_from_slice(bytes);
    ByteRange {
        offset: offset as u32,
        length: bytes.len() as u32,
    }
}

fn texture(
    index: u32,
    [width, height]: [u32; 2],
    format: Format,
    usage: TextureUsage,
) -> [Command; 2] {
    let desc = TextureDesc {
        size: Size { width, height },
        format,
        usage,
        samples: SampleCount::One,
        layers: 0,
    };
    [
        Command::CreateTexture(Handle::new(index, 1), desc),
        Command::CreateTextureView(Handle::new(index, 1), Handle::new(index, 1)),
    ]
}

/// Ends a texture and its view.
pub fn end(index: u32) -> [Command; 2] {
    [
        Command::Destroy(Kind::TextureView, Handle::new(index, 1)),
        Command::Destroy(Kind::Texture, Handle::new(index, 1)),
    ]
}

/// What the shader's table has for a space, or none if Core Graphics does not draw in it.
fn table(space: &CGColorSpace) -> Option<Vec<u8>> {
    let context = |pixels: &mut Vec<u8>, space| {
        let info = CGImageAlphaInfo::PremultipliedLast.0
            | CGImageComponentInfo::Float.0
            | CGImageByteOrderInfo::Order16Little.0;
        // SAFETY: the context has rows of this length in `pixels`, which the callers keep as long.
        unsafe {
            CGBitmapContextCreate(
                pixels.as_mut_ptr().cast(),
                SIDE * SIDE,
                SIDE,
                16,
                ROW,
                Some(space),
                info,
            )
        }
    };
    let points = (0..SIDE)
        .flat_map(|green| (0..SIDE * SIDE).map(move |at| [at % SIDE, green, at / SIDE, SIDE - 1]));
    let halves = points.flatten().map(half);
    let mut from: Vec<u8> = halves.flat_map(u16::to_le_bytes).collect();
    let (mut to, srgb) = (vec![0; from.len()], srgb());
    let image = CGBitmapContextCreateImage(context(&mut from, &srgb).as_deref())?;
    let context = context(&mut to, space)?;
    CGContext::set_blend_mode(Some(&context), CGBlendMode::Copy);
    CGContext::set_interpolation_quality(Some(&context), CGInterpolationQuality::None);
    let size = CGSize::new((SIDE * SIDE) as f64, SIDE as f64);
    CGContext::draw_image(
        Some(&context),
        CGRect::new(CGPoint::ZERO, size),
        Some(&image),
    );
    drop(context);
    Some(to)
}

/// A part of `SIDE - 1` as a half float, which has it exactly.
fn half(part: usize) -> u16 {
    if part == 0 {
        return 0;
    }
    let power = part.ilog2();
    let below = (part << (10 - power)) as u16 & 0x3ff;
    let one = (SIDE - 1).ilog2();
    ((15 + power - one) as u16) << 10 | below
}
