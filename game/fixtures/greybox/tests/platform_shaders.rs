//! Grey Box baked by a platform package: the package brings a target profile, a compiler
//! and a validator, and its device loads the bundle Exact writes (LLP 1225.000 D4).
#![cfg(any(target_os = "macos", target_os = "linux"))]

#[path = "../examples/bake_shaders.rs"]
#[allow(dead_code)]
mod bake;

use exact_game_bake::{
    bake_spec, verify_bundle, PlatformShader, ShaderPlatform, TargetKind, VerifyReport,
};
use exact_game_greybox::{hosted_with_bundle_for, Args};
use exact_game_hosted::exact_game_host::{Frame, FrameClock, HostTime, World};
use exact_game_hosted::HostedWorld;
use exact_game_render_core::ShaderKeys;
use exact_gpu_device::*;
use exact_gpu_manifest::{
    decode_platform_manifest, encode_platform_manifest, platform::BakedPlatformShader,
};
use std::collections::BTreeMap;
use std::sync::LazyLock;

/// A console's package. `compile` stands in for its toolchain: an artifact is a magic
/// number, the console's model and stage, then the entry's name and source.
struct Console {
    abi: &'static str,
    model: u8,
}

static CONSOLE: Console = Console {
    abi: "console-1/compiler-7/bgra8",
    model: 1,
};
static NEXT_CONSOLE: Console = Console {
    abi: "console-2/compiler-9/bgra8",
    model: 2,
};
const TARGET: TargetKind = TargetKind::Platform(&CONSOLE);

impl ShaderPlatform for Console {
    fn name(&self) -> &str {
        "console"
    }
    fn abi(&self) -> &str {
        self.abi
    }
    fn capabilities(&self) -> Capabilities {
        Capabilities(0)
    }
    fn target_format(&self) -> Format {
        Format::Bgra8Unorm
    }
    fn compile(
        &self,
        shader: &PlatformShader<'_>,
        entry: &ShaderEntryReflection,
    ) -> Result<Vec<u8>, String> {
        let mut out = vec![b'C', b'S', self.model, entry.stage as u8];
        out.extend(entry.name.as_bytes());
        out.push(0);
        out.extend(shader.wgsl.as_bytes());
        Ok(out)
    }
    fn validate(&self, entry: &ShaderEntryReflection, artifact: &[u8]) -> Result<(), String> {
        let head = [b'C', b'S', self.model.max(1), entry.stage as u8];
        let named = artifact.strip_prefix(&head).and_then(|rest| {
            let end = rest.iter().position(|byte| *byte == 0)?;
            Some(&rest[..end])
        });
        match named == Some(entry.name.as_bytes()) {
            true => Ok(()),
            false => Err("not a shader this console loads".into()),
        }
    }
}

/// A console whose compiler writes shaders for another model than its validator accepts.
static BROKEN: Console = Console {
    abi: "console-0/compiler-7/bgra8",
    model: 0,
};

static BUNDLE: LazyLock<Vec<u8>> =
    LazyLock::new(|| bake_spec(&bake::spec(), TARGET).unwrap().bundle);

fn verify(bundle: &[u8]) -> Result<VerifyReport, String> {
    verify_bundle(&bake::spec(), bundle, TARGET)
}

/// The bundle written again with `change` made to its shaders.
fn resealed(change: impl FnOnce(&mut Vec<BakedPlatformShader>)) -> Vec<u8> {
    let (_, manifest) = ShaderKeys::decode(&BUNDLE).unwrap();
    let mut shaders = decode_platform_manifest(manifest, CONSOLE.abi).unwrap();
    change(&mut shaders);
    let mut bundle = BUNDLE[..BUNDLE.len() - manifest.len()].to_vec();
    bundle.extend(encode_platform_manifest(CONSOLE.abi, &shaders).unwrap());
    bundle
}

/// The console's device: it makes shader modules only from registered artifacts, and draws
/// nothing of a frame it refuses.
struct ConsoleDevice {
    platform: &'static Console,
    baked: BTreeMap<ShaderKey, BakedPlatformShader>,
    table: ResourceTable,
    pipelines: usize,
    draws: usize,
}

impl ConsoleDevice {
    fn new(platform: &'static Console) -> Self {
        Self {
            platform,
            baked: BTreeMap::new(),
            table: ResourceTable::new(0, platform.capabilities()),
            pipelines: 0,
            draws: 0,
        }
    }

    fn register(&mut self, manifest: &[u8]) -> Result<(), String> {
        for shader in decode_platform_manifest(manifest, self.platform.abi)? {
            for (entry, artifact) in shader.reflection.entries.iter().zip(&shader.artifacts) {
                self.platform.validate(entry, artifact)?;
            }
            self.baked.insert(shader.reflection.key, shader);
        }
        Ok(())
    }

    fn submit(&mut self, frame: &Frame) -> Result<(), Refusal> {
        let (mut modules, mut pipelines, mut draws) = (BTreeMap::new(), 0, 0);
        let changes = validate_native(frame, &self.table, |command, _| {
            match command {
                Command::CreateShaderModule(..) => {
                    return Err("this device compiles no source".into())
                }
                Command::CreateBakedShaderModule(module, key, _) => {
                    let shader = self
                        .baked
                        .get(key)
                        .ok_or("the bundle holds no such shader")?;
                    modules.insert(*module, shader);
                }
                Command::CreateRenderPipeline(_, desc) => {
                    let shader = modules[&desc.shader];
                    let name = arena(frame, desc.vertex_entry)?;
                    shader.artifact(Stages::Vertex, name, &desc.vertices)?;
                    if let Some(name) = desc.fragment_entry {
                        shader.artifact(Stages::Fragment, arena(frame, name)?, &[])?;
                    }
                    pipelines += 1;
                }
                Command::Draw(..) => draws += 1,
                _ => (),
            }
            Ok(())
        })?;
        self.table.commit(changes);
        self.pipelines += pipelines;
        self.draws += draws;
        Ok(())
    }
}

fn hosted(bundle: &[u8]) -> HostedWorld {
    let caps = CONSOLE.capabilities();
    hosted_with_bundle_for(Args::default(), Some(bundle), caps, false).unwrap()
}

/// Loads the bundle and submits the first picture; a refusal at either step is the error.
fn first_picture(mut world: HostedWorld, device: &mut ConsoleDevice) -> Result<(), String> {
    world
        .shaders(CONSOLE.target_format(), 0, &mut |m| device.register(m))
        .map_err(|e| e.0)?;
    world.view(bake::spec().view).unwrap();
    let mut frame = Frame {
        commands: Vec::new(),
        bytes: Vec::new(),
    };
    let clock = FrameClock {
        began: HostTime(0),
        target: HostTime(16_666_667),
        period: 16_666_667,
    };
    world.frame(clock, &mut frame).unwrap();
    device.submit(&frame).map_err(|refusal| refusal.reason)
}

#[test]
fn a_platform_package_bakes_grey_box_for_its_own_device() {
    let error = TargetKind::parse("console").unwrap_err();
    assert!(error.contains("TargetKind::Platform"), "{error}");
    let report = verify(&BUNDLE).unwrap();
    assert_eq!(report.target.name(), "console");
    assert!(report.shader_count > 0 && report.layout_count >= report.shader_count);

    let mut device = ConsoleDevice::new(&CONSOLE);
    first_picture(hosted(&BUNDLE), &mut device).unwrap();
    assert_eq!(device.baked.len(), report.shader_count);
    assert!(device.pipelines > 0 && device.draws > 0);
}

/// The name that `bake_shaders --contract gles` passes.
#[test]
fn the_gles_target_bakes_grey_box_by_name() {
    let target = TargetKind::parse("gles").unwrap();
    assert_eq!(target.name(), "gles");
    let bundle = bake_spec(&bake::spec(), target).unwrap().bundle;
    let report = verify_bundle(&bake::spec(), &bundle, target).unwrap();
    assert!(report.shader_count > 0);
}

#[test]
fn seeded_a_bundle_for_another_target_is_refused_at_load() {
    let next = TargetKind::Platform(&NEXT_CONSOLE);
    assert_ne!(next, TARGET);
    let other = bake_spec(&bake::spec(), next).unwrap().bundle;
    verify_bundle(&bake::spec(), &other, next).unwrap();

    let error = verify(&other).unwrap_err();
    assert!(error.contains("baked for `console-2"), "{error}");
    let mut device = ConsoleDevice::new(&CONSOLE);
    let error = first_picture(hosted(&other), &mut device).unwrap_err();
    assert!(error.contains("baked for `console-2"), "{error}");
    assert!(device.baked.is_empty());
}

#[test]
fn seeded_altered_artifact_bytes_are_refused_at_load() {
    let mut altered = BUNDLE.clone();
    *altered.last_mut().unwrap() ^= 1;
    let error = verify(&altered).unwrap_err();
    assert!(error.contains("SHA-256 mismatch"), "{error}");
    let mut device = ConsoleDevice::new(&CONSOLE);
    let error = first_picture(hosted(&altered), &mut device).unwrap_err();
    assert!(error.contains("SHA-256 mismatch"), "{error}");
    assert!(device.baked.is_empty());
}

#[test]
fn seeded_a_missing_shader_is_refused_before_anything_draws() {
    let (mut index, mut refused) = (0, 0);
    let mut count = usize::MAX;
    while index < count {
        let missing = resealed(|shaders| {
            count = shaders.len();
            shaders.remove(index);
        });
        let error = verify(&missing).unwrap_err();
        assert!(error.contains("absent from console manifest"), "{error}");
        // The first picture may not use the shader. When it does, nothing of it is drawn.
        let mut device = ConsoleDevice::new(&CONSOLE);
        if let Err(error) = first_picture(hosted(&missing), &mut device) {
            assert!(error.contains("no such shader"), "{error}");
            assert!(device.pipelines == 0 && device.draws == 0);
            refused += 1;
        }
        index += 1;
    }
    assert!(refused > 0);

    // A host that pins the bundle's digest refuses it before the device sees a shader.
    let mut device = ConsoleDevice::new(&CONSOLE);
    let missing = resealed(|shaders| drop(shaders.pop()));
    let pinned = hosted(&missing).with_bundle_sha256(exact_gpu_manifest::sha256(&BUNDLE));
    let error = first_picture(pinned, &mut device).unwrap_err();
    assert!(error.contains("SHA-256 mismatch"), "{error}");
    assert!(device.baked.is_empty());
}

#[test]
fn seeded_an_artifact_the_validator_refuses_stops_the_bake() {
    let error = bake_spec(&bake::spec(), TargetKind::Platform(&BROKEN)).unwrap_err();
    assert!(error.contains("not a shader this console loads"), "{error}");
}

#[test]
fn seeded_a_resealed_bundle_still_answers_to_the_validator_and_the_source() {
    let foreign = resealed(|shaders| {
        let shader = &mut shaders[0];
        shader.artifacts[0] = b"not a shader".to_vec();
        shader.manifest_sha256 = shader.digest(CONSOLE.abi);
    });
    let error = verify(&foreign).unwrap_err();
    assert!(error.contains("not a shader this console loads"), "{error}");

    let layoutless = resealed(|shaders| {
        for shader in shaders {
            shader.vertex_layouts = vec![[0; 32]];
            shader.manifest_sha256 = shader.digest(CONSOLE.abi);
        }
    });
    let error = verify(&layoutless).unwrap_err();
    assert!(error.contains("missing expected (shader"), "{error}");
}
