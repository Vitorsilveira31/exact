//! Convert the borrowed part of the capture surface on the capture device.
use super::{WindowFrame, HEIGHT, WIDTH};
use std::mem::ManuallyDrop;
use windows::{
    core::{Error, Interface, Result},
    Win32::{
        Foundation::RECT,
        Graphics::{Direct3D11::*, Dxgi::Common::*},
        Media::MediaFoundation::{IMFDXGIBuffer, IMFSample},
    },
};

pub(super) struct Converter {
    video: ID3D11VideoDevice,
    source: ID3D11Texture2D,
    input: ID3D11VideoProcessorInputView,
    draw: ID3D11DeviceContext,
    context: ID3D11VideoContext,
    size: (u32, u32),
    formats: ID3D11VideoProcessorEnumerator,
    processor: ID3D11VideoProcessor,
}

impl Converter {
    unsafe fn new(device: &ID3D11Device, size: (u32, u32)) -> Result<Self> {
        let video: ID3D11VideoDevice = device.cast()?;
        let draw = device.GetImmediateContext()?;
        let context: ID3D11VideoContext = draw.cast()?;
        let rate = DXGI_RATIONAL {
            Numerator: 60,
            Denominator: 1,
        };
        let formats =
            video.CreateVideoProcessorEnumerator(&D3D11_VIDEO_PROCESSOR_CONTENT_DESC {
                InputFrameFormat: D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE,
                InputFrameRate: rate,
                InputWidth: size.0,
                InputHeight: size.1,
                OutputFrameRate: rate,
                OutputWidth: WIDTH,
                OutputHeight: HEIGHT,
                Usage: D3D11_VIDEO_USAGE_PLAYBACK_NORMAL,
            })?;
        let processor = video.CreateVideoProcessor(&formats, 0)?;
        context.VideoProcessorSetStreamAutoProcessingMode(&processor, 0, false);
        context.VideoProcessorSetStreamFrameFormat(
            &processor,
            0,
            D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE,
        );
        context.VideoProcessorSetOutputBackgroundColor(
            &processor,
            false,
            &D3D11_VIDEO_COLOR::default(),
        );
        let colors: ID3D11VideoContext1 = context.cast()?;
        colors.VideoProcessorSetStreamColorSpace1(
            &processor,
            0,
            DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709,
        );
        colors.VideoProcessorSetOutputColorSpace1(
            &processor,
            DXGI_COLOR_SPACE_YCBCR_STUDIO_G22_LEFT_P709,
        );
        let dest = fit(size.0 as i32, size.1 as i32);
        context.VideoProcessorSetStreamDestRect(&processor, 0, true, Some(&dest));

        // A shader-only texture cannot be a video processor input. Reuse one
        // view sized to the valid pixels, even when the capture pool is larger.
        let mut source = None;
        device.CreateTexture2D(
            &D3D11_TEXTURE2D_DESC {
                Width: size.0,
                Height: size.1,
                ArraySize: 1,
                MipLevels: 1,
                Format: DXGI_FORMAT_B8G8R8A8_UNORM,
                SampleDesc: DXGI_SAMPLE_DESC {
                    Count: 1,
                    Quality: 0,
                },
                ..Default::default()
            },
            None,
            Some(&mut source),
        )?;
        let source = source.ok_or_else(Error::empty)?;
        let mut input = None;
        video.CreateVideoProcessorInputView(
            &source,
            &formats,
            &D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC {
                ViewDimension: D3D11_VPIV_DIMENSION_TEXTURE2D,
                ..Default::default()
            },
            Some(&mut input),
        )?;
        let input = input.ok_or_else(Error::empty)?;
        Ok(Self {
            video,
            context,
            size,
            formats,
            processor,
            draw,
            source,
            input,
        })
    }

    pub(super) unsafe fn convert(
        cached: &mut Option<Self>,
        frame: &WindowFrame<'_>,
        sample: &IMFSample,
    ) -> Result<()> {
        let src = frame.valid_rect;
        let size = ((src.right - src.left) as u32, (src.bottom - src.top) as u32);
        if cached.as_ref().is_none_or(|c| c.size != size) {
            *cached = Some(Self::new(&frame.texture.GetDevice()?, size)?);
        }
        let this = cached.as_ref().unwrap();
        let region = D3D11_BOX {
            left: src.left as u32,
            top: src.top as u32,
            right: src.right as u32,
            bottom: src.bottom as u32,
            front: 0,
            back: 1,
        };
        this.draw
            .CopySubresourceRegion(&this.source, 0, 0, 0, 0, frame.texture, 0, Some(&region));
        let buffer: IMFDXGIBuffer = sample.GetBufferByIndex(0)?.cast()?;
        let mut texture = None;
        buffer.GetResource(&ID3D11Texture2D::IID, &raw mut texture as *mut _ as _)?;
        let texture: ID3D11Texture2D = texture.ok_or_else(Error::empty)?;
        let mut output = None;
        this.video.CreateVideoProcessorOutputView(
            &texture,
            &this.formats,
            &D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC {
                ViewDimension: D3D11_VPOV_DIMENSION_TEXTURE2D,
                ..Default::default()
            },
            Some(&mut output),
        )?;
        let output = output.ok_or_else(Error::empty)?;
        let mut stream = D3D11_VIDEO_PROCESSOR_STREAM {
            Enable: true.into(),
            pInputSurface: ManuallyDrop::new(Some(this.input.clone())),
            ..Default::default()
        };
        let result = this.context.VideoProcessorBlt(
            &this.processor,
            &output,
            0,
            std::slice::from_ref(&stream),
        );
        ManuallyDrop::drop(&mut stream.pInputSurface);
        result
    }
}

// NV12 shares a chroma sample between four pixels.
fn fit(width: i32, height: i32) -> RECT {
    let scale = (WIDTH as f64 / width as f64).min(HEIGHT as f64 / height as f64);
    let even = |n| ((n as f64 * scale).round() as i32 & !1).max(2);
    let (w, h) = (even(width), even(height));
    let left = ((WIDTH as i32 - w) / 2) & !1;
    let top = ((HEIGHT as i32 - h) / 2) & !1;
    RECT {
        left,
        top,
        right: left + w,
        bottom: top + h,
    }
}
