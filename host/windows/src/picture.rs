use display::Picture;
#[cfg(any(feature = "local-photos", feature = "web-pictures"))]
use exact_linux_api::heif;
use exact_linux_api::scaled;
use exact_plan::Value;
#[cfg(all(feature = "web-pictures", any(feature = "artwork", test)))]
use std::collections::HashMap;
use std::sync::{Arc, Mutex};
#[cfg(all(feature = "web-pictures", any(feature = "artwork", test)))]
use std::{thread::JoinHandle, time::Duration};

#[cfg(all(windows, feature = "system-codecs"))]
mod wic;

#[derive(Default)]
struct Pending {
    preview: Option<(String, Picture)>,
    owner: Option<u64>,
    thumbnails: Vec<(String, Picture)>,
}

pub(crate) fn fit(raster: exact_linux_api::Raster, limit: u16) -> Result<Picture, String> {
    let size = (raster.width, raster.height);
    let image = image::RgbaImage::from_raw(size.0, size.1, raster.rgba).ok_or("Invalid raster")?;
    let (w, h) = scaled(size, limit);
    let image = if (w, h) == size {
        image
    } else {
        image::imageops::thumbnail(&image, w, h)
    };
    Ok(Picture {
        width: image.width(),
        height: image.height(),
        pixels: image.pixels().map(|p| u32::from_be_bytes(p.0)).collect(),
    })
}

/// The pixels of a HEIC or AVIF still, its longer side no longer than asked, and the
/// upright size of the file.
#[cfg(feature = "web-pictures")]
pub type Decode = fn(&[u8], u16) -> Result<(exact_linux_api::Raster, u32, u32), String>;

/// The codec that the person installed in Windows. A window decodes one still at a time,
/// because the codec holds whole frames, some 80 MB for 16 megapixels.
#[cfg(feature = "web-pictures")]
#[derive(Clone, Debug)]
pub struct Codec(pub Arc<Mutex<Decode>>);

#[cfg(feature = "web-pictures")]
impl Default for Codec {
    fn default() -> Self {
        #[cfg(all(windows, feature = "system-codecs"))]
        let decode: Decode = wic::installed;
        #[cfg(not(all(windows, feature = "system-codecs")))]
        let decode: Decode = |_, _| Err("this system has no codec for it".into());
        Self(Arc::new(Mutex::new(decode)))
    }
}

/// The longer side of a picture from the package or the network, in a box of unknown size.
#[cfg(feature = "web-pictures")]
pub(crate) const EDGE: u16 = 1024;

/// A picture for the page.
#[cfg(feature = "web-pictures")]
#[derive(Clone)]
pub(crate) struct Shown {
    pub picture: Picture,
    /// The size of its file.
    #[cfg_attr(not(feature = "artwork"), expect(dead_code))]
    pub natural: (f32, f32),
    /// Its own size, while a larger box would get more pixels.
    pub held: Option<(u32, u32)>,
}

/// Large JPEGs of the package that threads decode, `None` until one is done.
#[cfg(all(feature = "web-pictures", any(feature = "artwork", test)))]
#[derive(Clone, Default)]
pub(crate) struct Decodes(Arc<Mutex<HashMap<String, Option<Result<Shown, String>>>>>);

#[cfg(all(feature = "web-pictures", any(feature = "artwork", test)))]
impl Decodes {
    /// What became of `source`, if a thread has it. A result is given once.
    pub(crate) fn take(&self, source: &str) -> Option<Option<Result<Shown, String>>> {
        // The thread can finish between two locks.
        let mut all = self.0.lock().unwrap();
        if all.get(source)?.is_none() {
            return Some(None);
        }
        all.remove(source)
    }

    /// Decode `source` on a thread, then `wake` the page. A page that has moved on takes
    /// nothing, so the picture is dropped after `kept`.
    pub(crate) fn start(
        &self,
        source: String,
        kept: Duration,
        decode: impl FnOnce(&str) -> Result<Shown, String> + Send + 'static,
        wake: impl FnOnce() + Send + 'static,
    ) -> JoinHandle<()> {
        self.set(source.clone(), None);
        let decodes = self.clone();
        std::thread::spawn(move || {
            let shown = decode(&source);
            decodes.set(source.clone(), Some(shown));
            wake();
            std::thread::sleep(kept);
            let mut all = decodes.0.lock().unwrap();
            if matches!(all.get(&source), Some(Some(_))) {
                all.remove(&source);
            }
        })
    }

    pub(crate) fn set(&self, source: String, shown: Option<Result<Shown, String>>) {
        self.0.lock().unwrap().insert(source, shown);
    }
}

/// Which limits a still has.
#[cfg(feature = "web-pictures")]
#[derive(Clone, Copy, PartialEq)]
pub(crate) enum File {
    /// The page names its address, on the network or in the package.
    Named,
    /// A declared source answered it, and the resource holds its bytes (LLP 1162.003).
    Answered,
    /// The app saved it. It can be a whole display.
    Saved,
}

/// Decode a still for a box of `cover` device pixels, or bound its longer side to `EDGE`.
/// Only a large JPEG follows the box.
#[cfg(feature = "web-pictures")]
pub(crate) fn still(
    bytes: &[u8],
    file: File,
    codec: &Codec,
    cover: Option<(u32, u32)>,
) -> Result<Shown, String> {
    let limit = if file == File::Saved { u16::MAX } else { EDGE };
    if heif(bytes) {
        if file != File::Saved {
            exact_linux_api::heif_fits(bytes)?;
        }
        let (raster, width, height) = codec.0.lock().unwrap()(bytes, limit)?;
        return Ok(Shown {
            picture: fit(raster, limit)?,
            natural: (width as f32, height as f32),
            held: None,
        });
    }
    let decode = if file == File::Named {
        exact_linux_api::still
    } else {
        exact_linux_api::own_still
    };
    let still = decode(bytes, cover.unwrap_or((EDGE.into(), EDGE.into())))?;
    let (width, height) = still.natural;
    let decoded = (still.raster.width, still.raster.height);
    let limit = if still.large && cover.is_some() {
        u16::MAX
    } else {
        limit
    };
    let picture = fit(still.raster, limit)?;
    let less = still.more || (still.large && decoded != (picture.width, picture.height));
    Ok(Shown {
        held: less.then_some((picture.width, picture.height)),
        natural: (width as f32, height as f32),
        picture,
    })
}

/// A window's serial worker publishes one preview and a separate group of
/// thumbnails. Only a resource reply can mount their keys in the painter.
#[derive(Clone, Default)]
pub struct PicturePreview {
    pending: Arc<Mutex<Pending>>,
    #[cfg(feature = "local-photos")]
    granted_file: bool,
}

impl PicturePreview {
    /// Allow reduced decoding of large sequential JPEGs and the installed HEIF
    /// codecs for pictures read through a file grant.
    #[cfg(feature = "local-photos")]
    pub fn local_files() -> Self {
        Self {
            granted_file: true,
            ..Self::default()
        }
    }

    /// The Contract record shared by file and embedded image resources.
    pub fn record(&self, bytes: &[u8]) -> Result<Value, String> {
        let (key, width, height) = self.publish(bytes)?;
        Ok(Value::record(vec![
            key.into(),
            Value::Number(width as f64),
            Value::Number(height as f64),
        ]))
    }

    #[cfg(feature = "embedded-pictures")]
    pub fn embedded(&self, encoded: &str) -> Result<Value, String> {
        use base64::{engine::general_purpose::STANDARD, Engine};
        if encoded.len() > 1 << 20 {
            return Err("Encoded image exceeds 1 MiB".into());
        }
        let bytes = STANDARD
            .decode(encoded)
            .map_err(|_| "Invalid base64 image")?;
        #[cfg(feature = "local-photos")]
        if self.granted_file {
            return Self {
                pending: self.pending.clone(),
                granted_file: false,
            }
            .record(&bytes);
        }
        self.record(&bytes)
    }

    /// Decode authorized bytes on a serial worker. Return the opaque image
    /// source and the oriented dimensions before scaling.
    pub fn publish(&self, bytes: &[u8]) -> Result<(String, u32, u32), String> {
        let (picture, width, height) = self.decode(bytes, 1024)?;
        let key = Self::key()?;
        self.pending.lock().unwrap().preview = Some((key.clone(), picture));
        Ok((key, width, height))
    }

    fn key() -> Result<String, String> {
        Ok(format!(
            "{:016x}",
            getrandom::u64().map_err(|e| e.to_string())?
        ))
    }

    fn decode(&self, bytes: &[u8], limit: u16) -> Result<(Picture, u32, u32), String> {
        #[cfg(all(windows, feature = "local-photos"))]
        if self.granted_file && bytes.len() <= 8 << 20 && heif(bytes) {
            let (raster, width, height) = wic::installed(bytes, limit)?;
            return Ok((fit(raster, limit)?, width, height));
        }
        #[cfg(feature = "local-photos")]
        if self.granted_file {
            let edge = u32::from(limit);
            let still = exact_linux_api::still(bytes, (edge, edge))?;
            let (width, height) = still.natural;
            return Ok((fit(still.raster, limit)?, width, height));
        }
        let raster = exact_linux_api::raster(bytes)?;
        let (width, height) = (raster.width, raster.height);
        Ok((fit(raster, limit)?, width, height))
    }

    /// Replace the window's pending thumbnails before queueing a call.
    pub fn begin_thumbnails(&self, key: u64) {
        let mut pending = self.pending.lock().unwrap();
        pending.owner = Some(key);
        pending.thumbnails.clear();
    }

    /// Pass the retired call key, or None when closing the window.
    pub fn cancel_thumbnails(&self, key: Option<u64>) {
        let mut pending = self.pending.lock().unwrap();
        if key.is_none() || key == pending.owner {
            pending.owner = None;
            pending.thumbnails.clear();
        }
    }

    /// Read authorized bytes on the serial worker. A failed picture keeps
    /// its position as an empty source. Cancellation stops the next read.
    pub fn thumbnails(
        &self,
        key: u64,
        ids: &[String],
        mut read: impl FnMut(&str) -> Result<Vec<u8>, String>,
    ) -> Result<Value, String> {
        if !(1..=4).contains(&ids.len())
            || ids.iter().enumerate().any(|(i, id)| ids[..i].contains(id))
        {
            return Err("Choose one to four distinct pictures.".into());
        }
        let current = || {
            let pending = self.pending.lock().unwrap();
            (pending.owner == Some(key))
                .then_some(pending)
                .ok_or("Retired thumbnails")
        };
        let mut sources = Vec::new();
        let mut pictures = Vec::new();
        for id in ids {
            drop(current()?);
            let source = match read(id).and_then(|bytes| self.decode(&bytes, 192)) {
                Ok((picture, ..)) => {
                    let source = Self::key()?;
                    pictures.push((source.clone(), picture));
                    source
                }
                Err(_) => String::new(),
            };
            sources.push(source.into());
        }
        current()?.thumbnails = pictures;
        Ok(Value::list(sources))
    }

    pub(crate) fn take(&self, source: &str) -> Option<Picture> {
        let mut pending = self.pending.lock().unwrap();
        if pending
            .preview
            .as_ref()
            .is_some_and(|(key, _)| key == source)
        {
            return pending.preview.take().map(|(_, picture)| picture);
        }
        let index = pending
            .thumbnails
            .iter()
            .position(|(key, _)| key == source)?;
        Some(pending.thumbnails.swap_remove(index).1)
    }
}
