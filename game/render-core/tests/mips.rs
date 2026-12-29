use exact_game_render_core::*;
use exact_gpu_device::{AddressMode, Capabilities, Command, Filter, Format};

struct Pool {
    pixels: [Vec<u8>; 2],
}
impl Producer for Pool {
    fn register(&mut self, r: &mut Registrar<'_>) {
        r.name("mip-pool");
        r.shader("@vertex fn v(@builtin(vertex_index) i:u32)->@builtin(position) vec4f{return vec4f(f32(i),0,0,1);}@fragment fn f()->@location(0) vec4f{return vec4f(1);}");
        r.pipeline(Pipeline::new(Role::Color, "v", &[]).fragment("f"));
        r.mip_array(0, "model-pool", [4, 4], 2, Format::Rgba8UnormSrgb, 3);
        r.sampler_address(1, Filter::Linear, AddressMode::Repeat, Filter::Linear);
    }
    fn sync(&mut self, _: &Changes<'_>, _: &mut Records<'_>) {}
    fn draw(&self, _: Role, _: &mut Pass<'_>) {}
    fn report(&self, _: &ViewMath, _: &mut Reported<'_>) {}
    fn layer(&mut self, _: u32, layer: u32) -> &mut [u8] {
        &mut self.pixels[layer as usize]
    }
}

#[test]
fn a_mip_write_and_rebuild_keep_the_level_layer_colour_space_and_sampler() {
    let mut renderer = Renderer::new(Capabilities::default(), 1, 1);
    renderer.add(Pool {
        pixels: [vec![0; 84], vec![0; 84]],
    });
    let colour = [32, 64, 128, 255].repeat(4);
    renderer.write_layer_mip("model-pool", 1, 1, [0, 0, 2, 2], &colour);
    let frame = renderer.upload();
    assert!(frame.commands.iter().any(|c| matches!(c, Command::CreateMipTexture(_, d, 3) if d.format == Format::Rgba8UnormSrgb && d.layers == 2)));
    assert!(frame.commands.iter().any(|c| matches!(c, Command::CreateSampler(_, d) if d.address == AddressMode::Repeat && d.mipmap == Filter::Linear)));
    assert!(has_colour(&frame, &colour));
    assert!(renderer.upload().commands.is_empty());
    renderer.rebuild(2);
    let replay = renderer.upload();
    assert!(has_colour(&replay, &colour));
    let written: u32 = replay
        .commands
        .iter()
        .filter_map(|c| match c {
            Command::WriteTexture(_, _, b, _, _) | Command::WriteTextureMip(_, _, b, _, _, _) => {
                Some(b.length)
            }
            _ => None,
        })
        .sum();
    assert_eq!(written, 168);
}

fn has_colour(frame: &exact_gpu_device::Frame, colour: &[u8]) -> bool {
    frame.commands.iter().any(|c| match c {
        Command::WriteTextureMip(_, r, b, _, 1, 1) if r.width == 2 && r.height == 2 => {
            &frame.bytes[b.offset as usize..(b.offset + b.length) as usize] == colour
        }
        _ => false,
    })
}

#[test]
fn sampler_anisotropic_emits_and_replays_anisotropy_and_panics_on_invalid() {
    struct AnisoProducer {
        filter: Filter,
        mipmap: Filter,
        anisotropy: u8,
        pixels: Vec<u8>,
    }
    impl Producer for AnisoProducer {
        fn register(&mut self, r: &mut Registrar<'_>) {
            r.name("aniso-test");
            r.shader("@vertex fn v(@builtin(vertex_index) i:u32)->@builtin(position) vec4f{return vec4f(f32(i),0,0,1);}@fragment fn f()->@location(0) vec4f{return vec4f(1);}");
            r.pipeline(Pipeline::new(Role::Color, "v", &[]).fragment("f"));
            r.mip_array(2, "aniso-pool", [2, 2], 1, Format::Rgba8UnormSrgb, 1);
            r.sampler_anisotropic(
                1,
                self.filter,
                AddressMode::Repeat,
                self.mipmap,
                self.anisotropy,
            );
        }
        fn sync(&mut self, _: &Changes<'_>, _: &mut Records<'_>) {}
        fn draw(&self, _: Role, _: &mut Pass<'_>) {}
        fn report(&self, _: &ViewMath, _: &mut Reported<'_>) {}
        fn layer(&mut self, _: u32, _: u32) -> &mut [u8] {
            &mut self.pixels
        }
    }

    // anisotropy == 1 emits plain CreateSampler (even with Nearest).
    let mut r1 = Renderer::new(Capabilities::default(), 1, 1);
    r1.add(AnisoProducer {
        filter: Filter::Nearest,
        mipmap: Filter::Nearest,
        anisotropy: 1,
        pixels: vec![0; 16],
    });
    r1.write_layer_mip("aniso-pool", 0, 0, [0, 0, 2, 2], &[255; 16]);
    let f1 = r1.upload();
    assert!(f1
        .commands
        .iter()
        .any(|c| matches!(c, Command::CreateSampler(_, d) if d.address == AddressMode::Repeat)));
    assert!(!f1
        .commands
        .iter()
        .any(|c| matches!(c, Command::CreateAnisotropicSampler(..))));

    // anisotropy == 8 emits CreateAnisotropicSampler and survives rebuild().
    let mut r8 = Renderer::new(Capabilities::default(), 1, 1);
    r8.add(AnisoProducer {
        filter: Filter::Linear,
        mipmap: Filter::Linear,
        anisotropy: 8,
        pixels: vec![0; 16],
    });
    r8.write_layer_mip("aniso-pool", 0, 0, [0, 0, 2, 2], &[255; 16]);
    let f8 = r8.upload();
    assert!(f8.commands.iter().any(|c| matches!(
        c,
        Command::CreateAnisotropicSampler(_, d, 8) if d.address == AddressMode::Repeat
    )));
    r8.rebuild(2);
    let replay = r8.upload();
    assert!(replay.commands.iter().any(|c| matches!(
        c,
        Command::CreateAnisotropicSampler(_, d, 8) if d.address == AddressMode::Repeat
    )));

    // Seeded invalid registrations panic eagerly.
    for (filter, mipmap, aniso) in [
        (Filter::Linear, Filter::Linear, 0),
        (Filter::Linear, Filter::Linear, 17),
        (Filter::Nearest, Filter::Linear, 4),
        (Filter::Linear, Filter::Nearest, 4),
    ] {
        assert!(
            std::panic::catch_unwind(|| {
                let mut r = Renderer::new(Capabilities::default(), 1, 1);
                r.add(AnisoProducer {
                    filter,
                    mipmap,
                    anisotropy: aniso,
                    pixels: vec![0; 16],
                });
            })
            .is_err(),
            "expected panic for ({filter:?}, {mipmap:?}, {aniso})"
        );
    }
}

enum GroundImage {
    Mips(Vec<Vec<u8>>),
    Mask(Vec<u8>),
}

struct Scenery {
    size: [u32; 2],
    image: GroundImage,
    batch: Option<Batch>,
}

impl Producer for Scenery {
    fn register(&mut self, r: &mut Registrar<'_>) {
        r.name("yard scenery");
        r.look::<crate::common::yard::Ground>();
        let fragment = match &mut self.image {
            GroundImage::Mips(levels) => {
                r.mip_texture(1, self.size, std::mem::take(levels));
                r.sampler(2, Filter::Nearest);
                "colour"
            }
            GroundImage::Mask(pixels) => {
                r.r8_texture(1, self.size, std::mem::take(pixels));
                r.sampler(2, Filter::Linear);
                "mask"
            }
        };
        r.shader(
            r#"@group(1) @binding(1) var ground: texture_2d<f32>;
@group(1) @binding(2) var ground_sampler: sampler;
@vertex fn vertex(@location(0) corner: vec2f) -> @builtin(position) vec4f {
    return vec4f(corner, 0.5, 1.0);
}
@fragment fn colour(@builtin(position) p: vec4f) -> @location(0) vec4f {
    let near = textureSampleLevel(ground, ground_sampler, vec2f(0.5), floor(p.x));
    let far = textureSample(ground, ground_sampler, p.xy * vec2f(0.8, 0.25));
    return select(near, far, p.x >= 3.0);
}
@fragment fn mask(@builtin(position) p: vec4f) -> @location(0) vec4f {
    // Three texel centres and the midpoint between the first two.
    let uv = vec2f(select(p.x, 1.0, p.x > 3.0), p.y) / vec2f(3.0, 2.0);
    return textureSample(ground, ground_sampler, uv);
}"#,
        );
        let layout = [VertexFormat::Float32x2];
        let quad = r.geometry(&layout, crate::common::quad(1.0), None);
        let pipeline = Pipeline::new(Role::Color, "vertex", &layout).fragment(fragment);
        self.batch = Some(Batch::new(r.pipeline(pipeline), quad));
    }
    fn sync(&mut self, changes: &Changes<'_>, out: &mut Records<'_>) {
        for (owner, ground) in changes.of::<crate::common::yard::Ground>() {
            if ground.is_some() {
                out.set(owner, 0, Draw::new(0));
            } else {
                out.remove(owner, 0);
            }
        }
    }
    fn draw(&self, _: Role, pass: &mut Pass<'_>) {
        pass.draw(self.batch.clone().unwrap());
    }
    fn report(&self, _: &ViewMath, _: &mut Reported<'_>) {}
}

fn scenery(size: [u32; 2], image: GroundImage) -> Renderer {
    let mut renderer = Renderer::new(Capabilities::default(), 1, 1);
    renderer.add(Scenery {
        size,
        image,
        batch: None,
    });
    renderer
}

#[test]
fn drift_atlas_still_uses_one_plain_texture_write() {
    use crate::common::{advance, renderer, stage, target, view};
    let (mut renderer, mut sim, mut view) = (renderer(None), stage(0), view(4, 2));
    advance(&mut renderer, &mut sim, &mut [&mut view], 1);
    let frame = renderer.frame(&sim, &view, 1.0, target(0, 1));
    let mut writes = 0;
    for command in &frame.commands {
        match command {
            Command::CreateMipTexture(..) | Command::WriteTextureMip(..) => {
                panic!("unexpected mip")
            }
            Command::WriteTexture(_, rect, bytes, pitch, 0) => {
                assert_eq!(*pitch, rect.width * 4);
                assert_eq!(bytes.length, rect.height * pitch);
                writes += 1;
            }
            _ => {}
        }
    }
    assert_eq!(writes, 1);
}

#[test]
fn seeded_bad_scenery_mips_fail_at_registration() {
    for (size, lengths) in [
        ([0, 1], vec![4]),
        ([1, 0], vec![4]),
        ([1, 1], vec![]),
        ([1, 1], vec![4, 4]),
        ([3, 5], vec![60, 8, 4, 4]),
        ([3, 5], vec![60, 7, 5]),
        ([3, 5], vec![60, 8, 3]),
        ([3, 5], vec![60, 8, 5]),
        ([524289, 1], vec![524289 * 4]),
        ([1 << 30, 1], vec![0]),
        ([65536, 65536], vec![0]),
        ([u32::MAX; 2], vec![4]),
    ] {
        let error = std::panic::catch_unwind(|| {
            scenery(
                size,
                GroundImage::Mips(lengths.iter().map(|&n| vec![0; n]).collect()),
            );
        })
        .expect_err("invalid mip chain was accepted");
        assert!(
            error
                .downcast_ref::<String>()
                .is_some_and(|s| s.contains("mip")),
            "{size:?} {lengths:?}"
        );
    }
}

const MASK: [u8; 6] = [0, 40, 80, 120, 160, 200];

#[test]
fn r8_upload_keeps_tight_rows_once_per_generation() {
    use crate::common::{advance, stage, target, view};
    let mut renderer = scenery([3, 2], GroundImage::Mask(MASK.to_vec()));
    let (mut sim, mut view) = (stage(0), view(4, 2));
    advance(&mut renderer, &mut sim, &mut [&mut view], 1);
    for generation in [1, 2] {
        if generation == 2 {
            renderer.rebuild(generation);
        }
        let frame = renderer.frame(&sim, &view, 1.0, target(0, generation));
        let mut writes = 0;
        for command in &frame.commands {
            if let Command::WriteTexture(texture, rect, bytes, pitch, layer) = command {
                assert!(frame.commands.iter().any(|c| matches!(
                    c, Command::CreateTexture(t, desc) if t == texture
                        && desc.format == Format::R8Unorm && desc.layers == 0
                )));
                assert_eq!((rect.width, rect.height, *pitch, *layer), (3, 2, 3, 0));
                assert_eq!(exact_gpu_device::arena(&frame, *bytes).unwrap(), MASK);
                writes += 1;
            }
        }
        assert_eq!(writes, 1);
        let next = renderer.frame(&sim, &view, 1.0, target(0, generation));
        assert!(!next
            .commands
            .iter()
            .any(|c| matches!(c, Command::WriteTexture(..))));
    }
}

#[test]
fn seeded_bad_r8_images_fail_at_registration() {
    for (size, length) in [
        ([0, 1], 0),
        ([1, 0], 0),
        ([3, 2], 5),
        ([3, 2], 7),
        ([3, 2], 24),
        ([(2 << 20) + 1, 1], (2 << 20) + 1),
        ([65536, 65536], 0),
    ] {
        let error = std::panic::catch_unwind(|| {
            scenery(size, GroundImage::Mask(vec![0; length]));
        })
        .expect_err("invalid R8 texture was accepted");
        assert!(
            error
                .downcast_ref::<String>()
                .is_some_and(|s| s.contains("R8") && s.contains("binding 1")),
            "{size:?} {length}"
        );
    }
}

#[cfg(not(target_arch = "wasm32"))]
#[test]
fn yard_ground_samples_authored_levels_at_distance_and_after_rebuild() {
    let (base, middle, far) = ([120, 90, 60, 255], [41, 99, 53, 255], [66, 77, 88, 255]);
    let renderer = scenery(
        [5, 3],
        GroundImage::Mips(vec![base.repeat(15), middle.repeat(2), far.to_vec()]),
    );
    check_ground(renderer, &[base, middle, far, far].repeat(2));
}

#[cfg(not(target_arch = "wasm32"))]
#[test]
fn yard_ground_filters_r8_before_and_after_rebuild() {
    let renderer = scenery([3, 2], GroundImage::Mask(MASK.to_vec()));
    check_ground(
        renderer,
        &[0, 40, 80, 20, 120, 160, 200, 140].map(|r| [r, 0, 0, 255]),
    );
}

#[cfg(not(target_arch = "wasm32"))]
fn check_ground(mut renderer: Renderer, expected: &[[u8; 4]]) {
    use crate::common::{advance, device, make_target, view, yard};
    use exact_game_core::math::Pose;
    use exact_gpu_device::{Handle, PresentTarget};

    let Some(mut gpu) = device::open("yard ground") else {
        return;
    };
    let (mut sim, mut view) = (yard::yard(), view(4, 2));
    yard::prop(&mut sim, 0, [255; 4], Pose::IDENTITY);
    advance(&mut renderer, &mut sim, &mut [&mut view], 1);
    for generation in [1, 2] {
        if generation == 2 {
            gpu.simulate_loss();
            gpu.recover().unwrap();
            renderer.rebuild(generation);
        }
        let texture = Handle::new(0, generation);
        let target = PresentTarget::SharedTexture(texture);
        let mut frame = renderer.frame(&sim, &view, 1.0, target.clone());
        let mut output = make_target(0, generation, [4, 2]);
        let Command::CreateTexture(_, desc) = &mut output.commands[0] else {
            unreachable!()
        };
        desc.usage = desc.usage | exact_gpu_device::TextureUsage::TEXTURE_BINDING;
        frame.commands.splice(..0, output.commands);
        frame
            .commands
            .push(Command::ReadTexture { texture, into: 1 });
        let pixels = device::submit(&mut gpu, &frame).unwrap().unwrap();
        assert_eq!(device::pixels(&pixels), expected);
        let next = renderer.frame(&sim, &view, 1.0, target);
        assert!(!next.commands.iter().any(|c| matches!(
            c,
            Command::CreateMipTexture(..)
                | Command::WriteTexture(..)
                | Command::WriteTextureMip(..)
        )));
    }
}

#[test]
fn narrow_partial_chains_upload_each_row_once_and_leave_the_layer_queue_empty() {
    use crate::common::{advance, stage, target, view, written};
    for height in [1, 8, 64] {
        let mut levels = vec![vec![17; height * 4]];
        if height > 1 {
            levels.push(vec![23; height * 2]);
        }
        let mut renderer = scenery([1, height as u32], GroundImage::Mips(levels.clone()));
        let (mut sim, mut view) = (stage(0), view(4, 2));
        advance(&mut renderer, &mut sim, &mut [&mut view], 1);
        for generation in [1, 2] {
            if generation == 2 {
                renderer.rebuild(generation);
            }
            assert!(!renderer.writing());
            let before = renderer.counters().frame_bytes;
            let frame = renderer.frame(&sim, &view, 1.0, target(0, generation));
            let mut writes = Vec::new();
            for command in &frame.commands {
                let (rect, bytes, pitch, layer, mip) = match command {
                    Command::WriteTexture(_, r, b, p, l) => (r, b, p, l, 0),
                    Command::WriteTextureMip(_, r, b, p, l, m) => (r, b, p, l, *m),
                    _ => continue,
                };
                assert_eq!(
                    (rect.x, rect.y, rect.width, *pitch, *layer),
                    (0, 0, 1, 4, 0)
                );
                assert_eq!(mip as usize, writes.len());
                assert_eq!(rect.height as usize, height >> mip);
                writes.push(&frame.bytes[bytes.offset as usize..][..bytes.length as usize]);
            }
            assert_eq!(writes, levels);
            assert_eq!(
                renderer.counters().frame_bytes - before,
                written(&frame) + (levels.iter().map(Vec::len).sum::<usize>() as u64)
            );
            assert_eq!(
                frame.commands.iter().any(
                    |c| matches!(c, Command::CreateMipTexture(_, desc, 2) if desc.layers == 0)
                ),
                height > 1
            );
        }
    }
}

#[test]
fn plain_textures_do_not_displace_a_mip_chain_or_streamed_layers() {
    use crate::common::{advance, stage, target, view};
    use exact_gpu_device::{BindingResource, Stages};

    struct Mixed([u8; 4], [u8; 8]);
    impl Producer for Mixed {
        fn register(&mut self, r: &mut Registrar<'_>) {
            r.name("mixed textures");
            r.shader("@vertex fn vertex() -> @builtin(position) vec4f { return vec4f(0.0); }");
            r.pipeline(Pipeline::new(Role::DepthOnly, "vertex", &[]));
            r.texture(1, [1, 1], vec![11; 4]);
            r.mip_texture(2, [2, 1], vec![vec![22; 8], vec![33; 4]]);
            r.array(3, "tile", [1, 1], 1);
            r.texture(4, [1, 1], vec![44; 4]);
            r.array(5, "sign", [2, 1], 1);
            r.frame_buffer(6, 16, Stages::Vertex);
            r.frame_buffer(7, 32, Stages::Fragment);
            r.sampler(8, Filter::Nearest);
        }
        fn sync(&mut self, _: &Changes<'_>, _: &mut Records<'_>) {}
        fn draw(&self, _: Role, _: &mut Pass<'_>) {}
        fn report(&self, _: &ViewMath, _: &mut Reported<'_>) {}
        fn layer(&mut self, binding: u32, _: u32) -> &mut [u8] {
            match binding {
                3 => &mut self.0,
                5 => &mut self.1,
                _ => panic!("unexpected layer binding {binding}"),
            }
        }
    }

    let mut renderer = Renderer::new(Capabilities::default(), 1, 1);
    renderer.add(Mixed([0; 4], [0; 8]));
    let (mut sim, mut view) = (stage(0), view(4, 2));
    advance(&mut renderer, &mut sim, &mut [&mut view], 1);
    renderer.write_layer("sign", 0, [0, 0, 2, 1], &[66; 8]);
    renderer.write_layer("tile", 0, [0, 0, 1, 1], &[55; 4]);
    for generation in [1, 2] {
        if generation == 2 {
            renderer.rebuild(generation);
        }
        let frame = renderer.upload();
        let mut writes = Vec::new();
        for (index, command) in frame.commands.iter().enumerate() {
            let (texture, bytes, mip) = match command {
                Command::WriteTexture(t, _, b, _, 0) => (t, b, 0),
                Command::WriteTextureMip(t, _, b, _, 0, level) => (t, b, *level),
                _ => continue,
            };
            let data = &frame.bytes[bytes.offset as usize..][..bytes.length as usize];
            assert!(data.iter().all(|&value| value == data[0]));
            if matches!(data[0], 55 | 66) {
                assert!(frame.commands.iter().any(|c| matches!(
                    c, Command::CreateTexture(t, desc)
                        if t == texture && desc.layers == 1 && desc.size.width * 4 == bytes.length
                )));
            } else {
                assert!(
                    frame.commands[index + 1..].iter().any(|c| matches!(
                        c, Command::CreateTextureView(_, t) if t == texture
                    )),
                    "immutable mip {mip} must be uploaded before the view"
                );
            }
            writes.push((data[0], mip, bytes.length, texture.index));
        }
        writes.sort_unstable();
        let levels: Vec<_> = writes
            .iter()
            .map(|&(value, mip, len, _)| (value, mip, len))
            .collect();
        assert_eq!(
            levels,
            [
                (11, 0, 4),
                (22, 0, 8),
                (33, 1, 4),
                (44, 0, 4),
                (55, 0, 4),
                (66, 0, 8)
            ]
        );
        let ids: Vec<_> = writes.into_iter().map(|(_, _, _, id)| id).collect();
        assert_eq!(ids[1], ids[2]);
        assert_eq!(
            ids.into_iter()
                .collect::<std::collections::BTreeSet<_>>()
                .len(),
            5
        );
        let draw = renderer.frame(&sim, &view, 1.0, target(0, generation));
        let bindings = draw
            .commands
            .iter()
            .find_map(|c| match c {
                Command::CreateBindGroup(_, _, rows) if rows.iter().any(|r| r.binding == 8) => {
                    Some(rows)
                }
                _ => None,
            })
            .expect("mixed producer group");
        assert_eq!(
            bindings.iter().map(|r| r.binding).collect::<Vec<_>>(),
            [0, 6, 7, 1, 2, 4, 3, 5, 8]
        );
        assert!(matches!(
            bindings[1].resource,
            BindingResource::Buffer(_, 0, 16)
        ));
        assert!(matches!(
            bindings[2].resource,
            BindingResource::Buffer(_, 0, 32)
        ));
        assert!(!renderer.writing());
    }
}

#[test]
fn a_large_r8_mask_splits_at_whole_rows() {
    let mut renderer = scenery([1024, 2049], GroundImage::Mask(vec![17; 1024 * 2049]));
    for (y, height) in [(0, 2048), (2048, 1)] {
        assert!(renderer.uploading_images());
        let frame = renderer.upload();
        assert!(
            matches!(frame.commands.last(), Some(Command::WriteTexture(_, rect, _, 1024, 0))
            if rect.y == y && rect.height == height)
        );
        assert_eq!(frame.bytes.len(), 1024 * height as usize);
        assert!(frame.bytes.iter().all(|&b| b == 17));
    }
    assert!(!renderer.uploading_images());
}

#[test]
fn immutable_uploads_bound_the_whole_set_and_restart_after_loss() {
    const LIMIT: usize = 2 << 20;
    let mut renderer = scenery(
        [1024, 513],
        GroundImage::Mips(vec![vec![19; LIMIT + 4096], vec![27; 512 * 256 * 4]]),
    );
    for generation in 1..=3 {
        if generation != 1 {
            renderer.rebuild(generation);
        }
        let mut rows = [0; 2];
        let mut uploads = 0;
        #[cfg(not(target_arch = "wasm32"))]
        let mut arena = None;
        while renderer.writing() {
            let before = renderer.counters().frame_bytes;
            let frame = renderer.upload();
            assert_eq!(
                renderer.counters().frame_bytes - before,
                frame.bytes.len() as u64
            );
            uploads += 1;
            assert!(!frame
                .commands
                .iter()
                .any(|c| matches!(c, Command::CreateTextureView(..))));
            assert!(uploads <= 4 && frame.bytes.len() <= LIMIT);
            for command in &frame.commands {
                let (texture, rect, bytes, pitch, level) = match command {
                    Command::WriteTexture(t, r, b, p, 0) => (t, r, b, p, 0),
                    Command::WriteTextureMip(t, r, b, p, 0, 1) => (t, r, b, p, 1),
                    _ => continue,
                };
                assert_eq!(texture.generation, generation);
                assert_eq!(
                    (rect.x, rect.y, rect.width, *pitch),
                    (0, rows[level], 1024 >> level, 4096 >> level)
                );
                rows[level] += rect.height;
                assert_eq!(bytes.length, rect.height * pitch);
                let data = &frame.bytes[bytes.offset as usize..][..bytes.length as usize];
                assert!(data.iter().all(|&b| b == [19, 27][level]));
            }
            #[cfg(not(target_arch = "wasm32"))]
            {
                assert_eq!(frame.bytes.capacity(), LIMIT);
                assert_eq!(
                    *arena.get_or_insert(frame.bytes.as_ptr()),
                    frame.bytes.as_ptr()
                );
                renderer.reuse(frame);
            }
            if generation == 1 && rows[0] > 0 {
                break;
            }
        }
        if generation == 1 {
            assert!(rows[0] > 0 && rows[0] < 513);
        } else {
            assert_eq!(rows, [513, 256]);
            assert!(renderer.upload().commands.is_empty());
        }
    }
}

struct Atlas(fn(&mut Registrar<'_>));

impl Producer for Atlas {
    fn register(&mut self, r: &mut Registrar<'_>) {
        r.name("atlas");
        (self.0)(r);
        r.shader("@vertex fn v()->@builtin(position) vec4f{return vec4f(0);}");
        r.pipeline(Pipeline::new(Role::DepthOnly, "v", &[]));
    }
    fn sync(&mut self, _: &Changes<'_>, _: &mut Records<'_>) {}
    fn draw(&self, _: Role, _: &mut Pass<'_>) {}
    fn report(&self, _: &ViewMath, _: &mut Reported<'_>) {}
}

fn atlas(register: fn(&mut Registrar<'_>)) -> Renderer {
    let mut renderer = Renderer::new(Capabilities::default(), 1, 1);
    renderer.add(Atlas(register));
    renderer
}

#[test]
fn seeded_invalid_immutable_sources_fail_at_registration() {
    const WIDE: u32 = (2 << 20) / 4 + 1;
    let invalid: [fn(&mut Registrar<'_>); 7] = [
        |r| r.texture(1, [0, 1], vec![]),
        |r| r.texture(1, [1, 1], &[0; 3]),
        |r| r.texture(1, [1, 1], vec![0; 5]),
        |r| r.texture(1, [WIDE, 1], vec![0; WIDE as usize * 4]),
        |r| r.texture_rows(1, [1, 0], |_, _| {}),
        |r| r.texture_rows(1, [WIDE, 1], |_, _| {}),
        |r| r.texture_rows(1, [32768; 2], |_, _| {}),
    ];
    for (index, register) in invalid.into_iter().enumerate() {
        let error = std::panic::catch_unwind(|| {
            atlas(register);
        })
        .expect_err("invalid immutable source was accepted");
        let message = error.downcast_ref::<String>().unwrap();
        assert!(
            message.contains("2 MiB") && message.contains("RGBA8"),
            "{index}: {message}"
        );
        assert!(!message.contains("mip"), "{index}: {message}");
    }
}

#[test]
#[should_panic(expected = "Renderer::upload")]
fn seeded_draw_after_only_the_first_upload_is_refused() {
    use crate::common::{advance, stage, target, view};
    let (mut sim, mut view) = (stage(0), view(4, 2));
    let mut renderer = atlas(|r| r.texture_rows(1, [1024, 513], |_, row| row.fill(1)));
    advance(&mut renderer, &mut sim, &mut [&mut view], 1);
    renderer.upload();
    renderer.frame(&sim, &view, 1.0, target(0, 1));
}

#[test]
fn one_more_pixel_moves_the_whole_set_to_uploads() {
    let exact = atlas(|r| r.texture_rows(1, [524288, 1], |_, _| {}));
    assert!(!exact.uploading_images());
    let mut renderer = atlas(|r| {
        r.texture_rows(1, [1024, 512], |y, row| row.fill(y as u8));
        r.texture(2, [1, 1], &[1, 2, 3, 4]);
    });
    assert!(renderer.uploading_images());
    let first = renderer.upload();
    assert_eq!(first.bytes.len(), 2 << 20);
    assert_eq!(&first.bytes[first.bytes.len() - 4..], &[255; 4]);
    assert!(renderer.uploading_images());
    assert_eq!(renderer.upload().bytes, [1, 2, 3, 4]);
    assert!(!renderer.uploading_images());
}
