// WASAPI loopback for the process selected in the window picker and its children.
use super::{apartment, picker::Selection, Inbox};
use std::{
    mem::ManuallyDrop,
    os::windows::io::{AsRawHandle, FromRawHandle, OwnedHandle},
    panic::{catch_unwind, AssertUnwindSafe},
    sync::Arc,
    thread,
};
use windows::{
    core::{implement, Error, Interface, Ref, Result, HRESULT},
    Win32::{
        Foundation::{HANDLE, HWND, WAIT_OBJECT_0},
        Media::Audio::*,
        System::{
            Com::{StructuredStorage::PROPVARIANT, BLOB},
            Threading::{
                CreateEventW, SetEvent, WaitForMultipleObjects, WaitForSingleObject, INFINITE,
            },
            Variant::VT_BLOB,
        },
        UI::WindowsAndMessaging::{GetWindowThreadProcessId, IsWindow},
    },
};

#[path = "packet.rs"]
mod packet;
use packet::Packets;
pub use packet::{Frames, Sample};

const RATE: u32 = 48_000;

pub(super) fn probe() -> impl FnMut(Sample<'_>) {
    let mut first = true;
    move |sample| {
        if first {
            first = false;
            let count = match sample.frames {
                Frames::Pcm(data) => data.len(),
                Frames::Silence(count) => count as usize,
            };
            eprintln!(
                "Window audio at {} ticks, {count} frames, discontinuity: {}",
                sample.capture_time, sample.discontinuity
            );
        }
    }
}

struct Event(OwnedHandle);

impl Event {
    fn new() -> Result<Self> {
        // SAFETY: a new unnamed auto-reset event belongs to this handle.
        unsafe {
            let handle = CreateEventW(None, false, false, None)?;
            Ok(Self(OwnedHandle::from_raw_handle(handle.0)))
        }
    }

    fn handle(&self) -> HANDLE {
        HANDLE(self.0.as_raw_handle())
    }

    fn signal(&self) -> Result<()> {
        unsafe { SetEvent(self.handle()) }
    }

    fn wait(&self, stop: &Self, timeout: u32) -> Result<bool> {
        // Shutdown wins even if there is another packet.
        let status =
            unsafe { WaitForMultipleObjects(&[stop.handle(), self.handle()], false, timeout) };
        match status {
            WAIT_OBJECT_0 => Ok(false),
            s if s.0 == WAIT_OBJECT_0.0 + 1 => Ok(true),
            _ => Err(Error::empty()),
        }
    }
}

#[implement(IActivateAudioInterfaceCompletionHandler)]
struct Activated(Arc<Event>);

impl IActivateAudioInterfaceCompletionHandler_Impl for Activated_Impl {
    fn ActivateCompleted(&self, _: Ref<IActivateAudioInterfaceAsyncOperation>) -> Result<()> {
        self.0.signal()
    }
}

fn activate(process: u32, stop: &Event) -> Result<Option<IAudioClient>> {
    let mut params = AUDIOCLIENT_ACTIVATION_PARAMS {
        ActivationType: AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK,
        Anonymous: AUDIOCLIENT_ACTIVATION_PARAMS_0 {
            ProcessLoopbackParams: AUDIOCLIENT_PROCESS_LOOPBACK_PARAMS {
                TargetProcessId: process,
                ProcessLoopbackMode: PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE,
            },
        },
    };
    let ready = Arc::new(Event::new()?);
    let handler: IActivateAudioInterfaceCompletionHandler = Activated(ready.clone()).into();
    // SAFETY: the blob borrows stack storage for the call. PROPVARIANT's
    // destructor would free it as a COM allocation. A late completion only
    // signals the handler's own event.
    unsafe {
        let mut input = ManuallyDrop::new(PROPVARIANT::default());
        let value = &mut *input.Anonymous.Anonymous;
        value.vt = VT_BLOB;
        value.Anonymous.blob = BLOB {
            cbSize: size_of_val(&params) as u32,
            pBlobData: (&raw mut params).cast(),
        };
        let operation = ActivateAudioInterfaceAsync(
            VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK,
            &IAudioClient::IID,
            Some(&*input),
            &handler,
        )?;
        if !ready.wait(stop, 10_000)? {
            return Ok(None);
        }
        let mut result = HRESULT::default();
        let mut client = None;
        operation.GetActivateResult(&mut result, &mut client)?;
        result.ok()?;
        client.ok_or_else(Error::empty)?.cast().map(Some)
    }
}

pub(super) struct Worker {
    stop: Arc<Event>,
    thread: Option<thread::JoinHandle<()>>,
}

impl Drop for Worker {
    fn drop(&mut self) {
        let _ = self.stop.signal();
        if let Some(thread) = self.thread.take() {
            let _ = thread.join();
        }
    }
}

pub(super) fn start(
    window: &Selection,
    inbox: &Arc<Inbox>,
    receive: impl FnMut(Sample<'_>) + Send + 'static,
) -> Result<Worker> {
    start_with(window, inbox, receive, activate)
}

pub(super) fn failure(hwnd: HWND) -> &'static str {
    packet::audio_error(unsafe { IsWindow(Some(hwnd)).as_bool() })
}

fn start_with(
    window: &Selection,
    inbox: &Arc<Inbox>,
    receive: impl FnMut(Sample<'_>) + Send + 'static,
    activate: impl FnOnce(u32, &Event) -> Result<Option<IAudioClient>> + Send + 'static,
) -> Result<Worker> {
    let (handle, thread_id, process) = (window.hwnd.0 as isize, window.thread, window.process);
    let selected = move || {
        let mut owner = 0;
        let id = unsafe { GetWindowThreadProcessId(HWND(handle as _), Some(&mut owner)) };
        process != 0 && owner == process && id == thread_id
    };
    if !selected() {
        return Err(Error::empty());
    }
    let inbox = inbox.clone();
    let stop = Arc::new(Event::new()?);
    let cancel = stop.clone();
    let thread = thread::Builder::new()
        .spawn(move || {
            if record(
                || activate(process, &cancel),
                selected,
                &cancel,
                &inbox,
                receive,
            )
            .is_err()
            {
                inbox.stop(failure(HWND(handle as _)));
            }
        })
        .map_err(|_| Error::empty())?;
    Ok(Worker {
        stop,
        thread: Some(thread),
    })
}

fn record(
    activate: impl FnOnce() -> Result<Option<IAudioClient>>,
    selected: impl Fn() -> bool,
    stop: &Event,
    inbox: &Inbox,
    receive: impl FnMut(Sample<'_>),
) -> Result<()> {
    let _apartment = apartment()?;
    let ready = Event::new()?;
    let Some(client) = activate()? else {
        return Ok(());
    };
    // Recheck the original picker row after asynchronous activation.
    if !selected() {
        return Err(Error::empty());
    }
    let format = WAVEFORMATEX {
        wFormatTag: WAVE_FORMAT_PCM as u16,
        nChannels: 2,
        nSamplesPerSec: RATE,
        nAvgBytesPerSec: RATE * 4,
        nBlockAlign: 4,
        wBitsPerSample: 16,
        cbSize: 0,
    };
    // SAFETY: only this MTA worker uses the client. The event outlives it.
    unsafe {
        client.Initialize(
            AUDCLNT_SHAREMODE_SHARED,
            AUDCLNT_STREAMFLAGS_LOOPBACK
                | AUDCLNT_STREAMFLAGS_EVENTCALLBACK
                | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM,
            0,
            0,
            &format,
            None,
        )?;
        client.SetEventHandle(ready.handle())?;
        let reader: IAudioCaptureClient = client.GetService()?;
        if inbox.stopped() {
            return Ok(());
        }
        let mut packets = Packets::new(receive);
        client.Start()?;
        'capture: while ready.wait(stop, INFINITE)? {
            while reader.GetNextPacketSize()? != 0 {
                // A slow consumer can keep a packet waiting even at shutdown.
                if inbox.stopped() || WaitForSingleObject(stop.handle(), 0) == WAIT_OBJECT_0 {
                    break 'capture;
                }
                read(&reader, inbox, &mut packets)?;
            }
        }
        client.Stop()
    }
}

fn read(
    reader: &IAudioCaptureClient,
    inbox: &Inbox,
    packets: &mut Packets<impl FnMut(Sample<'_>)>,
) -> Result<()> {
    let (mut data, mut count, mut flags, mut qpc) = (std::ptr::null_mut(), 0, 0, 0);
    // SAFETY: a nonempty packet is borrowed only until its matching ReleaseBuffer.
    // Silent packets need not supply a readable data pointer.
    unsafe {
        reader.GetBuffer(&mut data, &mut count, &mut flags, None, Some(&mut qpc))?;
        if count == 0 {
            return reader.ReleaseBuffer(0);
        }
        let flagged = |flag: _AUDCLNT_BUFFERFLAGS| flags & flag.0 as u32 != 0;
        let frames = if flagged(AUDCLNT_BUFFERFLAGS_SILENT) {
            Frames::Silence(count)
        } else {
            let pcm = data.cast::<[i16; 2]>();
            if pcm.is_null() || !pcm.is_aligned() {
                reader.ReleaseBuffer(count)?;
                return Err(Error::empty());
            }
            Frames::Pcm(std::slice::from_raw_parts(pcm, count as usize))
        };
        let time = (!flagged(AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR)).then_some(qpc);
        let gap = flagged(AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY);
        if catch_unwind(AssertUnwindSafe(|| {
            packets.lend(time, frames, gap, inbox.stopped())
        }))
        .is_err()
        {
            inbox.stop("failed");
        }
        reader.ReleaseBuffer(count)
    }
}
