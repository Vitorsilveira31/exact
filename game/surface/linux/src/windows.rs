//! DirectWrite shapes each cluster. Direct2D paints its colour layers on transparent black.
use exact_gpu_surface::{Bitmap, Font, Glyphs, Metrics, Pixels};
use windows::{
    core::{w, Result, PCWSTR},
    Win32::{
        Graphics::{
            Direct2D::{Common::*, *},
            DirectWrite::*,
            Dxgi::Common::DXGI_FORMAT_B8G8R8A8_UNORM,
            Imaging::*,
        },
        System::Com::*,
    },
};
use windows_numerics::Vector2;

pub(super) fn glyphs() -> Box<dyn Glyphs> {
    Box::new(System(Text::new().ok()))
}

struct System(Option<Text>);
struct Text {
    write: IDWriteFactory,
    draw: ID2D1Factory,
    images: IWICImagingFactory,
    // Drop the thread's COM references before leaving its apartment.
    _apartment: Apartment,
}
struct Apartment;
impl Drop for Apartment {
    fn drop(&mut self) {
        // SAFETY: Only a successful initialization creates this thread-local guard.
        unsafe { CoUninitialize() }
    }
}

fn family(name: &str) -> &str {
    match name {
        "ui-monospace" | "monospace" => "Consolas",
        "serif" | "ui-serif" => "Georgia",
        "system-ui" | "sans-serif" | "ui-sans-serif" | "ui-rounded" => "Segoe UI",
        name => name,
    }
}

impl Text {
    fn new() -> Result<Self> {
        // SAFETY: The surface thread owns the factories and the apartment guard.
        unsafe {
            CoInitializeEx(None, COINIT_MULTITHREADED).ok()?;
            let apartment = Apartment;
            Ok(Self {
                write: DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED)?,
                draw: D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, None)?,
                images: CoCreateInstance(&CLSID_WICImagingFactory, None, CLSCTX_INPROC_SERVER)?,
                _apartment: apartment,
            })
        }
    }

    fn layout(&self, cluster: &str, font: &Font<'_>) -> Result<(IDWriteTextLayout, Metrics)> {
        let name: Vec<_> = family(font.family).encode_utf16().chain([0]).collect();
        let text: Vec<_> = cluster.encode_utf16().collect();
        // SAFETY: The terminated name and UTF-16 slice live through layout creation.
        unsafe {
            let format = self.write.CreateTextFormat(
                PCWSTR(name.as_ptr()),
                None,
                DWRITE_FONT_WEIGHT(font.weight.into()),
                if font.italic {
                    DWRITE_FONT_STYLE_ITALIC
                } else {
                    DWRITE_FONT_STYLE_NORMAL
                },
                DWRITE_FONT_STRETCH_NORMAL,
                font.size.clamp(1., 1024.),
                w!(""),
            )?;
            format.SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP)?;
            let layout = self.write.CreateTextLayout(&text, &format, 4096., 4096.)?;
            let mut lines = [DWRITE_LINE_METRICS::default()];
            layout.GetLineMetrics(Some(&mut lines), &mut 0)?;
            let mut m = DWRITE_TEXT_METRICS::default();
            layout.GetMetrics(&mut m)?;
            let ascent = lines[0].baseline;
            Ok((
                layout,
                Metrics {
                    advance: m.widthIncludingTrailingWhitespace,
                    ascent,
                    descent: lines[0].height - ascent,
                },
            ))
        }
    }

    fn paint(&self, layout: IDWriteTextLayout, m: Metrics) -> Result<Bitmap> {
        // SAFETY: The render target and brush belong to this thread. EndDraw finishes
        // before CopyPixels writes the bounded, tightly packed rows.
        unsafe {
            let ink = layout.GetOverhangMetrics()?;
            let left = (-ink.left).floor() as i32;
            let y = (-ink.top).floor() as i32;
            let w = ((4096. + ink.right).ceil() as i32 - left).max(0) as u32;
            let h = ((4096. + ink.bottom).ceil() as i32 - y).max(0) as u32;
            if !(1..=4096).contains(&w) || !(1..=4096).contains(&h) {
                return Err(windows::Win32::Foundation::E_INVALIDARG.into());
            }
            let image = self.images.CreateBitmap(
                w,
                h,
                &GUID_WICPixelFormat32bppPBGRA,
                WICBitmapCacheOnLoad,
            )?;
            let target = self.draw.CreateWicBitmapRenderTarget(
                &image,
                &D2D1_RENDER_TARGET_PROPERTIES {
                    r#type: D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                    pixelFormat: D2D1_PIXEL_FORMAT {
                        format: DXGI_FORMAT_B8G8R8A8_UNORM,
                        alphaMode: D2D1_ALPHA_MODE_PREMULTIPLIED,
                    },
                    dpiX: 96.,
                    dpiY: 96.,
                    ..Default::default()
                },
            )?;
            target.SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            let brush = target.CreateSolidColorBrush(
                &D2D1_COLOR_F {
                    r: 1.,
                    g: 1.,
                    b: 1.,
                    a: 1.,
                },
                None,
            )?;
            target.BeginDraw();
            target.Clear(None);
            target.DrawTextLayout(
                Vector2 {
                    X: -left as f32,
                    Y: -y as f32,
                },
                &layout,
                &brush,
                D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT,
            );
            target.EndDraw(None, None)?;
            let mut bytes = vec![0; (w * h * 4) as usize];
            image.CopyPixels(std::ptr::null(), 4 * w, &mut bytes)?;
            let pixels = if bytes.chunks_exact(4).any(|p| p[..3] != [p[3]; 3]) {
                for pixel in bytes.chunks_exact_mut(4) {
                    pixel.swap(0, 2);
                }
                Pixels::Color(bytes)
            } else {
                Pixels::Alpha(bytes.into_iter().skip(3).step_by(4).collect())
            };
            Ok(Bitmap {
                size: [w, h],
                left,
                top: m.ascent.round() as i32 - y,
                pixels,
            })
        }
    }
}

impl Glyphs for System {
    fn metrics(&mut self, font: &Font<'_>) -> Metrics {
        self.0
            .as_ref()
            .and_then(|t| t.layout("0", font).ok())
            .map(|(_, m)| m)
            .unwrap_or_else(|| exact_gpu_surface::Boxes.metrics(font))
    }
    fn rasterize(&mut self, cluster: &str, font: &Font<'_>) -> Option<Bitmap> {
        if cluster.trim().is_empty() {
            return Some(Bitmap {
                size: [0, 0],
                left: 0,
                top: 0,
                pixels: Pixels::Alpha(Vec::new()),
            });
        }
        let text = self.0.as_ref()?;
        let (layout, m) = text.layout(cluster, font).ok()?;
        text.paint(layout, m).ok()
    }
}

#[test]
fn a_missing_context_leaves_the_glyph_blank() {
    let mut provider = System(None);
    let font = Font {
        family: "serif",
        weight: 400,
        italic: false,
        size: 16.,
    };
    assert!(provider.metrics(&font).advance > 0.);
    assert!(provider.rasterize("A", &font).is_none());
}

#[test]
fn emoji_keeps_colour_and_text_takes_the_cell_ink() {
    let mut provider = glyphs();
    let font = Font {
        family: "ui-monospace",
        weight: 400,
        italic: false,
        size: 32.,
    };
    let Pixels::Color(rgba) = provider.rasterize("😀", &font).unwrap().pixels else {
        panic!("expected colour emoji")
    };
    assert!(rgba.chunks_exact(4).any(|p| p[0] > p[2]));
    assert!(rgba
        .chunks_exact(4)
        .all(|p| p[..3].iter().all(|&c| c <= p[3])));
    assert!(
        matches!(provider.rasterize("A", &font).unwrap().pixels, Pixels::Alpha(a) if a.iter().any(|&v| v != 0))
    );
}
