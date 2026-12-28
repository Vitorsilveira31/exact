//! Four-sample Approaching Storm for held producer profiles.
#![forbid(unsafe_code)]

use exact_game_render_core::{Renderer, SampleCount};

fn scene(renderer: &mut Renderer) {
    renderer.msaa(SampleCount::Four);
    exact_game_storm::producers(renderer);
}

#[cfg(any(target_os = "macos", target_os = "linux", target_os = "windows"))]
fn options() -> exact_game_native::Options<exact_game_storm::ApproachingStorm> {
    let mut options = exact_game_storm::window();
    options.start = options.start.producers(scene);
    options
}

#[cfg(any(target_os = "macos", target_os = "linux", target_os = "windows"))]
fn main() -> std::process::ExitCode {
    exact_game_native::run_with::<exact_game_native::Wgpu, _>(options())
}

#[cfg(not(any(target_os = "macos", target_os = "linux", target_os = "windows")))]
fn main() {}

#[cfg(all(
    test,
    any(target_os = "macos", target_os = "linux", target_os = "windows")
))]
mod tests {
    use super::*;
    use exact_game_core::{Settings, Sim, Size, View, ViewId};
    use exact_game_native::{held, Command as Args};
    use exact_game_storm::{ApproachingStorm, StormArgs, IDENTITY};
    use exact_gpu_device::{
        Capabilities, ColorLoad, Command, DepthLoad, Format, Handle, PassDesc, PresentTarget, Store,
    };

    use std::collections::BTreeMap;

    fn passes(caps: Capabilities, select: bool) -> Vec<PassDesc> {
        let mut renderer = Renderer::new(caps, 1, 1);
        scene(&mut renderer);
        if select {
            renderer
                .profile_producers(&["procedural-terrain".into()], true)
                .unwrap();
        }
        let mut sim = Sim::new::<ApproachingStorm>(StormArgs, 1228, IDENTITY).unwrap();
        let mut view = View::new(
            ViewId(0),
            Size {
                width: 320.,
                height: 180.,
            },
            1.,
        )
        .lit();
        renderer.advance(&mut sim, &mut [&mut view], 2, &Settings::default());
        renderer.take_pass_names();
        let frame = renderer.frame(
            &sim,
            &view,
            1.,
            PresentTarget::SharedTexture(Handle::new(0, 1)),
        );
        let names = renderer.take_pass_names();
        let scene = names.iter().position(|name| name == "post.scene").unwrap();
        // The terrain also draws in the depth prepass. Find the scene
        // between its unsplit neighbours, independent of earlier cuts.
        let mut textures = BTreeMap::new();
        let mut views = BTreeMap::new();
        let mut runs = Vec::new();
        let mut in_scene = false;
        for command in frame.commands {
            match command {
                Command::CreateTexture(id, d) => {
                    textures.insert(id, (d.format, d.samples));
                }
                Command::CreateTextureView(view, id) => {
                    views.insert(view, id);
                }
                Command::BeginRenderPass(p) if p.pass == scene as u32 + 1 => break,
                Command::BeginRenderPass(p) if in_scene => runs.push(p),
                Command::BeginRenderPass(p) => in_scene = p.pass + 1 == scene as u32,
                _ => {}
            }
        }
        let transient = caps.contains(Capabilities::TRANSIENT_ATTACHMENTS);
        assert_eq!(runs.len(), if select && !transient { 3 } else { 1 });
        let first = &runs[0];
        let attachment = |view| textures[&views[&view]];
        assert_eq!(
            attachment(first.colors[0].view),
            (Format::Rgba16Float, SampleCount::Four)
        );
        assert_eq!(
            attachment(first.depth.as_ref().unwrap().view),
            (Format::Depth32Float, SampleCount::Four)
        );
        let resolve = runs.last().unwrap().colors[0].resolve.unwrap();
        assert_eq!(attachment(resolve), (Format::Rgba16Float, SampleCount::One));
        if select {
            let ranges = renderer.take_producer_ranges();
            let terrain = ranges.iter().find(|r| r.pass as usize == scene).unwrap();
            assert_eq!(terrain.samples, SampleCount::Four);
            if transient {
                assert_eq!(terrain.unsupported, Some("transient_msaa"));
                assert_eq!(terrain.sample, None);
            } else {
                assert_eq!(terrain.sample, Some(runs[1].pass));
            }
        }
        runs
    }

    #[test]
    fn seeded_early_resolve_and_discarded_samples_are_refused() {
        let plain = passes(Capabilities::default(), false);
        let mut split = passes(Capabilities::default(), true);
        let intact = |runs: &[PassDesc]| {
            runs.iter().enumerate().all(|(i, run)| {
                let mut expected = plain[0].clone();
                expected.pass = run.pass;
                if i > 0 {
                    expected.colors[0].load = ColorLoad::Load;
                    expected.depth.as_mut().unwrap().load = DepthLoad::Load;
                }
                if i + 1 < runs.len() {
                    expected.colors[0].resolve = None;
                    expected.colors[0].store = Store::Store;
                    expected.depth.as_mut().unwrap().store = Store::Store;
                }
                *run == expected
            })
        };
        assert!(intact(&split));
        split[0].colors[0].resolve = plain[0].colors[0].resolve;
        assert!(!intact(&split));
        split[0].colors[0].resolve = None;
        split[0].colors[0].store = Store::Discard;
        assert!(!intact(&split));
        split[0].colors[0].store = Store::Store;
        split[1].depth.as_mut().unwrap().store = Store::Discard;
        assert!(!intact(&split));
        assert_eq!(passes(Capabilities::TRANSIENT_ATTACHMENTS, true), plain);
    }

    #[test]
    fn held_terrain_keeps_the_picture_and_world() {
        if pollster::block_on(exact_gpu_wgpu::find_adapter()).is_none() {
            eprintln!("NOT RUN: no GPU adapter");
            return;
        }
        let options = options();
        let run = |flags: &str| {
            let args = format!("--held --ticks 2 --size 320x180 --report report.json --screenshot frame.png {flags}");
            let command = Args::parse(args.split_whitespace().map(String::from)).unwrap();
            held::run(&options, &command).unwrap().1
        };
        let plain = run("");
        let split = run("--gpu-timings --wait-for-gpu-slot --gpu-producer procedural-terrain");
        assert_eq!(plain.hash, split.hash);
        assert_eq!(
            plain.render_workload.as_ref().unwrap().draws,
            split.render_workload.as_ref().unwrap().draws
        );
        // Repeated uninstrumented Metal captures can differ by one level
        // in isolated channels. Bound both the size and extent of the error.
        let control = plain.picture.unwrap();
        let image = split.picture.as_ref().unwrap();
        assert_eq!(control.len(), 320 * 180 * 4);
        assert_eq!(image.len(), control.len());
        let mut changed = 0;
        for (a, b) in control.into_iter().zip(image) {
            assert!(a.abs_diff(*b) <= 1);
            changed += usize::from(a != *b);
        }
        assert!(changed <= 2, "{changed} changed channels");
        let json = held::json(&split);
        let scene = json
            .split_once(r#""name":"post.scene""#)
            .unwrap()
            .1
            .split(']')
            .next()
            .unwrap();
        assert!(scene.contains(r#""producer":"procedural-terrain""#));
        assert!(scene.contains(r#""samples":4"#));
        if split.gpu_timings.as_ref().unwrap()[0].pool.is_some() {
            assert!(scene.contains(r#""reason":"split_pass""#));
            assert!(scene.contains(r#""method":"split_pass""#));
            assert_eq!(scene.matches(r#""nanos":null"#).count(), 1);
        } else {
            assert!(scene.contains(r#""reason":"timestamp_queries""#));
        }
    }
}
