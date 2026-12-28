#![cfg(target_os = "macos")]
//! Read the attachment's clear value in tile memory and use it to select
//! among five distinct texture views. Both axes have a partial final tile.
#[allow(dead_code)]
#[path = "../../wgpu/tests/fixtures/arrays.rs"]
mod arrays;
#[allow(dead_code)]
mod support;

use arrays::h;
use exact_gpu_device::{Command::*, *};
use exact_gpu_manifest::MetalMathMode;
use exact_gpu_metal::{MetalDevice, TileBuffer, TileProgram, TileSource};

use objc2_metal::{MTLArgumentBuffersTier, MTLCreateSystemDefaultDevice, MTLDevice, MTLGPUFamily};

const WIDTH: u32 = 19;
const HEIGHT: u32 = 17;
const CLEAR: [u8; 4] = [255, 255, 0, 255];
const COLORS: [[u8; 4]; 5] = [
    [255, 0, 0, 255],
    [0, 255, 0, 255],
    [0, 0, 255, 255],
    [255, 0, 255, 255],
    [0, 255, 255, 255],
];

const TILE: &str = r#"
#include <metal_stdlib>
using namespace metal;
struct Pixel { half4 color [[color(0)]]; };
struct Table { array<texture2d_array<float>, 5> views [[id(0)]]; };
kernel void select_view(imageblock<Pixel, imageblock_layout_implicit> pixels,
                        constant Table& table [[buffer(0)]],
                        constant uint4& shift [[buffer(1)]],
                        ushort2 local [[thread_position_in_threadgroup]]) {
    Pixel pixel = pixels.read(local);
    uint index = (uint(local.x) + uint(local.y) + uint(pixel.color.g) + shift.x) % 5u;
    pixel.color = half4(table.views[index].read(uint2(0), 0));
    pixels.write(pixel, local);
}
"#;

const FRAGMENT: &str = r#"
@group(0) @binding(6) var<uniform> shift: vec4u;
@group(0) @binding(2) var green: texture_2d_array<f32>;
@group(0) @binding(3) var blue: texture_2d_array<f32>;
@group(0) @binding(4) var magenta: texture_2d_array<f32>;
@group(0) @binding(5) var cyan: texture_2d_array<f32>;
@fragment fn f(@builtin(position) p: vec4f) -> @location(0) vec4f {
    let xy = vec2u(p.xy) % vec2u(16u);
    let uv = vec2f(0.5);
    switch (xy.x + xy.y + 1u + shift.x) % 5u {
        case 0u: { return textureSampleLevel(t, s, uv, 0, 0.0); }
        case 1u: { return textureSampleLevel(green, s, uv, 0, 0.0); }
        case 2u: { return textureSampleLevel(blue, s, uv, 0, 0.0); }
        case 3u: { return textureSampleLevel(magenta, s, uv, 0, 0.0); }
        default: { return textureSampleLevel(cyan, s, uv, 0, 0.0); }
    }
}
"#;

fn scene() -> Frame {
    let (vertex, _) = arrays::SHADER.split_once("@fragment").unwrap();
    let mut frame = arrays::frame(1, 0, &format!("{vertex}{FRAGMENT}"));
    let offset = frame.bytes.len() as u32;
    frame
        .bytes
        .extend([2u32, 0, 0, 0].into_iter().flat_map(u32::to_le_bytes));
    let mut inputs = vec![
        CreateBuffer(
            h(0),
            BufferDesc {
                size: 272,
                usage: BufferUsage::UNIFORM | BufferUsage::COPY_DST,
            },
        ),
        WriteBuffer {
            buffer: h(0),
            offset: 256,
            bytes: ByteRange { offset, length: 16 },
        },
    ];
    for binding in 2..=5 {
        let usage = TextureUsage::COPY_DST | TextureUsage::TEXTURE_BINDING;
        let offset = frame.bytes.len() as u32;
        frame.bytes.extend(COLORS[binding as usize - 1].repeat(16));
        inputs.extend([
            CreateTexture(h(binding), arrays::desc(1, usage)),
            CreateTextureView(h(binding), h(binding)),
            WriteTexture(
                h(binding),
                Rect {
                    x: 0,
                    y: 0,
                    width: 4,
                    height: 4,
                },
                ByteRange { offset, length: 64 },
                16,
                0,
            ),
        ]);
        for command in &mut frame.commands {
            match command {
                CreateBindGroupLayout(_, entries) => entries.push(BindingLayout {
                    binding,
                    kind: BindingKind::TextureArray,
                    visibility: Stages::Fragment,
                }),
                CreateBindGroup(_, _, entries) => entries.push(Binding {
                    binding,
                    resource: BindingResource::Texture(h(binding)),
                }),
                BeginRenderPass(pass) => pass.reads.push(h(binding)),
                _ => {}
            }
        }
    }
    for command in &mut frame.commands {
        match command {
            CreateBindGroupLayout(_, entries) => entries.push(BindingLayout {
                binding: 6,
                kind: BindingKind::Uniform,
                visibility: Stages::Fragment,
            }),
            CreateBindGroup(_, _, entries) => entries.push(Binding {
                binding: 6,
                resource: BindingResource::Buffer(h(0), 256, 16),
            }),
            CreateTexture(handle, desc) if handle.index == 1 => {
                desc.size = Size {
                    width: WIDTH,
                    height: HEIGHT,
                };
            }
            BeginRenderPass(pass) => {
                pass.colors[0].load =
                    ColorLoad::Clear(CLEAR.map(|v| Scalar::new(f32::from(v) / 255.)));
            }
            _ => {}
        }
    }
    frame.commands.splice(0..0, inputs);
    frame
}

#[test]
fn tile_imageblock_and_argument_table_match_portable_draw_and_respect_clipping() {
    let recording = support::bake(&[scene()]);
    let library = exact_gpu_bake::compile_metal_source(
        &[TILE.to_owned()],
        exact_gpu_metal::target(),
        MetalMathMode::DefaultFast,
    )
    .unwrap()
    .pop()
    .unwrap()
    .leak();
    const fn source(binding: u32) -> TileSource {
        TileSource { group: 0, binding }
    }
    const BUFFERS: &[TileBuffer] = &[
        TileBuffer::Textures(&[source(0), source(2), source(3), source(4), source(5)]),
        TileBuffer::Binding {
            source: source(6),
            minimum: 16,
        },
    ];
    let programs: &'static [TileProgram] = Box::leak(Box::new([TileProgram {
        vertex: "v",
        fragment: "f",
        library,
        kernel: "select_view",
        buffers: BUFFERS,
    }]));
    let gpu = MTLCreateSystemDefaultDevice().expect("Metal device");
    let available = gpu.supportsFamily(MTLGPUFamily::Apple4)
        && gpu.argumentBuffersSupport() == MTLArgumentBuffersTier::Tier2;
    let key = recording.metal_variants[0].key;
    let mut other = key;
    other.0[0] ^= 1;
    for (register, scope, clipped) in [
        (false, None, false),
        (true, None, false),
        (true, Some(key), false),
        (true, Some(other), false),
        (true, Some(key), true),
    ] {
        let mut device = MetalDevice::new(Capabilities::default()).unwrap();
        // SAFETY: the table holds exactly the five one-layer views declared
        // by the portable fragment shader. The only target is RGBA8.
        let installed = register
            && unsafe {
                match scope {
                    None => device.set_tile_programs(programs),
                    Some(k) => device.set_tile_programs_for_shader(k, programs),
                }
            };
        assert_eq!(installed, register && available);
        let enabled = installed && scope != Some(other);
        device
            .register_shaders(recording.metal_variants.clone())
            .unwrap();
        let mut frame = recording.frames[0].clone();
        #[cfg(debug_assertions)]
        if enabled && !clipped {
            let (index, desc) = frame
                .commands
                .iter()
                .enumerate()
                .find_map(|(i, command)| match command {
                    CreateRenderPipeline(_, desc) => Some((i, desc.clone())),
                    _ => None,
                })
                .unwrap();
            frame
                .commands
                .insert(index + 1, CreateRenderPipeline(h(1), desc));
            device.reset_counters();
        }
        if clipped {
            let at = frame
                .commands
                .iter()
                .position(|c| matches!(c, Draw(..)))
                .unwrap();
            frame.commands.insert(
                at,
                SetScissor(Rect {
                    x: 0,
                    y: 0,
                    width: 5,
                    height: HEIGHT,
                }),
            );
        }
        let pixels = support::replay(&mut device, &[frame])
            .into_iter()
            .find_map(|reply| match reply.body {
                ReplyBody::Readback { id: 1, bytes, .. } => Some(bytes),
                _ => None,
            })
            .unwrap();
        #[cfg(debug_assertions)]
        assert_eq!(
            device.counters().tile_dispatches,
            u64::from(enabled && !clipped)
        );
        #[cfg(debug_assertions)]
        if enabled && !clipped {
            assert_eq!(device.counters().libraries_loaded, 1);
        }
        assert_eq!(pixels.len(), (WIDTH * HEIGHT * 4) as usize);
        for (i, pixel) in pixels.as_chunks::<4>().0.iter().enumerate() {
            let x = i as u32 % WIDTH;
            let y = i as u32 / WIDTH;
            let expected = if clipped && x >= 5 {
                CLEAR
            } else {
                COLORS[((x % 16 + y % 16 + 3) % 5) as usize]
            };
            assert_eq!(
                *pixel, expected,
                "pixel {x},{y} tile={enabled} clipped={clipped}"
            );
        }
    }
}
