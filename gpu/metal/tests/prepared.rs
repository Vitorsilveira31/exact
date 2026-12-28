#![cfg(any(target_os = "macos", target_env = "sim"))]
use exact_gpu_device::*;
use exact_gpu_metal::MetalDevice;

#[test]
fn detached_replay_rejects_evicted_writes_until_remapped() {
    let mut device = MetalDevice::new(Capabilities::default()).unwrap();
    let handle = Handle::new(7, 1);
    let size = Size {
        width: 512,
        height: 512,
    };
    if device.create_atlas(handle, size, 1).unwrap().is_none() {
        return;
    }
    let tiles = [AtlasTile { x: 0, y: 0 }];
    device.set_atlas_tiles(handle, &tiles).unwrap();
    let mut work = device
        .prepare_detached(Frame {
            commands: vec![Command::WriteTexture(
                handle,
                Rect {
                    x: 0,
                    y: 0,
                    width: 1,
                    height: 1,
                },
                ByteRange {
                    offset: 0,
                    length: 4,
                },
                4,
                0,
            )],
            bytes: vec![1; 4],
        })
        .unwrap();
    device
        .enqueue_atlas_tiles(handle, AtlasUpdate::Replace(&[]))
        .unwrap();
    work.replay(&mut device, SubmissionId(1));
    assert!(
        matches!(&device.poll()[0].body, ReplyBody::Refused(r) if r.reason.contains("atlas tiles"))
    );
    device.set_atlas_tiles(handle, &tiles).unwrap();
    work.replay(&mut device, SubmissionId(2));
    assert_eq!(device.poll()[0].body, ReplyBody::Committed);
}

#[test]
fn detached_replay_checks_device_even_without_handles() {
    let mut device = MetalDevice::new(Capabilities::default()).unwrap();
    let mut other = MetalDevice::new(Capabilities::default()).unwrap();
    let empty = Frame {
        commands: vec![],
        bytes: vec![],
    };
    let mut work = device.prepare_detached(&empty).unwrap();
    work.replay(&mut other, SubmissionId(1));
    assert!(matches!(other.poll()[0].body, ReplyBody::Refused(_)));
    work.replay(&mut device, SubmissionId(2));
    assert_eq!(device.poll()[0].body, ReplyBody::Committed);
    device.lose_device();
    device.poll();
    device.recover_device().unwrap();
    work.replay(&mut device, SubmissionId(3));
    assert!(matches!(device.poll()[0].body, ReplyBody::Refused(_)));
}

#[test]
fn detached_pass_tracks_rate_map_and_retained_view() {
    let mut device = MetalDevice::new(Capabilities::default()).unwrap();
    let texture = Handle::new(1, 1);
    let view = Handle::new(1, 1);
    let mut setup = Frame {
        commands: vec![
            Command::CreateTexture(
                texture,
                TextureDesc {
                    usage: TextureUsage::RENDER_ATTACHMENT,
                    ..atlas_texture(Size {
                        width: 64,
                        height: 64,
                    })
                },
            ),
            Command::CreateTextureView(view, texture),
        ],
        bytes: vec![],
    };
    device.submit(SubmissionId(1), &setup);
    assert_eq!(device.poll()[0].body, ReplyBody::Committed);
    let pass = Frame {
        bytes: vec![],
        commands: vec![
            Command::BeginRenderPass(PassDesc {
                pass: 7,
                colors: vec![ColorAttachment {
                    view,
                    resolve: None,
                    load: ColorLoad::Clear([Scalar::new(1.); 4]),
                    store: Store::Store,
                }],
                depth: None,
                reads: vec![],
            }),
            Command::EndRenderPass,
        ],
    };
    let mut work = device.prepare_detached(&pass).unwrap();
    device.submit(SubmissionId(2), &pass);
    work.replay(&mut device, SubmissionId(3));
    let commits: Vec<_> = device
        .poll()
        .into_iter()
        .filter_map(|reply| (reply.body == ReplyBody::Committed).then_some(reply.submission.0))
        .collect();
    assert_eq!(commits, [2, 3]);
    if device.supports_rasterization_rate_map() {
        device
            .set_rasterization_rate_map(
                7,
                Size {
                    width: 512,
                    height: 512,
                },
                &[1.],
                &[1.],
            )
            .unwrap();
        work.replay(&mut device, SubmissionId(4));
        assert!(
            device
                .poll()
                .iter()
                .any(|r| matches!(&r.body, ReplyBody::Refused(e) if e.reason.contains("rate map")))
        );
        device.clear_rasterization_rate_map(7);
    }
    setup.commands = vec![Command::Destroy(Kind::TextureView, Handle::new(1, 1))];
    device.submit(SubmissionId(5), &setup);
    work.replay(&mut device, SubmissionId(6));
    let replies = device.poll();
    assert!(
        replies
            .iter()
            .any(|r| r.submission == SubmissionId(5) && r.body == ReplyBody::Committed)
    );
    assert!(replies.iter().any(|r| r.submission == SubmissionId(6)
        && matches!(&r.body, ReplyBody::Refused(e) if e.reason.contains("unknown TextureView"))));
}
