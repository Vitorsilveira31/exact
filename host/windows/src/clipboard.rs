//! Clipboard transfer for native Windows controls (LLP 1197 D2).
use windows::core::{Error, Owned, Result};
use windows::Win32::{
    Foundation::*,
    System::{DataExchange::*, Memory::*, Ole::CF_UNICODETEXT},
};

#[cfg(any(feature = "text-drag", feature = "field-drop"))]
pub(crate) const DRAG_BYTES: usize = 64 * 1024;

#[cfg(any(feature = "text-drag", feature = "field-drop"))]
pub(crate) fn drag_format() -> windows::Win32::System::Com::FORMATETC {
    use windows::Win32::System::Com::*;
    FORMATETC {
        cfFormat: CF_UNICODETEXT.0,
        dwAspect: DVASPECT_CONTENT.0,
        lindex: -1,
        tymed: TYMED_HGLOBAL.0 as u32,
        ..Default::default()
    }
}

const TEXT: u32 = CF_UNICODETEXT.0 as u32;
const MAX_UNITS: usize = 8 * 1024 * 1024;

struct Clipboard;
impl Clipboard {
    fn open(hwnd: HWND) -> Result<Self> {
        unsafe { OpenClipboard(Some(hwnd))? };
        Ok(Self)
    }
}

impl Drop for Clipboard {
    fn drop(&mut self) {
        unsafe {
            let _ = CloseClipboard();
        }
    }
}

unsafe fn locked<T>(block: HGLOBAL, use_data: impl FnOnce(*mut u16) -> Result<T>) -> Result<T> {
    let data = GlobalLock(block);
    if data.is_null() {
        return Err(Error::from_thread());
    }
    let result = use_data(data.cast());
    // Releasing the last lock returns zero with ERROR_SUCCESS.
    SetLastError(ERROR_SUCCESS);
    if GlobalUnlock(block).is_err() && GetLastError() != ERROR_SUCCESS {
        return Err(Error::from_thread());
    }
    result
}

fn lf(units: impl Iterator<Item = u16>) -> impl Iterator<Item = u16> {
    let mut cr = false;
    units.filter_map(move |u| {
        let skip = cr && u == 10;
        cr = u == 13;
        (!skip).then_some(if cr { 10 } else { u })
    })
}

/// Copy Unicode text, including the case where a chunk ends between CR and LF.
/// The caller owns the window and decides whether the input may write.
pub fn write<'a>(hwnd: HWND, chunks: impl Iterator<Item = &'a str> + Clone) -> Result<()> {
    publish(hwnd, TEXT, unicode(chunks)?, || true)
}

fn publish(
    hwnd: HWND,
    format: u32,
    block: Owned<HGLOBAL>,
    current: impl FnOnce() -> bool,
) -> Result<()> {
    unsafe {
        // Finish allocation and conversion before disturbing the clipboard.
        let _clipboard = Clipboard::open(hwnd)?;
        if !current() {
            return Ok(());
        }
        EmptyClipboard()?;
        SetClipboardData(format, Some(HANDLE(block.0)))?;
        std::mem::forget(block);
        Ok(())
    }
}

pub(crate) fn unicode<'a>(chunks: impl Iterator<Item = &'a str> + Clone) -> Result<Owned<HGLOBAL>> {
    let mut size = 1;
    for unit in lf(chunks.clone().flat_map(str::encode_utf16)) {
        size += 1 + usize::from(unit == 10);
        if unit == 0 || size > MAX_UNITS {
            return Err(E_INVALIDARG.into());
        }
    }
    unsafe {
        let block = Owned::new(GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, size * 2)?);
        locked(*block, |data| {
            // Leave the final zero from GlobalAlloc as the terminator.
            let mut dest = std::slice::from_raw_parts_mut(data, size - 1).iter_mut();
            for unit in lf(chunks.flat_map(str::encode_utf16)) {
                if unit == 0 {
                    return Err(E_INVALIDARG.into());
                }
                if unit == 10 {
                    *dest.next().ok_or(E_INVALIDARG)? = 13;
                }
                *dest.next().ok_or(E_INVALIDARG)? = unit;
            }
            if dest.len() != 0 {
                return Err(E_INVALIDARG.into());
            }
            Ok(())
        })?;
        Ok(block)
    }
}

#[cfg(feature = "clipboard-paste")]
pub fn has_text() -> bool {
    unsafe { IsClipboardFormatAvailable(TEXT).is_ok() }
}

#[cfg(feature = "clipboard-paste")]
pub fn paste(hwnd: HWND, multiline: bool) -> Result<Option<String>> {
    let text = unsafe {
        let _clipboard = Clipboard::open(hwnd)?;
        if !has_text() {
            return Ok(None);
        }
        let block = HGLOBAL(GetClipboardData(TEXT)?.0);
        decode(block, multiline, MAX_UNITS)?
    };
    Ok((!text.is_empty()).then_some(text))
}

#[cfg(feature = "clipboard-paste")]
unsafe fn decode(block: HGLOBAL, multiline: bool, units: usize) -> Result<String> {
    // GlobalSize includes any padding beyond the text terminator.
    let size = (GlobalSize(block) / 2).min(units);
    if size == 0 {
        return Err(E_INVALIDARG.into());
    }
    locked(block, |data| {
        let data = std::slice::from_raw_parts(data, size);
        let end = data.iter().position(|&u| u == 0).ok_or(E_INVALIDARG)?;
        // Each non-ASCII UTF-16 unit can need up to two extra UTF-8 bytes.
        let wide = data[..end].iter().filter(|&&u| u >= 128).count();
        let mut text = String::with_capacity(end + 2 * wide);
        let mut cr = false;
        for ch in char::decode_utf16(data[..end].iter().copied()) {
            let ch = ch.map_err(|_| E_INVALIDARG)?;
            if ch != '\r' && ch != '\n' {
                text.push(ch);
            } else if multiline && !(cr && ch == '\n') {
                text.push('\n');
            }
            cr = ch == '\r';
        }
        Ok(text)
    })
}

#[cfg(feature = "field-drop")]
pub(crate) unsafe fn dropped(block: HGLOBAL) -> Result<String> {
    // Each LF can arrive as a CRLF pair. Include the terminator.
    let text = decode(block, true, 2 * DRAG_BYTES + 1)?;
    if text.is_empty() || text.len() > DRAG_BYTES {
        return Err(E_INVALIDARG.into());
    }
    Ok(text)
}

#[cfg(feature = "fields")]
pub fn replacement(
    hwnd: HWND,
    store: &exact_windows_editor::tsf::Store,
    command: u32,
    multiline: bool,
) -> Result<Option<String>> {
    use windows::Win32::UI::WindowsAndMessaging::*;
    store.stop_group();
    if command == WM_PASTE {
        return paste(hwnd, multiline);
    }
    if store.selection().is_empty() {
        return Ok(None);
    }
    if command == WM_CLEAR {
        return Ok(Some(String::new()));
    }
    write(hwnd, store.selected_rope()?.chunks())?;
    Ok((command == WM_CUT).then(String::new))
}

#[cfg(feature = "clipboard-image")]
const INTERVAL: windows_sys::core::PCWSTR = windows_sys::core::w!("ExactCopyInterval");

#[cfg(feature = "clipboard-image")]
fn interval(window: HWND) -> usize {
    unsafe { windows_sys::Win32::UI::WindowsAndMessaging::GetPropW(window.0, INTERVAL) as usize }
}

/// Invalidate copies even when the same window regains focus during decoding.
#[cfg(feature = "clipboard-image")]
pub fn lost_focus(window: HWND) {
    use windows_sys::Win32::UI::WindowsAndMessaging::SetPropW;
    let next = interval(window).wrapping_add(1);
    unsafe { SetPropW(window.0, INTERVAL, next as _) };
}

#[cfg(feature = "clipboard-image")]
fn bitmap(picture: exact_linux_api::Raster) -> Result<Owned<HGLOBAL>> {
    use windows::Win32::Graphics::Gdi::BITMAPINFOHEADER;
    let header = BITMAPINFOHEADER {
        biSize: size_of::<BITMAPINFOHEADER>() as u32,
        biWidth: picture.width as i32,
        biHeight: -(picture.height as i32),
        biPlanes: 1,
        biBitCount: 32,
        ..Default::default()
    };
    unsafe {
        let len = picture.rgba.len();
        let block = Owned::new(GlobalAlloc(GMEM_MOVEABLE, size_of_val(&header) + len)?);
        locked(*block, |data| {
            let start = data.cast::<BITMAPINFOHEADER>();
            start.write(header);
            let pixels = std::slice::from_raw_parts_mut(start.add(1).cast::<u8>(), len);
            for (dest, pixel) in pixels.chunks_exact_mut(4).zip(picture.rgba.chunks_exact(4)) {
                // BI_RGB has no alpha. Composite on the white page of a plain editor.
                let white = |v: u8| 255 - ((255 - v as u16) * pixel[3] as u16 / 255) as u8;
                dest.copy_from_slice(&[white(pixel[2]), white(pixel[1]), white(pixel[0]), 0]);
            }
            Ok(())
        })?;
        Ok(block)
    }
}

#[cfg(feature = "clipboard-image")]
pub struct Pictures(pub std::sync::Arc<crate::Artwork>);

#[cfg(feature = "clipboard-image")]
impl crate::modules::Service for Pictures {
    fn invoke(
        &mut self,
        context: &crate::modules::Context,
        operation: &str,
        args: &crate::modules::Fields,
    ) -> std::result::Result<crate::modules::Json, String> {
        use crate::modules::Json;
        use windows_sys::Win32::UI::WindowsAndMessaging::GetForegroundWindow;
        if operation != exact_core_plan::clipboard_identity::WRITE_IMAGE {
            return Err(format!("Unknown clipboard operation {operation}"));
        }
        let window = crate::app_window().ok_or("No app window")?;
        let source = args
            .get("source")
            .and_then(Json::as_str)
            .ok_or("UNREADABLE_SOURCE")?;
        self.copy(HWND(window), source, || {
            !context.cancelled() && unsafe { GetForegroundWindow() } == window
        })?;
        Ok(Json::Null)
    }
}

#[cfg(feature = "clipboard-image")]
impl Pictures {
    pub fn copy(
        &self,
        window: HWND,
        source: &str,
        live: impl Fn() -> bool,
    ) -> std::result::Result<(), String> {
        use std::io::Read;
        use windows::Win32::System::Ole::CF_DIB;
        const LIMIT: u64 = 64 << 20;
        let focus = interval(window);
        let sequence = unsafe { GetClipboardSequenceNumber() };
        if !live() {
            return Err("writeImage requires the active window".into());
        }
        let mut file = Vec::new();
        let bytes = if let Some(picture) = self.0.pictures.get(source.trim_start_matches("./")) {
            picture
        } else {
            let folder = self.0.folder.as_ref().ok_or("UNREADABLE_SOURCE")?;
            let input =
                exact_fs::open_data_file(folder, source).map_err(|_| "UNREADABLE_SOURCE")?;
            input
                .take(LIMIT + 1)
                .read_to_end(&mut file)
                .map_err(|_| "UNREADABLE_SOURCE")?;
            &file
        };
        if bytes.len() as u64 > LIMIT {
            return Err("PAYLOAD_TOO_LARGE".into());
        }
        let picture = exact_linux_api::copied_raster(bytes)?;
        let block = bitmap(picture).map_err(|e| e.to_string())?;
        if !live() || focus != interval(window) {
            return Err("writeImage requires the active window".into());
        }
        publish(window, CF_DIB.0.into(), block, || {
            live()
                && focus == interval(window)
                && sequence == unsafe { GetClipboardSequenceNumber() }
        })
        .map_err(|e| e.to_string())
    }
}
