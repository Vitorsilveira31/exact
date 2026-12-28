//! The video sits above the page's GDI pixels and below its child windows.
//! Keep the clips in client coordinates. Only the innermost visual scales.
use super::{copy_frame, device};
use display::{
    frame::{Grid, Radii, SQUARE},
    paint::VideoBox,
    Rect,
};
use windows::{
    core::{Interface, Result},
    Media::Playback::MediaPlayer,
    Win32::{
        Foundation::HWND,
        Graphics::{
            Direct2D::Common::D2D_RECT_F,
            Direct3D::D3D_DRIVER_TYPE_HARDWARE,
            DirectComposition::*,
            Dxgi::{Common::*, *},
        },
    },
};
use windows_numerics::Matrix3x2;

pub(super) struct Surface {
    _target: IDCompositionTarget,
    composition: IDCompositionDevice,
    chain: IDXGISwapChain1,
    size: (u32, u32),
    viewport: IDCompositionVisual,
    ancestor: IDCompositionVisual,
    mask: IDCompositionVisual,
    opacity: IDCompositionEffectGroup,
    picture: IDCompositionVisual,
    shown: Option<(VideoBox, Grid)>,
    #[cfg(test)]
    removed: bool,
}

impl Surface {
    pub(super) fn open(handle: usize, size: (u32, u32)) -> Result<Self> {
        let (device, _) = device(D3D_DRIVER_TYPE_HARDWARE)?;
        let dxgi: IDXGIDevice1 = device.cast()?;
        // SAFETY: the playback worker belongs to this window. The target,
        // device and chain stay together until this load releases them.
        unsafe {
            dxgi.SetMaximumFrameLatency(1)?;
            let factory: IDXGIFactory2 = dxgi.GetAdapter()?.GetParent()?;
            let desc = DXGI_SWAP_CHAIN_DESC1 {
                Width: size.0,
                Height: size.1,
                Format: DXGI_FORMAT_B8G8R8A8_UNORM,
                SampleDesc: DXGI_SAMPLE_DESC {
                    Count: 1,
                    Quality: 0,
                },
                BufferUsage: DXGI_USAGE_RENDER_TARGET_OUTPUT | DXGI_USAGE_SHADER_INPUT,
                BufferCount: 2,
                SwapEffect: DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL,
                Scaling: DXGI_SCALING_STRETCH,
                AlphaMode: DXGI_ALPHA_MODE_IGNORE,
                ..Default::default()
            };
            let chain = factory.CreateSwapChainForComposition(&device, &desc, None)?;
            let composition: IDCompositionDevice = DCompositionCreateDevice(&dxgi)?;
            let target = composition.CreateTargetForHwnd(HWND(handle as _), false)?;
            let viewport = composition.CreateVisual()?;
            let ancestor = composition.CreateVisual()?;
            let mask = composition.CreateVisual()?;
            let picture = composition.CreateVisual()?;
            let opacity = composition.CreateEffectGroup()?;
            picture.SetContent(&chain)?;
            mask.AddVisual(&picture, false, None)?;
            ancestor.AddVisual(&mask, false, None)?;
            viewport.AddVisual(&ancestor, false, None)?;
            viewport.SetEffect(&opacity)?;
            target.SetRoot(&viewport)?;
            Ok(Self {
                _target: target,
                composition,
                chain,
                size,
                viewport,
                ancestor,
                mask,
                opacity,
                picture,
                shown: None,
                #[cfg(test)]
                removed: false,
            })
        }
    }

    pub(super) fn presented(&self) -> bool {
        self.shown.is_some()
    }

    pub(super) fn copy(&self, player: &MediaPlayer) -> Result<()> {
        // SAFETY: buffer zero is the writable buffer of this flip chain.
        copy_frame(player, unsafe { self.chain.GetBuffer(0)? })
    }

    pub(super) fn show(&mut self, area: VideoBox, grid: Grid, fresh: bool) -> Result<()> {
        // SAFETY: all visuals belong to this device. No back buffer is
        // borrowed across Present, including when the device is replaced.
        unsafe {
            if fresh {
                self.chain.Present(0, DXGI_PRESENT(0)).ok()?;
            } else {
                // A retained frame has no Present to report device loss.
                let valid = self.composition.CheckDeviceState()?.as_bool();
                #[cfg(test)]
                let valid = valid && !self.removed;
                if !valid {
                    return Err(DXGI_ERROR_DEVICE_REMOVED.into());
                }
            }
            if self.shown == Some((area, grid)) {
                return Ok(());
            }
            let dest = grid.rect(area.destination(self.size));
            let clip = grid.clip(area.clip);
            self.viewport.SetClip2(&bounds(clip.rect))?;
            self.round(&self.ancestor, clip.round)?;
            self.round(
                &self.mask,
                Some((grid.rect(area.rect), grid.radii(area.radii))),
            )?;
            self.opacity.SetOpacity2(area.alpha as f32 / 255.)?;
            self.picture.SetTransform2(&Matrix3x2 {
                M11: dest.w as f32 / self.size.0 as f32,
                M22: dest.h as f32 / self.size.1 as f32,
                M31: dest.x as f32,
                M32: dest.y as f32,
                ..Default::default()
            })?;
            self.composition.Commit()?;
            self.shown = Some((area, grid));
            Ok(())
        }
    }

    fn round(&self, visual: &IDCompositionVisual, edge: Option<(Rect, Radii)>) -> Result<()> {
        // SAFETY: this device creates the clip for its own visual.
        unsafe {
            let Some((rect, [tl, tr, br, bl])) = edge.filter(|e| e.1 != SQUARE) else {
                return visual.SetClip(None);
            };
            let b = bounds(rect);
            let clip = self.composition.CreateRectangleClip()?;
            clip.SetLeft2(b.left)?;
            clip.SetRight2(b.right)?;
            clip.SetTop2(b.top)?;
            clip.SetBottom2(b.bottom)?;
            clip.SetTopLeftRadiusX2(tl.0 as f32)?;
            clip.SetTopLeftRadiusY2(tl.1 as f32)?;
            clip.SetTopRightRadiusX2(tr.0 as f32)?;
            clip.SetTopRightRadiusY2(tr.1 as f32)?;
            clip.SetBottomRightRadiusX2(br.0 as f32)?;
            clip.SetBottomRightRadiusY2(br.1 as f32)?;
            clip.SetBottomLeftRadiusX2(bl.0 as f32)?;
            clip.SetBottomLeftRadiusY2(bl.1 as f32)?;
            visual.SetClip(&clip)
        }
    }
}

fn bounds(rect: Rect) -> D2D_RECT_F {
    D2D_RECT_F {
        left: rect.x as f32,
        top: rect.y as f32,
        right: (rect.x + rect.w) as f32,
        bottom: (rect.y + rect.h) as f32,
    }
}

#[cfg(test)]
#[path = "../../tests/player/surface.rs"]
mod tests;
