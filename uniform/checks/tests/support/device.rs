//! One GPU of this machine, and a page drawn on it into bytes.
use exact_gpu_device::*;
use exact_uniform::{PAGE_WGSL, Page, Picture, Renderer, Shows, Tiles, vertex_layout};

#[path = "../../../../gpu/measurements/readback.rs"]
mod readback;

#[cfg(target_os = "macos")]
pub fn open() -> (exact_gpu_metal::MetalDevice, ShaderKey) {
    let target = exact_gpu_metal::target();
    let math = exact_gpu_manifest::MetalMathMode::Safe;
    let shader = exact_gpu_bake::bake_metal(PAGE_WGSL, &[vertex_layout()], target, math).unwrap();
    let mut device = exact_gpu_metal::MetalDevice::new(Capabilities::default()).unwrap();
    let key = shader.reflection.key;
    device.register_shaders(vec![shader]).unwrap();
    (device, key)
}

#[cfg(target_os = "linux")]
fn open() -> (exact_gpu_vulkan::VulkanDevice, ShaderKey) {
    let validator = std::env::var_os("EXACT_SPIRV_VAL").unwrap_or_else(|| "spirv-val".into());
    let validator = exact_gpu_bake::SpirvValidator::open(validator).unwrap();
    let shader = exact_gpu_bake::bake_vulkan(PAGE_WGSL, &[&[vertex_layout()]], &validator).unwrap();
    let key = shader.reflection.key;
    let bundle = exact_gpu_manifest::encode_vulkan_manifest(&[shader]).unwrap();
    // The executor admits only the bundle whose digest it was built with.
    let digest = exact_gpu_manifest::sha256(&bundle)
        .map(|b| format!("{b:02x}"))
        .concat();
    assert_eq!(
        include_str!("../vulkan.sha256").trim(),
        digest,
        "the shader changed; fix: write the digest on the right to uniform/checks/tests/vulkan.sha256"
    );
    let mut device = exact_gpu_vulkan::VulkanDevice::for_readback(Capabilities::default()).unwrap();
    eprintln!("drawing on {}", device.name());
    device.register_manifest(&bundle).unwrap();
    (device, key)
}

#[cfg(target_os = "macos")]
type Gpu = exact_gpu_metal::MetalDevice;
#[cfg(target_os = "linux")]
type Gpu = exact_gpu_vulkan::VulkanDevice;

pub struct Screen {
    device: Gpu,
    renderer: Renderer,
    /// Numbers textures and submissions, which are never used twice.
    next: u32,
}

impl Screen {
    pub fn open() -> Self {
        let (device, key) = open();
        Self {
            device,
            renderer: Renderer::new(key, Format::Rgba8Unorm, 1),
            // Above the handles that the renderer takes.
            next: 4096,
        }
    }

    /// The page's pixels over a background, as rows of red, green, blue and alpha, with each
    /// scroller's content moved by what `scrolled` gives.
    pub fn draw(
        &mut self,
        [width, height]: [u32; 2],
        background: [u8; 3],
        page: &Page,
        pictures: &[Picture],
        scrolled: impl Fn(u32) -> [i32; 2],
    ) -> Vec<u8> {
        let (texture, view) = (Handle::new(self.next, 1), Handle::new(self.next, 1));
        let size = Size { width, height };
        let mut frame = Frame {
            bytes: vec![],
            commands: vec![
                Command::CreateTexture(
                    texture,
                    TextureDesc {
                        size,
                        format: Format::Rgba8Unorm,
                        usage: TextureUsage::RENDER_ATTACHMENT | TextureUsage::COPY_SRC,
                        samples: SampleCount::One,
                        layers: 0,
                    },
                ),
                Command::CreateTextureView(view, texture),
            ],
        };
        let mut submit = |frame: &Frame| {
            let id = SubmissionId(self.next.into());
            self.next += 1;
            readback::run(&mut self.device, id, frame)
        };
        submit(&frame);
        self.renderer.show(page).unwrap();
        for key in self.renderer.wanted(size, &scrolled) {
            self.renderer
                .give(key, key.resample(&pictures[key.picture as usize]));
        }
        frame = self.renderer.draw(view, size, background, scrolled);
        frame
            .commands
            .push(Command::ReadTexture { texture, into: 1 });
        submit(&frame)
    }
}

/// A page kept as tiles, and put together as a window system does it.
pub struct Window {
    device: Gpu,
    tiles: Tiles,
    next: u32,
    /// How many tiles were drawn.
    pub drawn: usize,
}

impl Window {
    pub fn open() -> Self {
        let (device, key) = open();
        Self {
            device,
            tiles: Tiles::new(Renderer::new(key, Format::Rgba8Unorm, 1)),
            next: 4096,
            drawn: 0,
        }
    }

    pub fn show(&mut self, page: &Page) {
        self.tiles.show(page).unwrap();
    }

    fn submit(&mut self, frame: &Frame) -> Vec<u8> {
        let id = SubmissionId(self.next.into());
        self.next += 1;
        readback::run(&mut self.device, id, frame)
    }

    /// What the window shows once every tile is drawn, as [`Screen::draw`] gives it.
    pub fn look(
        &mut self,
        [width, height]: [u32; 2],
        background: [u8; 3],
        pictures: &[Picture],
        scrolled: impl Fn(u32) -> [i32; 2],
    ) -> Vec<u8> {
        let size = Size { width, height };
        let layers = loop {
            let (next, mut made) = (&mut self.next, vec![]);
            let plan = self.tiles.plan(
                size,
                Some(background),
                &scrolled,
                &mut |[width, height]: [u32; 2]| {
                    *next += 1;
                    let desc = TextureDesc {
                        size: Size { width, height },
                        format: Format::Rgba8Unorm,
                        usage: TextureUsage::RENDER_ATTACHMENT | TextureUsage::COPY_SRC,
                        samples: SampleCount::One,
                        layers: 0,
                    };
                    made.push(Command::CreateTexture(Handle::new(*next, 1), desc));
                    let texture = Handle::new(*next, 1);
                    made.push(Command::CreateTextureView(Handle::new(*next, 1), texture));
                    Handle::new(*next, 1)
                },
            );
            if let Some((number, mut frame)) = plan.frame {
                self.drawn += made.len() / 2;
                frame.commands.splice(0..0, made);
                self.submit(&frame);
                self.tiles.done(number);
            }
            if !plan.busy && plan.wanted.is_empty() {
                break plan.layers;
            }
            for key in plan.wanted {
                self.tiles
                    .give(key, key.resample(&pictures[key.picture as usize]));
            }
        };
        let [red, green, blue] = background;
        let mut out = [red, green, blue, 255].repeat((width * height) as usize);
        for layer in layers {
            for tile in layer.tiles {
                let wide = (tile.edges[2] - tile.edges[0]) as usize;
                let pixels = match tile.shows {
                    Shows::Colour([red, green, blue]) => {
                        let tall = (tile.edges[3] - tile.edges[1]) as usize;
                        [red, green, blue, 255].repeat(wide * tall)
                    }
                    Shows::Drawn(view) => {
                        let texture = Handle::new(view.index, 1);
                        self.submit(&Frame {
                            bytes: vec![],
                            commands: vec![Command::ReadTexture { texture, into: 1 }],
                        })
                    }
                };
                for (at, pixel) in (0..).zip(pixels.chunks(4)) {
                    let x = tile.edges[0] + layer.offset[0] + at % wide as i32;
                    let y = tile.edges[1] + layer.offset[1] + at / wide as i32;
                    let [left, top, right, bottom] = layer.clip;
                    if (left..right).contains(&x) && (top..bottom).contains(&y) {
                        assert!(!tile.opaque || pixel[3] == 255);
                        let part = layer.round.map_or(1., |round| {
                            super::area::covered(&round, [0.; 2], x as u32, y as u32)
                        });
                        let part = (part * 255.).round() as u32;
                        let start = (y as usize * width as usize + x as usize) * 4;
                        let under = &mut out[start..start + 4];
                        let over: [u8; 4] = std::array::from_fn(|channel| {
                            ((u32::from(pixel[channel]) * part + 127) / 255) as u8
                        });
                        for (under, colour) in under.iter_mut().zip(over) {
                            let left = u32::from(*under) * u32::from(255 - over[3]);
                            *under = colour + ((left + 127) / 255) as u8;
                        }
                    }
                }
            }
        }
        out
    }
}
