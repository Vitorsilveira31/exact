//! The engine's own shaders compiled for OpenGL ES, and the animated vertex stage run by a
//! driver that has no storage buffer to offer it. Only Unix has the `dlopen` that finds the
//! driver.
#![cfg_attr(not(unix), allow(unused))]
use crate::animation_reference as reference;
use crate::animation_scene;
use exact_game_asset::animation::AnimatedModel;
use exact_game_core::{Settings, View, ViewId};
use exact_game_render_core::Renderer;
use exact_gpu_bake::{bake_platform, Gles};
use exact_gpu_device::{
    Binding, BindingResource, Command, Frame, IndexFormat, PipelineDesc, PresentTarget, Stages,
    VertexFormat,
};
use exact_gpu_manifest::gles::{Fact, GlesShader, Place, Slot};
use std::collections::BTreeMap;

#[cfg(unix)]
#[path = "gles/driver.rs"]
mod driver;

const PHASE: f32 = 0.5;

/// The arm with its two bones turning apart, so that each index gives its own pose.
fn arm() -> Vec<u8> {
    reference::changed(&animation_scene::record(), "weighted")
}

fn animated() -> Frame {
    let args = animation_scene::Args {
        count: 1,
        playing: 1,
        shadows: true,
    };
    let (sim, view, mut renderer, _) = animation_scene::setup(args, arm(), true);
    animation_scene::frame(&sim, &view, &mut renderer, PHASE, true)
}

/// A frame whose renderer draws a screen HUD.
fn hud() -> Frame {
    let mut renderer = Renderer::new(Default::default(), 1, 1);
    renderer.add(exact_game_2d::Sprites::screen_hud());
    renderer.add(exact_game_post::Post::builtins());
    let args = animation_scene::Args::default();
    let mut sim =
        exact_game_core::Sim::new::<animation_scene::Scene>(args, 1, Default::default()).unwrap();
    let size = exact_game_core::Size {
        width: 96.0,
        height: 64.0,
    };
    let mut view = View::new(ViewId(0), size, 1.0);
    renderer.advance(&mut sim, &mut [&mut view], 1, &Settings::default());
    let target = PresentTarget::SharedTexture(exact_gpu_device::Handle::new(0, 1));
    renderer.frame(&sim, &view, PHASE, target)
}

/// What a frame's commands leave on the device, by handle.
#[derive(Default)]
struct Replay {
    buffers: BTreeMap<u32, Vec<u8>>,
    modules: BTreeMap<u32, String>,
    groups: BTreeMap<u32, Vec<Binding>>,
    pipelines: BTreeMap<u32, (PipelineDesc, String, Option<String>)>,
    draws: Vec<Draw>,
}

#[derive(Clone, Default)]
struct Draw {
    pipeline: u32,
    groups: BTreeMap<u32, u32>,
    vertices: BTreeMap<u32, (u32, u64)>,
    indices: Vec<u32>,
    instance: u32,
}

impl Replay {
    fn of(frame: &Frame) -> Self {
        let bytes = |r: exact_gpu_device::ByteRange| {
            &frame.bytes[r.offset as usize..(r.offset + r.length) as usize]
        };
        let text = |r| std::str::from_utf8(bytes(r)).unwrap().to_owned();
        let mut out = Self::default();
        let mut now = Draw::default();
        let mut index = (0, IndexFormat::Uint16, 0);
        for command in &frame.commands {
            match command {
                Command::CreateBuffer(h, d) => {
                    out.buffers.insert(h.index, vec![0; d.size as usize]);
                }
                Command::WriteBuffer {
                    buffer,
                    offset,
                    bytes: range,
                } => {
                    let data = bytes(*range);
                    out.buffers.get_mut(&buffer.index).unwrap()[*offset as usize..][..data.len()]
                        .copy_from_slice(data);
                }
                Command::CreateShaderModule(h, source, _) => {
                    out.modules.insert(h.index, text(*source));
                }
                Command::CreateBindGroup(h, _, entries) => {
                    out.groups.insert(h.index, entries.clone());
                }
                Command::CreateRenderPipeline(h, d) => {
                    let names = (text(d.vertex_entry), d.fragment_entry.map(text));
                    out.pipelines.insert(h.index, (d.clone(), names.0, names.1));
                }
                Command::SetPipeline(h) => now.pipeline = h.index,
                Command::SetBindGroup(i, h) => drop(now.groups.insert(*i, h.index)),
                Command::SetVertexBuffer(slot, b, offset, _) => {
                    now.vertices.insert(*slot, (b.index, *offset));
                }
                Command::SetIndexBuffer(b, format, offset, _) => {
                    index = (b.index, *format, *offset as usize);
                }
                Command::DrawIndexed(range, base, instances) => {
                    let all = &out.buffers[&index.0][index.2..];
                    let at = |i: u32| match index.1 {
                        IndexFormat::Uint16 => {
                            let at = i as usize * 2;
                            u16::from_le_bytes([all[at], all[at + 1]]).into()
                        }
                        IndexFormat::Uint32 => word(all, i as usize),
                    };
                    now.indices = (range.start..range.end)
                        .map(|i| at(i).wrapping_add_signed(*base))
                        .collect();
                    now.instance = instances.start;
                    out.draws.push(now.clone());
                }
                _ => (),
            }
        }
        out
    }

    /// Every pipeline's stages as the bake writes them.
    fn programs(&self) -> BTreeMap<u32, (GlesShader, Option<GlesShader>)> {
        let program = |(desc, vertex, fragment): &(PipelineDesc, String, Option<String>)| {
            let wgsl = &self.modules[&desc.shader.index];
            let baked = bake_platform(wgsl, &[&desc.vertices], &Gles).unwrap();
            let stage = |stage, name: &str, layouts: &[_]| {
                let (_, artifact) = baked.artifact(stage, name.as_bytes(), layouts).unwrap();
                GlesShader::decode(stage, artifact).unwrap()
            };
            (
                stage(Stages::Vertex, vertex, &desc.vertices),
                fragment.as_ref().map(|f| stage(Stages::Fragment, f, &[])),
            )
        };
        self.pipelines
            .iter()
            .map(|(h, p)| (*h, program(p)))
            .collect()
    }

    /// The buffer range that a draw binds at a place.
    fn bound(&self, draw: &Draw, (group, binding): Place) -> &[u8] {
        let entries = &self.groups[&draw.groups[&group]];
        let entry = entries.iter().find(|b| b.binding == binding).unwrap();
        let BindingResource::Buffer(h, offset, size) = entry.resource else {
            panic!("group {group} binding {binding} is not a buffer")
        };
        &self.buffers[&h.index][offset as usize..(offset + size) as usize]
    }

    /// The draw that skins the model in the lit pass, and its pipeline.
    fn skinned(&self) -> (&Draw, &PipelineDesc) {
        let lit = |draw: &&Draw| {
            let (desc, vertex, fragment) = &self.pipelines[&draw.pipeline];
            let wgsl = &self.modules[&desc.shader.index];
            let body = wgsl.split_once(&format!("fn {vertex}(")).unwrap().1;
            let body = body.split_once("\n}").unwrap().0;
            fragment.is_some() && body.contains("animated_deform(")
        };
        let draw = self.draws.iter().find(lit).expect("a skinned draw");
        (draw, &self.pipelines[&draw.pipeline].0)
    }
}

fn word(bytes: &[u8], i: usize) -> u32 {
    u32::from_le_bytes(bytes[i * 4..i * 4 + 4].try_into().unwrap())
}

/// The animated scene's shaders, its shadow and post effects and the HUD's need no storage
/// buffer, and no more units than ES 3.1 promises.
#[test]
fn the_scene_and_the_hud_compile_for_es_without_storage_buffers() {
    for (name, frame) in [("scene", animated()), ("HUD", hud())] {
        let programs = Replay::of(&frame).programs();
        assert!(!programs.is_empty(), "{name}");
        for (vertex, fragment) in programs.values() {
            for stage in std::iter::once(vertex).chain(fragment) {
                assert!(!stage.glsl.contains("std430"), "{name}: {}", stage.glsl);
            }
        }
    }
}

#[cfg(unix)]
#[test]
#[ignore = "needs Mesa's EGL and OpenGL ES libraries"]
fn a_driver_links_the_scene_and_the_hud() {
    let gl = driver::Gl::open();
    for frame in [animated(), hud()] {
        for (vertex, fragment) in Replay::of(&frame).programs().values() {
            gl.link(vertex, fragment.as_ref(), None);
        }
    }
}

/// Runs the skinned draw's vertex stage and gives each vertex's world position. `change`
/// edits the text that the driver compiles.
#[cfg(unix)]
fn posed(change: impl Fn(&mut GlesShader)) -> Vec<(u32, [f32; 3])> {
    let replay = Replay::of(&animated());
    let (draw, desc) = replay.skinned();
    let mut vertex = replay.programs().remove(&draw.pipeline).unwrap().0;
    change(&mut vertex);
    let gl = driver::Gl::open();
    // `LitOut.world`, which the rasterizer would hand to the fragment stage.
    let program = gl.link(&vertex, None, Some("_vs2fs_location0"));
    for slot in &vertex.slots {
        match *slot {
            Slot::Uniform(unit, at) => gl.uniform_block(unit, replay.bound(draw, at)),
            Slot::Storage(unit, at) => gl.storage(unit, replay.bound(draw, at)),
            Slot::Facts(unit) => {
                let facts = vertex.facts.iter().flat_map(|fact| match *fact {
                    Fact::Bytes(at) => (replay.bound(draw, at).len() as u32).to_le_bytes(),
                    Fact::Levels(_) => panic!("a vertex stage samples no texture"),
                });
                let mut facts: Vec<_> = facts.collect();
                facts.resize(facts.len().next_multiple_of(16), 0);
                gl.uniform_block(unit, &facts);
            }
            Slot::Texture(..) => panic!("a vertex stage samples no texture"),
        }
    }
    let first = *draw.indices.iter().min().unwrap();
    let count = draw.indices.iter().max().unwrap() - first + 1;
    for (slot, layout) in desc.vertices.iter().enumerate() {
        let (buffer, offset) = draw.vertices[&(slot as u32)];
        gl.vertices(&replay.buffers[&buffer][offset as usize..]);
        for a in &layout.attributes {
            let (parts, whole) = match a.format {
                VertexFormat::Uint32 => (1, true),
                VertexFormat::Unorm8x4 => (0, false),
                floats => (floats as i32 + 1, false),
            };
            gl.attribute(a.location, parts, whole, layout.stride, a.offset);
        }
    }
    let positions = gl.capture(program, draw.instance, first, count);
    (first..).zip(positions).collect()
}

/// Each vertex's position by the weights and matrices that the CPU works out itself.
fn expected() -> Vec<[f32; 3]> {
    let model = reference::frozen(&arm(), PHASE, false);
    let geometry = reference::geometry(&model);
    let model = exact_game_asset::model::ModelRecord::read(&geometry).unwrap();
    let vertices = model.vertices().as_chunks::<36>().0.iter();
    vertices
        .map(|v| std::array::from_fn(|i| f32::from_bits(word(v, i))))
        .collect()
}

fn furthest(posed: &[(u32, [f32; 3])]) -> f32 {
    let expected = expected();
    let apart = posed.iter().flat_map(|(vertex, position)| {
        let wanted = expected[*vertex as usize];
        (0..3).map(move |i| (position[i] - wanted[i]).abs())
    });
    apart.fold(0.0, |most, apart| if apart <= most { most } else { apart })
}

#[cfg(unix)]
#[test]
#[ignore = "needs Mesa's EGL and OpenGL ES libraries"]
fn a_driver_poses_known_bones_from_integer_textures() {
    let arm = arm();
    let model = AnimatedModel::read(&arm).unwrap();
    let posed = posed(|_| ());
    let bones: std::collections::BTreeSet<_> = posed
        .iter()
        .flat_map(|(v, _)| {
            let w = model.weights(*v).unwrap();
            (0..4)
                .filter(move |i| w.weights[*i] > 0.0)
                .map(move |i| w.joints[i])
        })
        .collect();
    assert!(
        bones.len() > 1,
        "one bone cannot show a wrong index: {bones:?}"
    );
    let furthest = furthest(&posed);
    assert!(furthest < 1e-4, "{furthest} from the CPU's pose: {posed:?}");
}

/// A joint index that the driver normalizes, as an `RGBA8` texture would, names another bone.
#[cfg(unix)]
#[test]
#[ignore = "needs Mesa's EGL and OpenGL ES libraries"]
fn seeded_a_normalized_joint_index_changes_the_pose() {
    let wrong = posed(|vertex| {
        let (before, rest) = vertex.glsl.split_once("uint joint = ").unwrap();
        let (index, after) = rest.split_once(';').unwrap();
        vertex.glsl = format!("{before}uint joint = uint(float({index}) / 255.0);{after}");
    });
    assert!(furthest(&wrong) > 1e-2, "{wrong:?}");
}
