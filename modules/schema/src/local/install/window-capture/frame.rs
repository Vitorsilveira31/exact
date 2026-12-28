//! An app replaces FrameProbe with its own preview or encoder.
use super::queue::Failure;
use std::sync::Arc;
use windows::{
    core::{Error, Interface, Result},
    Foundation::TimeSpan,
    Graphics::Capture::Direct3D11CaptureFrame,
    Win32::{
        Foundation::RECT,
        Graphics::{Direct3D11::*, Dxgi::Common::DXGI_FORMAT},
        System::WinRT::Direct3D11::IDirect3DDxgiInterfaceAccess,
    },
};

pub trait WindowFrameConsumer {
    fn consume(&mut self, frame: WindowFrame<'_>) -> Result<()>;
    fn finish(self) -> Result<()>;
}

#[derive(Default)]
pub struct FrameProbe {
    size: (i32, i32),
}

impl WindowFrameConsumer for FrameProbe {
    fn finish(self) -> Result<()> {
        Ok(())
    }

    fn consume(&mut self, frame: WindowFrame<'_>) -> Result<()> {
        let rect = frame.valid_rect;
        if self.size == (rect.right, rect.bottom) {
            return Ok(());
        }
        self.size = (rect.right, rect.bottom);
        eprintln!(
            "Window frame at {} ticks, {} × {} pixels, {:?}",
            frame.capture_time.Duration, rect.right, rect.bottom, frame.pixel_format
        );
        Ok(())
    }
}

pub struct WindowFrame<'a> {
    pub capture_time: TimeSpan,
    pub pixel_format: DXGI_FORMAT,
    pub valid_rect: RECT,
    pub texture: &'a ID3D11Texture2D,
    pub(super) slots: &'a mut Slots,
}

pub struct KeptWindowFrame {
    pub capture_time: TimeSpan,
    pub pixel_format: DXGI_FORMAT,
    pub valid_rect: RECT,
    texture: Arc<ID3D11Texture2D>,
}

const _: fn() = || {
    fn assert_send<T: Send>() {}
    assert_send::<KeptWindowFrame>();
};

impl KeptWindowFrame {
    pub fn texture(&self) -> &ID3D11Texture2D {
        &self.texture
    }
}

impl WindowFrame<'_> {
    /// Keep this object until the last GPU or encoder read completes. The
    /// frame pool can overwrite the borrowed texture as soon as consume returns.
    pub fn keep(&mut self) -> Result<Option<KeptWindowFrame>> {
        let Some(slot) = super::queue::available(&mut self.slots.0) else {
            return Ok(None);
        };
        let rect = self.valid_rect;
        let (width, height) = (rect.right as u32, rect.bottom as u32);
        // SAFETY: both textures are on this session's device. Copy only
        // the initialized part of a frame caught during a resize.
        unsafe {
            let device = self.texture.GetDevice()?;
            let mut desc = D3D11_TEXTURE2D_DESC::default();
            if let Some(texture) = slot.as_ref() {
                texture.GetDesc(&mut desc);
            }
            if (desc.Width, desc.Height) != (width, height) {
                desc = D3D11_TEXTURE2D_DESC {
                    Width: width,
                    Height: height,
                    MipLevels: 1,
                    ArraySize: 1,
                    Format: self.pixel_format,
                    BindFlags: D3D11_BIND_SHADER_RESOURCE.0 as u32,
                    ..Default::default()
                };
                desc.SampleDesc.Count = 1;
                let mut texture = None;
                device.CreateTexture2D(&desc, None, Some(&mut texture))?;
                *slot = texture.map(Arc::new);
            }
            let texture = slot.as_ref().ok_or_else(Error::empty)?;
            let region = D3D11_BOX {
                right: width,
                bottom: height,
                back: 1,
                ..Default::default()
            };
            device.GetImmediateContext()?.CopySubresourceRegion(
                &**texture,
                0,
                0,
                0,
                0,
                self.texture,
                0,
                Some(&region),
            );
            Ok(Some(KeptWindowFrame {
                capture_time: self.capture_time,
                pixel_format: self.pixel_format,
                valid_rect: rect,
                texture: texture.clone(),
            }))
        }
    }
}

#[derive(Default)]
pub(super) struct Slots([Option<Arc<ID3D11Texture2D>>; 2]);

impl From<Error> for Failure {
    fn from(_: Error) -> Self {
        Self::Capture
    }
}

impl Slots {
    pub(super) fn lend(
        &mut self,
        frame: &Direct3D11CaptureFrame,
        consumer: &mut impl WindowFrameConsumer,
    ) -> std::result::Result<(), Failure> {
        let surface: IDirect3DDxgiInterfaceAccess = frame.Surface()?.cast()?;
        let size = frame.ContentSize()?;
        let mut desc = D3D11_TEXTURE2D_DESC::default();
        // SAFETY: the frame stays checked out until the consumer returns.
        let texture: ID3D11Texture2D = unsafe { surface.GetInterface()? };
        unsafe { texture.GetDesc(&mut desc) };
        let frame = WindowFrame {
            capture_time: frame.SystemRelativeTime()?,
            pixel_format: desc.Format,
            valid_rect: RECT {
                right: size.Width.min(desc.Width as i32),
                bottom: size.Height.min(desc.Height as i32),
                ..Default::default()
            },
            texture: &texture,
            slots: self,
        };
        consumer.consume(frame).map_err(|_| Failure::Consumer)
    }
}
