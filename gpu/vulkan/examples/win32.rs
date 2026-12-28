//! Present on a private desktop with synchronization validation enabled.
#[cfg(not(windows))]
fn main() {
    eprintln!("This example requires Windows.");
}

#[cfg(windows)]
fn main() {
    spectator::run();
}

#[cfg(windows)]
mod spectator {
    use exact_gpu_device::*;
    use exact_gpu_vulkan::{SurfacePlatform, VulkanDevice};
    use raw_window_handle::*;
    use std::{
        num::NonZeroIsize,
        ptr::{null, null_mut},
        sync::Arc,
        time::{Duration, Instant},
    };
    use windows_sys::{
        Win32::{
            System::{LibraryLoader::GetModuleHandleW, StationsAndDesktops::*},
            UI::WindowsAndMessaging::*,
        },
        core::w,
    };

    const SCREEN: SurfaceId = SurfaceId(0);
    const VIEW: SurfaceId = SurfaceId(1);
    const SMALL: Size = Size {
        width: 320,
        height: 180,
    };
    const LARGE: Size = Size {
        width: 2560,
        height: 1440,
    };
    const TILE: Size = Size {
        width: 1,
        height: 1,
    };

    struct Window(Win32WindowHandle);

    impl HasWindowHandle for Window {
        fn window_handle(&self) -> Result<WindowHandle<'_>, HandleError> {
            // SAFETY: The worker owns the window until the last reference drops.
            Ok(unsafe { WindowHandle::borrow_raw(self.0.into()) })
        }
    }

    impl HasDisplayHandle for Window {
        fn display_handle(&self) -> Result<DisplayHandle<'_>, HandleError> {
            Ok(DisplayHandle::windows())
        }
    }

    impl Drop for Window {
        fn drop(&mut self) {
            // SAFETY: Only the creating thread holds references to this window.
            assert_ne!(unsafe { DestroyWindow(self.0.hwnd.get() as _) }, 0);
        }
    }

    fn private_window() -> Window {
        // SAFETY: The worker binds to a fresh private desktop before creating any
        // windows. It never switches the input desktop. Its handles die at exit.
        unsafe {
            let name: Vec<_> = format!("ExactSpectator{}\0", std::process::id())
                .encode_utf16()
                .collect();
            let desktop = CreateDesktopW(
                name.as_ptr(),
                null(),
                null(),
                0,
                DESKTOP_CREATEWINDOW | DESKTOP_READOBJECTS | DESKTOP_WRITEOBJECTS,
                null(),
            );
            assert!(!desktop.is_null());
            assert_ne!(SetThreadDesktop(desktop), 0);
            let instance = GetModuleHandleW(null());
            let hwnd = CreateWindowExW(
                0,
                w!("STATIC"),
                w!("Spectator"),
                WS_POPUP | WS_VISIBLE,
                0,
                0,
                SMALL.width as _,
                SMALL.height as _,
                null_mut(),
                null_mut(),
                instance,
                null(),
            );
            let mut handle = Win32WindowHandle::new(NonZeroIsize::new(hwnd as _).unwrap());
            handle.hinstance = NonZeroIsize::new(instance as _);
            Window(handle)
        }
    }

    fn resize(window: &Window, size: Size) {
        // SAFETY: The worker holds the live window and preserves its stacking order.
        unsafe {
            assert_ne!(
                SetWindowPos(
                    window.0.hwnd.get() as _,
                    null_mut(),
                    0,
                    0,
                    size.width as _,
                    size.height as _,
                    SWP_NOZORDER
                ),
                0
            );
        }
    }

    fn minimize(window: &Window, minimized: bool) {
        let hwnd = window.0.hwnd.get() as _;
        // SAFETY: Both calls refer to this worker's window on its private desktop.
        unsafe {
            ShowWindow(hwnd, if minimized { SW_MINIMIZE } else { SW_RESTORE });
            assert_eq!(IsIconic(hwnd) != 0, minimized);
        }
    }

    pub fn run() {
        let mut window = Arc::new(private_window());
        let mut d =
            VulkanDevice::with_surfaces(Capabilities::default(), true, SurfacePlatform::Win32)
                .unwrap();
        println!("{}", d.name());
        d.offscreen_target(VIEW, TILE).unwrap();
        let instance = Arc::get_mut(&mut window).unwrap().0.hinstance.take();
        let error = d.attach_window(SCREEN, SMALL, window.clone()).unwrap_err();
        assert!(
            error.contains("HINSTANCE") && error.contains("fix: "),
            "{error}"
        );
        Arc::get_mut(&mut window).unwrap().0.hinstance = instance;
        d.attach_window(SCREEN, SMALL, window.clone()).unwrap();
        frame(&mut d, 1, Some(SMALL), true);
        frame(&mut d, 2, Some(SMALL), false);
        resize(&window, LARGE);
        d.resize_window(SCREEN, LARGE).unwrap();
        frame(&mut d, 3, Some(LARGE), true);
        minimize(&window, true);
        frame(&mut d, 4, None, false);
        minimize(&window, false);
        d.resize_window(SCREEN, LARGE).unwrap();
        frame(&mut d, 5, Some(LARGE), false);
        d.detach_surface(SCREEN).unwrap();
        assert!(d.reattach_window(SCREEN, LARGE, window.clone()).unwrap());
        frame(&mut d, 6, Some(LARGE), true);
        d.detach_surface(SCREEN).unwrap();
        assert_eq!(Arc::strong_count(&window), 1);
        drop(window);
        frame(&mut d, 7, None, false);
        let messages = d.close_with_validation_messages().unwrap();
        assert!(messages.is_empty(), "{messages:#?}");
        println!("7 offscreen frames, 5 presents, 3 swapchain checks, clean teardown");
    }

    fn draw(
        commands: &mut Vec<Command>,
        surface: SurfaceId,
        index: u32,
        size: Size,
        color: [u8; 4],
    ) {
        let texture = Handle::new(index, 1);
        let view = Handle::new(index, 1);
        commands.extend([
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
            Command::BeginRenderPass(PassDesc {
                colors: vec![ColorAttachment {
                    view,
                    resolve: None,
                    load: ColorLoad::Clear(color.map(|v| Scalar::new(v as f32 / 255.))),
                    store: Store::Store,
                }],
                depth: None,
                reads: vec![],
                pass: 0,
            }),
            Command::EndRenderPass,
            Command::Present {
                target: PresentTarget::Surface { surface, texture },
            },
        ]);
    }

    fn frame(d: &mut VulkanDevice, n: u32, screen: Option<Size>, check: bool) {
        let mut commands = Vec::new();
        let tile = [0, n as u8, 0, 255];
        let pixel = [n as u8 * 32, 128, 17, 255];
        draw(&mut commands, VIEW, n * 2, TILE, tile);
        commands.push(Command::ReadTexture {
            texture: Handle::new(n * 2, 1),
            into: 1,
        });
        if let Some(size) = screen {
            draw(&mut commands, SCREEN, n * 2 + 1, size, pixel);
            if check {
                d.read_surface(SCREEN, 2).unwrap();
            }
        }
        let id = SubmissionId(n.into());
        d.submit(
            id,
            &Frame {
                commands,
                bytes: vec![],
            },
        );
        let deadline = Instant::now() + Duration::from_secs(5);
        let (mut committed, mut offscreen, mut checked) = (false, false, false);
        loop {
            for reply in d.poll() {
                assert_eq!(reply.submission, id);
                match reply.body {
                    ReplyBody::Committed => committed = true,
                    ReplyBody::Presentation(_) | ReplyBody::PassTime { .. } => {}
                    ReplyBody::Readback { id: 1, bytes, .. } => {
                        assert_eq!(bytes, tile);
                        offscreen = true;
                    }
                    ReplyBody::Readback {
                        id: 2,
                        format,
                        bytes,
                        width,
                        height,
                    } if check => {
                        assert_eq!(Some(Size { width, height }), screen);
                        let mut expected = pixel;
                        match format {
                            Format::Bgra8Unorm => expected.swap(0, 2),
                            Format::Rgba8Unorm => {}
                            _ => panic!("{format:?}"),
                        }
                        assert_eq!(bytes.len(), (width * height * 4) as usize);
                        assert!(bytes.as_chunks::<4>().0.iter().all(|p| *p == expected));
                        println!("frame {n} {width}x{height} {format:?} {expected:?}");
                        checked = true;
                    }
                    other => panic!("{other:?}"),
                }
            }
            if committed && offscreen && checked == check {
                break;
            }
            assert!(Instant::now() < deadline);
            std::thread::sleep(Duration::from_millis(1));
        }
    }
}
