//! Dynamic offsets, eight-view heaps and detached recordings on a real driver.
use super::*;
use crate::corpus::{assert_clean, baked_bindings, native, replay, rewrite};
#[path = "../../../wgpu/tests/fixtures/dynamic.rs"]
mod dynamic;
#[path = "../../../wgpu/tests/fixtures/heap.rs"]
mod heap;

fn open() -> VulkanDevice {
    let mut device = native(Capabilities::default());
    let shaders = baked_bindings();
    device
        .register(shaders.into_iter().map(|(_, shader)| shader).collect())
        .unwrap();
    device
}

fn drawn(frame: &Frame, fixture: &str) -> Vec<Reply> {
    let mut device = open();
    let frame = rewrite(frame, &baked_bindings());
    let replies = replay(&mut device, SubmissionId(1), &frame);
    assert_clean(device, fixture);
    replies
}

#[test]
#[ignore = "requires a Vulkan driver"]
fn dynamic_offsets_select_and_reset_each_dispatch_and_draw() {
    dynamic::verify(&drawn(&dynamic::frame(), "dynamic offsets"));
}

#[test]
#[ignore = "requires a Vulkan driver"]
fn a_heap_reaches_each_of_its_eight_views() {
    if !open().supports_texture_heap() {
        eprintln!("NOT RUN: sampled image indexing unavailable");
        return;
    }
    heap::verify(&drawn(&heap::frame(), "eight-view heap"));
}

#[test]
#[ignore = "requires a Vulkan driver"]
fn detached_replay_refuses_other_queues_and_lost_generations() {
    let mut device = native(Capabilities::default());
    let mut other = native(Capabilities::default());
    // Without handles, only the replay stamp and the loss check can refuse.
    let mut work = device
        .prepare_detached(Frame {
            commands: vec![],
            bytes: vec![],
        })
        .unwrap();
    let mut answer = |device: &mut VulkanDevice, id| {
        work.replay(device, SubmissionId(id));
        let replies = device.poll();
        replies
            .into_iter()
            .find(|r| r.submission == SubmissionId(id))
            .unwrap()
            .body
    };
    assert!(matches!(answer(&mut other, 1), ReplyBody::Refused(_)));
    assert_eq!(answer(&mut device, 2), ReplyBody::Committed);
    device.lose_device();
    assert!(matches!(answer(&mut device, 3), ReplyBody::Refused(_)));
    device.recover_device().unwrap();
    assert!(matches!(answer(&mut device, 4), ReplyBody::Refused(_)));
}

#[test]
#[ignore = "requires a Vulkan driver"]
fn detached_upload_survives_submissions_and_registration_until_destroyed() {
    let mut device = native(Capabilities::default());
    let handle = Handle::new(1, 1);
    let mut setup = Frame {
        commands: vec![Command::CreateBuffer(
            handle,
            BufferDesc {
                size: 4,
                usage: BufferUsage::COPY_DST,
            },
        )],
        bytes: vec![],
    };
    device.submit(SubmissionId(1), &setup);
    assert_eq!(device.poll()[0].body, ReplyBody::Committed);
    let upload = Frame {
        commands: vec![Command::WriteBuffer {
            buffer: handle,
            offset: 0,
            bytes: ByteRange {
                offset: 0,
                length: 4,
            },
        }],
        bytes: vec![42; 4],
    };
    let mut work = device.prepare_detached(&upload).unwrap();
    device.submit(SubmissionId(2), &upload);
    assert_eq!(device.poll()[0].body, ReplyBody::Committed);
    #[cfg(debug_assertions)]
    device.reset_counters();
    work.replay(&mut device, SubmissionId(3));
    assert_eq!(device.poll()[0].body, ReplyBody::Committed);
    #[cfg(debug_assertions)]
    assert_eq!(device.counters().validation_entries, 0);
    let shaders = baked_bindings().into_iter().map(|(_, shader)| shader);
    device.register(shaders.collect()).unwrap();
    // A registration makes the next replay validate again, and only that one.
    for (id, validates) in [(6, true), (7, false)] {
        #[cfg(debug_assertions)]
        device.reset_counters();
        work.replay(&mut device, SubmissionId(id));
        assert_eq!(device.poll()[0].body, ReplyBody::Committed);
        #[cfg(debug_assertions)]
        assert_eq!(device.counters().validation_entries > 0, validates);
        #[cfg(not(debug_assertions))]
        let _ = validates;
    }
    setup.commands[0] = Command::Destroy(Kind::Buffer, Handle::new(1, 1));
    device.submit(SubmissionId(4), &setup);
    assert_eq!(device.poll()[0].body, ReplyBody::Committed);
    work.replay(&mut device, SubmissionId(5));
    assert!(
        matches!(&device.poll()[0].body, ReplyBody::Refused(r) if r.reason.contains("unknown Buffer"))
    );
}
