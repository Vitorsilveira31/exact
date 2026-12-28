//! An Android window whose buffers do not have the size that its view reported yet. An
//! image reader's window stands in for the view's.
use super::*;
use crate::{PacedVulkanDevice, present::Attachment, tests};
use exact_gpu_device::{
    Capabilities, Command, Device, Handle, PresentTarget, Reply, ReplyBody, SubmissionId,
};

const RGBA_8888: i32 = 1;
const ID: SurfaceId = SurfaceId(0);

#[link(name = "mediandk")]
unsafe extern "C" {
    fn AImageReader_new(w: i32, h: i32, format: i32, images: i32, out: *mut *mut c_void) -> i32;
    fn AImageReader_getWindow(reader: *mut c_void, out: *mut *mut c_void) -> i32;
    fn AImageReader_delete(reader: *mut c_void);
}

/// Shows a new texture of `size`, and returns the replies once the work is done.
fn show(d: &mut PacedVulkanDevice, frame: u32, size: Size) -> Vec<Reply> {
    let mut work = tests::clear([1., 0.5, 0., 1.]);
    let texture = Handle::new(frame, 1);
    let Command::CreateTexture(created, desc) = &mut work.commands[0] else {
        unreachable!()
    };
    (*created, desc.size) = (texture, size);
    work.commands[1] = Command::CreateTextureView(Handle::new(frame, 1), texture);
    let Command::BeginRenderPass(pass) = &mut work.commands[2] else {
        unreachable!()
    };
    pass.colors[0].view = Handle::new(frame, 1);
    work.commands[4] = Command::Present {
        target: PresentTarget::Surface {
            surface: ID,
            texture,
        },
    };
    d.submit(SubmissionId(frame.into()), &work);
    let until = Instant::now() + Duration::from_secs(5);
    d.cx.idle_until(until).unwrap();
    d.poll()
}

fn check(attachment: Attachment) {
    let sized = |height| Size { width: 16, height };
    let (buffers, view) = (sized(8), sized(12));
    let mut reader = std::ptr::null_mut();
    let mut window = std::ptr::null_mut();
    // SAFETY: Both results are owned locally. The reader owns its window, of which the
    // wrapper gets one more reference, and is deleted after the device.
    let window = unsafe {
        assert_eq!(AImageReader_new(16, 8, RGBA_8888, 4, &mut reader), 0);
        assert_eq!(AImageReader_getWindow(reader, &mut window), 0);
        ANativeWindow_acquire(window);
        AndroidWindow::from_owned_raw(NonNull::new(window).unwrap())
    };
    let platform = Some(SurfacePlatform::Android);
    let mut d =
        PacedVulkanDevice::open_for(Capabilities::default(), false, true, platform).unwrap();
    d.attach_android(ID, view, Format::Rgba8Unorm, &window, attachment)
        .unwrap();
    let skipped = |replies: &[Reply]| {
        let failed = |r: &Reply| matches!(r.body, ReplyBody::Refused(_) | ReplyBody::Fault { .. });
        assert!(!replies.iter().any(failed), "{replies:?}");
        replies
            .iter()
            .any(|r| r.body == ReplyBody::PresentSkipped { surface: ID })
    };
    assert!(skipped(&show(&mut d, 1, view)), "the sizes differ");
    d.resize_window(ID, buffers).unwrap();
    assert!(!skipped(&show(&mut d, 2, buffers)), "the sizes agree");
    if android_get_device_api_level() == 29 {
        assert!(
            !d.profile().display_timing,
            "retiring a timed chain on Android 10"
        );
    }
    d.resize_surface(ID, buffers).unwrap();
    assert!(!skipped(&show(&mut d, 3, buffers)), "replacement chain");
    d.detach_surface(ID).unwrap();
    drop((d, window));
    // SAFETY: Nothing uses the reader or its window any more.
    unsafe { AImageReader_delete(reader) };
}

#[test]
fn a_window_attached_ahead_of_its_buffers_shows_once_the_sizes_agree() {
    check(Attachment::AndroidWindow);
}

#[test]
#[should_panic(expected = "unsupported surface extent")]
fn seeded_a_first_attachment_that_refuses_the_race() {
    check(Attachment::ExactFormat);
}
