//! An app's `Surface` drawn by Metal from its baked shaders, read back as pixels (LLP 1009).
#![cfg(target_os = "macos")]

use exact_apple_world::{surface, AppleDeviceEvent, AppleWindow, Sides, WorldRow, WorldSession};
use exact_game_host::{Event, Frame, FrameClock, HostTime, Made, ViewFacts, WallTime, World};
use exact_gpu_bake::bake_surface;
use exact_gpu_device::{Command, Device, FrameExecutor, ReplyBody, SubmissionId, SurfaceId};
use exact_gpu_manifest::{decode_metal_manifest, MetalTarget};
use exact_gpu_metal::{MetalDevice, MetalFrameExecutor, WINDOW_FORMAT};
use meter_view::Meter;
use std::sync::Arc;
use std::time::{Duration, Instant};

const FACTS: ViewFacts = ViewFacts {
    points: [64.0, 16.0],
    scale: 1.0,
    safe: [0.0; 4],
};
/// The bar's colour as BGRA.
const BAR: [u8; 4] = [90, 180, 40, 255];
const TRACK: [u8; 4] = [204, 204, 204, 255];

fn sides() -> Sides {
    let mut sides = Sides::new(Arc::new(|| {}));
    let bundle = bake_surface::<Meter>("meter", "meter_view", MetalTarget::MacOs, &[]).unwrap();
    // A generated table holds the bundle for the life of the program.
    sides.shaders = Some(bundle.leak());
    sides
}

fn bind(world: &mut dyn World<AppleDeviceEvent>, device: &mut MetalDevice) {
    let generation = device.generation();
    let register = &mut |manifest: &[u8]| device.register_shaders(decode_metal_manifest(manifest)?);
    world.shaders(WINDOW_FORMAT, generation, register).unwrap();
}

/// The pixels a quarter and three quarters along the middle row.
fn drawn(world: &mut dyn World<AppleDeviceEvent>, device: &mut MetalDevice) -> [[u8; 4]; 2] {
    let (commands, bytes) = (vec![], vec![]);
    let mut frame = Frame { commands, bytes };
    let clock = FrameClock {
        began: HostTime(1),
        target: HostTime(2),
        period: 1,
    };
    let texture = world.frame(clock, &mut frame).unwrap().picture.unwrap();
    let into = 0;
    frame.commands.push(Command::ReadTexture { texture, into });
    device.submit(SubmissionId(1), &frame);
    let end = Instant::now() + Duration::from_secs(10);
    while Instant::now() < end {
        for reply in device.poll() {
            match reply.body {
                ReplyBody::Readback { bytes, .. } => {
                    let pixels = bytes.as_chunks::<4>().0;
                    return [pixels[8 * 64 + 16], pixels[8 * 64 + 48]];
                }
                ReplyBody::Refused(_) | ReplyBody::Fault { .. } => panic!("{:?}", reply.body),
                _ => {}
            }
        }
        std::thread::sleep(Duration::from_millis(1));
    }
    panic!("no readback in 10 s");
}

#[test]
fn the_bar_has_its_colour_before_and_after_a_loss() {
    let sides = sides();
    let link = sides.link.clone();
    let made = surface::make::<Meter>("meter", sides);
    let Ok(Made::Ready { mut world, .. }) = made else {
        panic!("a surface keeps nothing to set aside");
    };
    let mut device = MetalDevice::new(Default::default()).unwrap();
    bind(&mut *world, &mut device);
    world.view(FACTS).unwrap();
    link.set_args(&level(0.5));
    assert_eq!(drawn(&mut *world, &mut device), [BAR, TRACK]);

    world.state(Event::Lose, WallTime(0)).unwrap();
    let mut executor = MetalFrameExecutor::new(SurfaceId(0));
    let mut device = executor.recover(Some(device), 2).unwrap();
    world.state(Event::Recover, WallTime(0)).unwrap();
    bind(&mut *world, &mut device);
    assert_eq!(drawn(&mut *world, &mut device), [BAR, TRACK]);
}

/// The meter's argument, as an engine writes it.
fn level(level: f64) -> Vec<u8> {
    let mut bytes = vec![];
    for field in [&b"level"[..], b"number", &level.to_le_bytes()] {
        bytes.extend((field.len() as u32).to_le_bytes());
        bytes.extend(field);
    }
    bytes
}

#[test]
fn a_mounted_surface_presents_and_leaves_no_file() {
    let row = WorldRow {
        surface: "meter",
        make: |_args, _kept, _at, sides| surface::make::<Meter>("meter", sides),
        saves: false,
    };
    let store = std::env::temp_dir().join(format!("exact-meter-{}", std::process::id()));
    let window = AppleWindow::Standalone;
    let session =
        WorldSession::start_row_with(&row, window, FACTS, sides(), Some(store.clone())).unwrap();
    session.set_args(&level(0.5));
    let end = Instant::now() + Duration::from_secs(10);
    while session.pictures() == 0 && session.refusal().is_none() && Instant::now() < end {
        std::thread::sleep(Duration::from_millis(5));
    }
    assert_eq!(session.refusal(), None);
    // A picture that the system skipped counts, and the surface presents it again.
    assert!(session.pictures() > 0);
    session.close();
    assert!(!store.exists());
}
