//! Encode generated textures without opening a window or requesting screen access.
#![cfg(windows)]
mod encoder {
    include!("../../../modules/schema/src/local/install/window-capture/encoder.rs");

    pub(super) fn pool(encoder: &WindowEncoder) -> Result<IMFVideoSampleAllocatorCallback> {
        encoder.allocator.cast()
    }
}
#[path = "../../../modules/schema/src/local/install/window-capture/frame.rs"]
mod frame;
#[path = "../../../modules/schema/src/local/install/window-capture/queue.rs"]
mod queue;

use encoder::{Sample, WindowEncoder};
use frame::{Slots, WindowFrame, WindowFrameConsumer};
use std::{
    io::Write,
    process::{Command, Stdio},
    sync::mpsc,
    time::Duration,
};
use windows::{
    core::{Interface, Result},
    Foundation::TimeSpan,
    Win32::{
        Foundation::RECT,
        Graphics::{Direct3D::*, Direct3D11::*, Dxgi::Common::DXGI_FORMAT_B8G8R8A8_UNORM},
        System::WinRT::{RoInitialize, RoUninitialize, RO_INIT_MULTITHREADED},
    },
};

struct Apartment;
impl Drop for Apartment {
    fn drop(&mut self) {
        unsafe { RoUninitialize() }
    }
}

fn device(driver: D3D_DRIVER_TYPE) -> Result<(Apartment, ID3D11Device)> {
    unsafe {
        RoInitialize(RO_INIT_MULTITHREADED)?;
        let apartment = Apartment;
        let mut device = None;
        D3D11CreateDevice(
            None,
            driver,
            Default::default(),
            D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            None,
            D3D11_SDK_VERSION,
            Some(&mut device),
            None,
            None,
        )?;
        let device = device.unwrap();
        let threads: ID3D11Multithread = device.GetImmediateContext()?.cast()?;
        let _ = threads.SetMultithreadProtected(true);
        Ok((apartment, device))
    }
}

#[test]
fn software_device_cannot_start_a_hardware_encoder() -> Result<()> {
    let (_apartment, device) = device(D3D_DRIVER_TYPE_WARP)?;
    assert!(WindowEncoder::start(&device, |_| {}).is_err());
    Ok(())
}

fn texture(device: &ID3D11Device, width: u32, height: u32) -> Result<ID3D11Texture2D> {
    let mut desc = D3D11_TEXTURE2D_DESC {
        Width: width,
        Height: height,
        MipLevels: 1,
        ArraySize: 1,
        Format: DXGI_FORMAT_B8G8R8A8_UNORM,
        BindFlags: D3D11_BIND_SHADER_RESOURCE.0 as u32,
        ..Default::default()
    };
    desc.SampleDesc.Count = 1;
    // Bright green outside the content makes a read past valid_rect visible.
    let mut pixels = vec![0xff00ff00u32; (width * height) as usize];
    for y in 0..height {
        let row = (width * y) as usize;
        pixels[row..row + width as usize - 64].fill(if y < height / 2 {
            0xffffffff
        } else {
            0xffff0000
        });
    }
    let data = D3D11_SUBRESOURCE_DATA {
        pSysMem: pixels.as_ptr().cast(),
        SysMemPitch: width * 4,
        SysMemSlicePitch: 0,
    };
    let mut texture = None;
    unsafe { device.CreateTexture2D(&desc, Some(&data), Some(&mut texture))? };
    Ok(texture.unwrap())
}

fn submit(
    encoder: &mut WindowEncoder,
    slots: &mut Slots,
    image: &ID3D11Texture2D,
    time: i64,
) -> Result<()> {
    let mut desc = D3D11_TEXTURE2D_DESC::default();
    unsafe { image.GetDesc(&mut desc) };
    let mut frame = WindowFrame {
        capture_time: TimeSpan { Duration: time },
        pixel_format: desc.Format,
        valid_rect: RECT {
            right: desc.Width as i32 - 64,
            bottom: desc.Height as i32,
            ..Default::default()
        },
        texture: image,
        slots,
    };
    let _a = frame.keep()?.unwrap();
    let _b = frame.keep()?.unwrap();
    assert!(frame.keep()?.is_none());
    encoder.consume(frame)
}

#[test]
#[ignore = "requires hardware HEVC encoding and ffmpeg on PATH"]
fn decode_a_requested_keyframe_during_capture() -> Result<()> {
    let (_apartment, device) = device(D3D_DRIVER_TYPE_HARDWARE)?;
    let square = texture(&device, 320, 256)?;
    let wide = texture(&device, 576, 256)?;
    let mut slots = Slots::default();
    let (send, samples) = mpsc::channel::<Sample>();
    let mut encoder = WindowEncoder::start(&device, move |sample| send.send(sample).unwrap())?;
    let pool = encoder::pool(&encoder)?;
    let free = unsafe { pool.GetFreeSampleCount()? };
    assert_eq!(free, 8);

    let receive = |expected| {
        let sample = samples.recv_timeout(Duration::from_secs(5)).unwrap();
        assert_eq!(sample.time.Duration, expected);
        assert!(!sample.config.is_empty() && !sample.data.is_empty());
        sample
    };
    let time = |i: i64| 12_345_000_000 + i * 10_000_000 / 60;
    for i in 0..4 {
        submit(&mut encoder, &mut slots, &square, time(i))?;
        let sample = receive(time(i));
        assert_eq!(sample.dropped, 0);
        if i == 0 {
            assert!(sample.is_key_frame);
        }
    }
    encoder.request_key_frame();
    submit(&mut encoder, &mut slots, &square, time(3))?;
    assert_eq!(encoder.dropped(), 1);
    submit(&mut encoder, &mut slots, &square, time(4))?;
    let key = receive(time(4));
    assert!(key.is_key_frame);
    assert_eq!(key.dropped, 1);

    submit(&mut encoder, &mut slots, &wide, time(5))?;
    let next = receive(time(5));
    let mut decoder = Command::new("ffmpeg")
        .args([
            "-v",
            "error",
            "-xerror",
            "-f",
            "hevc",
            "-i",
            "pipe:0",
            "-vf",
            "scale=32:18:flags=neighbor",
            "-pix_fmt",
            "rgb24",
            "-f",
            "rawvideo",
            "pipe:1",
        ])
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .spawn()
        .unwrap();
    let input = decoder.stdin.as_mut().unwrap();
    let written = input
        .write_all(&key.config)
        .and_then(|_| input.write_all(&key.data))
        .and_then(|_| input.write_all(&next.data));
    let submitted = submit(&mut encoder, &mut slots, &wide, time(6));
    let decoded = decoder.wait_with_output().unwrap();
    written.unwrap();
    submitted?;
    assert!(decoded.status.success());
    assert_eq!(decoded.stdout.len(), 2 * 32 * 18 * 3);
    let pixel = |frame: usize, x: usize, y: usize| {
        let offset = ((frame * 18 + y) * 32 + x) * 3;
        &decoded.stdout[offset..offset + 3]
    };
    for i in 0..2 {
        assert!(pixel(i, 16, 5).iter().all(|&c| c > 220));
        let red = pixel(i, 16, 12);
        assert!(red[0] > 220 && red[1] < 30 && red[2] < 30);
    }
    assert!(pixel(0, 2, 5).iter().all(|&c| c < 20));
    assert!(pixel(0, 24, 5).iter().all(|&c| c > 220));
    assert!(pixel(1, 2, 5).iter().all(|&c| c > 220));
    assert!(pixel(1, 16, 0).iter().all(|&c| c < 20));
    assert_eq!(receive(time(6)).dropped, 1);
    submit(&mut encoder, &mut slots, &wide, time(7))?;
    encoder.finish()?;
    assert_eq!(receive(time(7)).dropped, 1);
    assert!(matches!(
        samples.try_recv(),
        Err(mpsc::TryRecvError::Disconnected)
    ));
    assert_eq!(unsafe { pool.GetFreeSampleCount()? }, free);
    Ok(())
}

#[test]
#[ignore = "requires hardware HEVC encoding"]
fn a_stalled_receiver_bounds_input_and_stop_drains_the_queue() -> Result<()> {
    let (_apt, device) = device(D3D_DRIVER_TYPE_HARDWARE)?;
    let image = texture(&device, 320, 256)?;
    let mut slots = Slots::default();
    let (send, received) = mpsc::channel();
    let (resume, wait) = mpsc::channel();
    let mut encoder = WindowEncoder::start(&device, move |sample| {
        let time = sample.time.Duration;
        send.send((time, sample.is_key_frame)).unwrap();
        if time == 0 {
            wait.recv_timeout(Duration::from_secs(10)).unwrap();
        }
    })?;
    submit(&mut encoder, &mut slots, &image, 0)?;
    assert_eq!(
        received.recv_timeout(Duration::from_secs(5)).unwrap(),
        (0, true)
    );
    for i in 1..=12 {
        if i == 3 {
            encoder.request_key_frame();
        }
        submit(&mut encoder, &mut slots, &image, i * 166_667)?;
    }
    let dropped = encoder.dropped();
    resume.send(()).unwrap();
    assert_eq!(encoder.stop()?, dropped);
    assert_eq!(dropped, 5);
    let rest: Vec<_> = received.into_iter().collect();
    assert_eq!(rest.len(), 7);
    for (i, (time, key)) in rest.into_iter().enumerate() {
        assert_eq!(time, (i as i64 + 1) * 166_667);
        if i == 2 {
            assert!(key);
        }
    }
    Ok(())
}
