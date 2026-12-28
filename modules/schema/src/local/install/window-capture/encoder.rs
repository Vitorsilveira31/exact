// Hardware HEVC on the same adapter as the borrowed window textures.
use super::frame::{WindowFrame, WindowFrameConsumer};
use std::{
    collections::VecDeque,
    mem::ManuallyDrop,
    sync::{mpsc, Arc, Mutex},
    thread,
    time::Duration,
};
use windows::{
    core::{AgileReference, Error, IUnknown, Interface, Result, GUID},
    Foundation::TimeSpan,
    Win32::{
        Foundation::{E_FAIL, E_UNEXPECTED},
        Graphics::{Direct3D11::*, Dxgi::IDXGIDevice},
        Media::MediaFoundation::*,
        System::{
            Com::CoTaskMemFree,
            WinRT::{RoInitialize, RoUninitialize, RO_INIT_MULTITHREADED},
        },
    },
};

#[path = "encoding.rs"]
mod encoding;
use encoding::{Frames, Worker, LIMIT};

#[path = "nv12.rs"]
mod nv12;

const WIDTH: u32 = 1920;
const HEIGHT: u32 = 1080;

pub struct Sample {
    pub data: Vec<u8>,
    pub config: Arc<[u8]>,
    pub time: TimeSpan,
    pub is_key_frame: bool,
    pub dropped: u64,
}

struct Foundation;
impl Drop for Foundation {
    fn drop(&mut self) {
        unsafe {
            let _ = MFShutdown();
        }
    }
}

struct Hardware(IMFActivate);
impl Drop for Hardware {
    fn drop(&mut self) {
        unsafe {
            let _ = self.0.ShutdownObject();
        }
    }
}

unsafe fn hardware(device: &ID3D11Device) -> Result<Hardware> {
    let adapter = device
        .cast::<IDXGIDevice>()?
        .GetAdapter()?
        .GetDesc()?
        .AdapterLuid;
    let mut attributes = None;
    MFCreateAttributes(&mut attributes, 1)?;
    let attributes = attributes.ok_or_else(Error::empty)?;
    let mut luid = [0; 8];
    luid[..4].copy_from_slice(&adapter.LowPart.to_le_bytes());
    luid[4..].copy_from_slice(&adapter.HighPart.to_le_bytes());
    attributes.SetBlob(&MFT_ENUM_ADAPTER_LUID, &luid)?;
    let video = |subtype| MFT_REGISTER_TYPE_INFO {
        guidMajorType: MFMediaType_Video,
        guidSubtype: subtype,
    };
    let mut list = std::ptr::null_mut();
    let mut count = 0;
    MFTEnum2(
        MFT_CATEGORY_VIDEO_ENCODER,
        MFT_ENUM_FLAG_HARDWARE | MFT_ENUM_FLAG_SORTANDFILTER,
        Some(&video(MFVideoFormat_NV12)),
        Some(&video(MFVideoFormat_HEVC)),
        &attributes,
        &mut list,
        &mut count,
    )?;
    // MFTEnum2 transfers one reference for each match and a task-allocated array.
    let mut choice = None;
    for index in 0..count as usize {
        choice = choice.or(list.add(index).read());
    }
    CoTaskMemFree(Some(list.cast()));
    choice.map(Hardware).ok_or_else(|| {
        Error::new(
            MF_E_TOPO_CODEC_NOT_FOUND,
            "No hardware HEVC encoder on the capture adapter",
        )
    })
}

unsafe fn format(subtype: GUID) -> Result<IMFMediaType> {
    let media = MFCreateMediaType()?;
    media.SetGUID(&MF_MT_MAJOR_TYPE, &MFMediaType_Video)?;
    media.SetGUID(&MF_MT_SUBTYPE, &subtype)?;
    media.SetUINT64(
        &MF_MT_FRAME_SIZE,
        (u64::from(WIDTH) << 32) | u64::from(HEIGHT),
    )?;
    media.SetUINT64(&MF_MT_FRAME_RATE, (60 << 32) | 1)?;
    media.SetUINT64(&MF_MT_PIXEL_ASPECT_RATIO, (1 << 32) | 1)?;
    media.SetUINT32(&MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive.0 as _)?;
    media.SetUINT32(&MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709.0 as _)?;
    media.SetUINT32(&MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709.0 as _)?;
    media.SetUINT32(&MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709.0 as _)?;
    media.SetUINT32(&MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235.0 as _)?;
    Ok(media)
}

unsafe fn configure(
    transform: &IMFTransform,
    device: &ID3D11Device,
) -> Result<IMFVideoSampleAllocatorEx> {
    let attributes = transform.GetAttributes()?;
    attributes.SetUINT32(&MF_TRANSFORM_ASYNC_UNLOCK, 1)?;
    let mut token = 0;
    let mut manager = None;
    MFCreateDXGIDeviceManager(&mut token, &mut manager)?;
    let manager = manager.ok_or_else(Error::empty)?;
    manager.ResetDevice(device, token)?;
    transform.ProcessMessage(MFT_MESSAGE_SET_D3D_MANAGER, manager.as_raw() as usize)?;
    let codec: ICodecAPI = transform.cast()?;
    codec.SetValue(&CODECAPI_AVLowLatencyMode, &true.into())?;
    let output = format(MFVideoFormat_HEVC)?;
    output.SetUINT32(&MF_MT_AVG_BITRATE, 12_000_000)?;
    output.SetUINT32(&MF_MT_MPEG2_PROFILE, eAVEncH265VProfile_Main_420_8.0 as _)?;
    transform.SetOutputType(0, &output, 0)?;
    let input = format(MFVideoFormat_NV12)?;
    transform.SetInputType(0, &input, 0)?;
    let mut allocator = None;
    MFCreateVideoSampleAllocatorEx(
        &IMFVideoSampleAllocatorEx::IID,
        &raw mut allocator as *mut _ as _,
    )?;
    let allocator: IMFVideoSampleAllocatorEx = allocator.ok_or_else(Error::empty)?;
    allocator.SetDirectXManager(&manager)?;
    let mut options = None;
    MFCreateAttributes(&mut options, 1)?;
    let options = options.ok_or_else(Error::empty)?;
    options.SetUINT32(&MF_SA_D3D11_BINDFLAGS, D3D11_BIND_RENDER_TARGET.0 as u32)?;
    allocator.InitializeSampleAllocatorEx(LIMIT as u32, LIMIT as u32, &options, &input)?;
    transform.ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0)?;
    transform.ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0)?;
    Ok(allocator)
}

#[derive(Default)]
struct Progress {
    requests: usize,
    waiting: VecDeque<(AgileReference<IUnknown>, bool)>,
    frames: Frames,
    closing: bool,
}

impl Progress {
    // A request and its frame can arrive in either order. Only converted
    // samples wait here. The frame pool can reuse the source immediately.
    unsafe fn submit(
        &mut self,
        transform: &IMFTransform,
        sample: &IMFSample,
        key: bool,
    ) -> Result<()> {
        if self.requests == 0 {
            // The allocator's IMFSample has no registered proxy. Transfer
            // its identity and query for the sample on the receiving thread.
            self.waiting
                .push_back((AgileReference::new(&sample.cast()?)?, key));
        } else {
            self.requests -= 1;
            process(transform, sample, key)?;
        }
        Ok(())
    }

    unsafe fn request(&mut self, transform: &IMFTransform) -> Result<()> {
        if let Some((sample, key)) = self.waiting.pop_front() {
            process(transform, &sample.resolve()?.cast()?, key)?;
            if self.closing && self.waiting.is_empty() {
                drain(transform)?;
            }
        } else {
            self.requests += 1;
        }
        Ok(())
    }
}

unsafe fn process(transform: &IMFTransform, sample: &IMFSample, key: bool) -> Result<()> {
    if key {
        transform
            .cast::<ICodecAPI>()?
            .SetValue(&CODECAPI_AVEncVideoForceKeyFrame, &1u32.into())?;
    }
    transform.ProcessInput(0, sample, 0)
}

unsafe fn drain(transform: &IMFTransform) -> Result<()> {
    transform.ProcessMessage(MFT_MESSAGE_NOTIFY_END_OF_STREAM, 0)?;
    transform.ProcessMessage(MFT_MESSAGE_COMMAND_DRAIN, 0)
}

pub struct WindowEncoder {
    transform: IMFTransform,
    allocator: IMFVideoSampleAllocatorEx,
    converter: Option<nv12::Converter>,
    progress: Arc<Mutex<Progress>>,
    force: bool,
    last: Option<i64>,
    worker: Worker<Error>,
    hardware: Option<Hardware>,
    _foundation: Foundation,
}

impl WindowEncoder {
    pub fn start(
        device: &ID3D11Device,
        output: impl FnMut(Sample) + Send + 'static,
    ) -> Result<Self> {
        // The capture worker is in the MTA and protects the immediate context.
        let (foundation, hardware, transform, allocator) = unsafe {
            MFStartup(MF_VERSION, MFSTARTUP_LITE)?;
            let foundation = Foundation;
            let hardware = hardware(device)?;
            let transform: IMFTransform = hardware.0.ActivateObject()?;
            let allocator = configure(&transform, device)?;
            (foundation, hardware, transform, allocator)
        };
        let reference = AgileReference::new(&transform)?;
        let progress = Arc::new(Mutex::new(Progress::default()));
        let receiving = progress.clone();
        let (send, ready) = mpsc::channel();
        let (finished, done) = mpsc::channel();
        let worker = thread::Builder::new()
            .spawn(move || {
                unsafe {
                    RoInitialize(RO_INIT_MULTITHREADED)?;
                }
                let result = reference
                    .resolve()
                    .and_then(|mft| unsafe { receive(&mft, receiving, send, output) });
                drop(reference);
                unsafe {
                    RoUninitialize();
                }
                let _ = finished.send(());
                result
            })
            .map_err(|_| Error::from(E_FAIL))?;
        let mut encoder = Self {
            transform,
            allocator,
            converter: None,
            progress,
            force: false,
            last: None,
            worker: Worker {
                handle: Some(worker),
                done,
            },
            hardware: Some(hardware),
            _foundation: foundation,
        };
        if ready.recv_timeout(Duration::from_secs(5)).is_err() {
            encoder.cancel();
            encoder.worker.join(E_FAIL.into())?;
            return Err(MF_E_HW_MFT_FAILED_START_STREAMING.into());
        }
        Ok(encoder)
    }

    pub fn request_key_frame(&mut self) {
        self.force = true;
    }

    pub fn dropped(&self) -> u64 {
        self.progress.lock().unwrap().frames.dropped
    }

    pub fn stop(mut self) -> Result<u64> {
        {
            let mut state = self.progress.lock().unwrap();
            state.closing = true;
            if state.waiting.is_empty() {
                unsafe {
                    drain(&self.transform)?;
                }
            }
        }
        // On timeout Drop cancels the transform and joins the worker.
        self.worker.finish(Duration::from_secs(5), E_FAIL.into())?;
        unsafe {
            self.transform
                .ProcessMessage(MFT_MESSAGE_NOTIFY_END_STREAMING, 0)?;
        }
        let state = self.progress.lock().unwrap();
        Ok(state.frames.dropped + state.frames.pending.len() as u64)
    }

    fn cancel(&mut self) {
        // Shutting down the transform wakes a worker blocked in GetEvent.
        self.hardware.take();
    }
}

impl Drop for WindowEncoder {
    fn drop(&mut self) {
        if self.worker.handle.is_some() {
            self.cancel();
            let _ = self.worker.join(E_FAIL.into());
        }
    }
}

impl WindowFrameConsumer for WindowEncoder {
    fn finish(self) -> Result<()> {
        self.stop().map(|_| ())
    }

    fn consume(&mut self, frame: WindowFrame<'_>) -> Result<()> {
        if self
            .worker
            .handle
            .as_ref()
            .is_none_or(|worker| worker.is_finished())
        {
            self.worker.join(E_FAIL.into())?;
            return Err(MF_E_SHUTDOWN.into());
        }
        let time = frame.capture_time.Duration;
        if !self.progress.lock().unwrap().frames.admit(time, self.last) {
            return Ok(());
        }
        unsafe {
            let sample = match self.allocator.AllocateSample() {
                Err(e) if e.code() == MF_E_SAMPLEALLOCATOR_EMPTY => {
                    self.progress.lock().unwrap().frames.dropped += 1;
                    return Ok(());
                }
                result => result?,
            };
            nv12::Converter::convert(&mut self.converter, &frame, &sample)?;
            sample.SetSampleTime(time)?;
            sample.SetSampleDuration(10_000_000 / 60)?;
            let mut state = self.progress.lock().unwrap();
            state.submit(&self.transform, &sample, self.force)?;
            state.frames.pending.push_back(time);
        }
        self.last = Some(time);
        self.force = false;
        Ok(())
    }
}

unsafe fn receive(
    transform: &IMFTransform,
    progress: Arc<Mutex<Progress>>,
    ready: mpsc::Sender<()>,
    mut output: impl FnMut(Sample),
) -> Result<()> {
    let events: IMFMediaEventGenerator = transform.cast()?;
    let mut started = Some(ready);
    let mut config: Arc<[u8]> = Arc::default();
    loop {
        let event = events.GetEvent(Default::default())?;
        event.GetStatus()?.ok()?;
        let kind = MF_EVENT_TYPE(event.GetType()? as i32);
        if kind == METransformNeedInput {
            progress.lock().unwrap().request(transform)?;
            if let Some(sender) = started.take() {
                let _ = sender.send(());
            }
        } else if kind == METransformHaveOutput {
            let sample = read(transform)?;
            let time = sample.GetSampleTime()?;
            let key = sample.GetUINT32(&MFSampleExtension_CleanPoint).unwrap_or(0) != 0;
            if config.is_empty() || key {
                let format = transform.GetOutputCurrentType(0)?;
                let size = format.GetBlobSize(&MF_MT_MPEG_SEQUENCE_HEADER)?;
                if size == 0 {
                    return Err(MF_E_INVALIDMEDIATYPE.into());
                }
                let mut header = vec![0; size as usize];
                format.GetBlob(&MF_MT_MPEG_SEQUENCE_HEADER, &mut header, None)?;
                config = header.into();
            }
            let buffer = sample.ConvertToContiguousBuffer()?;
            let mut bytes = std::ptr::null_mut();
            let mut len = 0;
            buffer.Lock(&mut bytes, None, Some(&mut len))?;
            if len == 0 || bytes.is_null() {
                buffer.Unlock()?;
                return Err(E_UNEXPECTED.into());
            }
            let data = std::slice::from_raw_parts(bytes, len as usize).to_vec();
            buffer.Unlock()?;
            let dropped = progress
                .lock()
                .unwrap()
                .frames
                .output(time)
                .ok_or(E_UNEXPECTED)?;
            output(Sample {
                data,
                config: config.clone(),
                time: TimeSpan { Duration: time },
                is_key_frame: key,
                dropped,
            });
            // The callback holds one of the eight in-flight frames until it returns.
            progress.lock().unwrap().frames.pending.pop_front();
        } else if kind == METransformDrainComplete {
            return Ok(());
        }
    }
}

unsafe fn read(transform: &IMFTransform) -> Result<IMFSample> {
    let info = transform.GetOutputStreamInfo(0)?;
    let mut out = MFT_OUTPUT_DATA_BUFFER::default();
    if info.dwFlags
        & (MFT_OUTPUT_STREAM_PROVIDES_SAMPLES.0 | MFT_OUTPUT_STREAM_CAN_PROVIDE_SAMPLES.0) as u32
        == 0
    {
        let sample = MFCreateSample()?;
        sample.AddBuffer(&MFCreateAlignedMemoryBuffer(
            info.cbSize,
            info.cbAlignment.saturating_sub(1),
        )?)?;
        out.pSample = ManuallyDrop::new(Some(sample));
    }
    let result = transform.ProcessOutput(0, std::slice::from_mut(&mut out), &mut 0);
    ManuallyDrop::drop(&mut out.pEvents);
    let sample = ManuallyDrop::take(&mut out.pSample);
    result?;
    sample.ok_or_else(Error::empty)
}
