//! Exercise process loopback without opening a picker or reading the screen.
#![cfg(windows)]
use std::sync::Mutex;
use windows::Win32::System::WinRT::{RoInitialize, RoUninitialize, RO_INIT_MULTITHREADED};

struct Apartment;

impl Drop for Apartment {
    fn drop(&mut self) {
        unsafe { RoUninitialize() }
    }
}

fn apartment() -> windows::core::Result<Apartment> {
    unsafe { RoInitialize(RO_INIT_MULTITHREADED) }?;
    Ok(Apartment)
}

mod picker {
    pub struct Selection {
        pub hwnd: windows::Win32::Foundation::HWND,
        pub process: u32,
        pub thread: u32,
    }
}

#[derive(Default)]
struct Inbox(Mutex<Option<&'static str>>);

impl Inbox {
    fn stopped(&self) -> bool {
        self.0.lock().unwrap().is_some()
    }

    fn stop(&self, reason: &'static str) {
        self.0.lock().unwrap().get_or_insert(reason);
    }
}

mod audio {
    include!("../../../modules/schema/src/local/install/window-capture/audio.rs");
    use std::{sync::mpsc, time::Duration};
    use windows::{core::w, Win32::UI::WindowsAndMessaging::*};

    struct Window(Selection);

    impl Window {
        fn create() -> Result<Self> {
            unsafe {
                let hwnd = CreateWindowExW(
                    Default::default(),
                    w!("STATIC"),
                    w!(""),
                    Default::default(),
                    0,
                    0,
                    0,
                    0,
                    Some(HWND_MESSAGE),
                    None,
                    None,
                    None,
                )?;
                let mut process = 0;
                let thread = GetWindowThreadProcessId(hwnd, Some(&mut process));
                assert_eq!(process, std::process::id());
                Ok(Self(Selection {
                    hwnd,
                    thread,
                    process,
                }))
            }
        }
    }

    impl Drop for Window {
        fn drop(&mut self) {
            unsafe { DestroyWindow(self.0.hwnd) }.unwrap();
        }
    }

    #[test]
    #[ignore = "requires Windows process loopback"]
    fn process_loopback_stops_with_the_stream() -> Result<()> {
        let mut window = Window::create()?;
        let inbox = Arc::new(Inbox::default());
        window.0.process += 1;
        assert!(start_with(&window.0, &inbox, probe(), |_, _| Err(Error::empty())).is_err());
        window.0.process = std::process::id();
        window.0.thread += 1;
        assert!(start(&window.0, &inbox, probe()).is_err());
        window.0.thread -= 1;
        let (tx, rx) = mpsc::channel();
        let worker = start(&window.0, &inbox, move |sample| {
            let _ = tx.send(sample.capture_time);
        })?;
        let mut last = 0;
        for _ in 0..10 {
            let time = rx.recv_timeout(Duration::from_secs(15)).unwrap();
            assert!(time >= last);
            last = time;
        }
        inbox.stop("stopped");
        drop(worker);
        assert_eq!(Arc::strong_count(&inbox), 1);
        assert_eq!(*inbox.0.lock().unwrap(), Some("stopped"));
        Ok(())
    }

    #[test]
    #[ignore = "runs with the Windows loopback probes"]
    fn activation_failure_ends_the_stream() -> Result<()> {
        let window = Window::create()?;
        let inbox = Arc::new(Inbox::default());
        let worker = start_with(&window.0, &inbox, probe(), |_, _| Err(Error::empty()))?;
        drop(worker);
        assert_eq!(*inbox.0.lock().unwrap(), Some("audio-unavailable"));
        Ok(())
    }

    #[test]
    #[ignore = "runs with the Windows loopback probes"]
    fn closing_during_activation_ends_the_stream_as_window_closed() -> Result<()> {
        let window = Window::create()?;
        let inbox = Arc::new(Inbox::default());
        let (tx, rx) = mpsc::channel();
        let (ready, activated) = mpsc::channel();
        let worker = start_with(&window.0, &inbox, probe(), move |process, stop| {
            let client = activate(process, stop)?;
            ready.send(()).unwrap();
            rx.recv_timeout(Duration::from_secs(15)).unwrap();
            Ok(client)
        })?;
        activated.recv_timeout(Duration::from_secs(15)).unwrap();
        drop(window);
        tx.send(()).unwrap();
        drop(worker);
        assert_eq!(*inbox.0.lock().unwrap(), Some("window-closed"));
        Ok(())
    }

    #[implement(IAudioCaptureClient)]
    struct Packet(u32, u32, usize, mpsc::Sender<u32>);

    impl IAudioCaptureClient_Impl for Packet_Impl {
        fn GetNextPacketSize(&self) -> Result<u32> {
            Ok(self.0)
        }

        fn GetBuffer(
            &self,
            data: *mut *mut u8,
            count: *mut u32,
            flags: *mut u32,
            _: *mut u64,
            _: *mut u64,
        ) -> Result<()> {
            unsafe {
                *count = self.0;
                *flags = self.1;
                *data = self.2 as _;
            }
            Ok(())
        }

        fn ReleaseBuffer(&self, count: u32) -> Result<()> {
            self.3.send(count).map_err(|_| Error::empty())
        }
    }

    #[test]
    #[ignore = "runs with the Windows loopback probes"]
    fn empty_silent_and_invalid_packets_are_released() {
        let silent = AUDCLNT_BUFFERFLAGS_SILENT.0 as u32;
        for (count, flags, address, ok) in [
            (0, 0, 0, true),
            (1, silent, 0, true),
            (1, 0, 0, false),
            (1, 0, 1, false),
        ] {
            let (tx, rx) = mpsc::channel();
            let reader = IAudioCaptureClient::from(Packet(count, flags, address, tx));
            let mut seen = false;
            let mut packets = Packets::new(|sample: Sample<'_>| {
                seen = matches!(sample.frames, Frames::Silence(1))
            });
            assert_eq!(read(&reader, &Inbox::default(), &mut packets).is_ok(), ok);
            assert_eq!(rx.try_recv(), Ok(count));
            assert_eq!(seen, flags == silent);
        }
    }
}
