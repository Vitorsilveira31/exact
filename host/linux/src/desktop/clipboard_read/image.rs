//! Copy a picture of the app by its address (LLP 1172.008 E3).
use crate::providers::{Json, Presentation};
use exact_linux_api::photos::Photos;
use exact_pkg_clipboard::sanitize_png;
use gtk4::{
    gdk::{Clipboard, ContentProvider},
    gio,
    glib::Bytes,
    prelude::*,
    Window,
};
use std::{cell::Cell, io::Read, path::PathBuf, sync::Arc};

const MAX_BYTES: u64 = 64 << 20;

/// The pictures that the app holds, and the order of its copies.
#[derive(Default)]
pub struct Pictures {
    photos: Photos,
    folder: Option<PathBuf>,
    turn: Cell<u64>,
    /// The turn of the copy that the clipboard holds.
    copied: Cell<u64>,
}

enum Source {
    Asset(Arc<[u8]>),
    File(PathBuf, String),
}

impl Pictures {
    pub fn new(photos: Photos, folder: Option<PathBuf>) -> Self {
        Self {
            photos,
            folder,
            ..Self::default()
        }
    }

    fn take(&self) -> u64 {
        self.turn.set(self.turn.get() + 1);
        self.turn.get()
    }

    /// A picture that is still decoding does not replace a later copy.
    pub fn supersede(&self) {
        self.copied.set(self.take());
    }

    pub async fn write(&self, parent: &Window, request: &Presentation) -> Result<Json, String> {
        let turn = self.take();
        let name = request.arguments.get("source").and_then(Json::as_str);
        let source = self.source(name.unwrap_or_default())?;
        let png = gio::spawn_blocking(move || png(source)).await;
        let png = png.map_err(|_| "INVALID_IMAGE")??;
        if !request.live() || !parent.is_mapped() || !parent.is_active() {
            return Err("writeImage requires the active window".into());
        }
        self.copy(turn, png, &parent.clipboard())?;
        Ok(Json::Null)
    }

    fn copy(&self, turn: u64, png: Vec<u8>, clipboard: &Clipboard) -> Result<(), String> {
        if self.copied.get() < turn {
            let content = ContentProvider::for_bytes("image/png", &Bytes::from_owned(png));
            let written = clipboard.set_content(Some(&content));
            written.map_err(|e| format!("Cannot write the clipboard: {e}"))?;
            self.copied.set(turn);
        }
        Ok(())
    }

    fn source(&self, name: &str) -> Result<Source, String> {
        let asset = self.photos.get(name.trim_start_matches("./"));
        let source = match (&self.folder, asset) {
            (_, Some(bytes)) => Some(Source::Asset(bytes)),
            (Some(folder), None) if name.starts_with("app:/data/") => {
                Some(Source::File(folder.clone(), name.into()))
            }
            _ => None,
        };
        source.ok_or_else(|| "UNREADABLE_SOURCE".into())
    }
}

fn png(source: Source) -> Result<Vec<u8>, String> {
    let bytes = match source {
        Source::Asset(bytes) => bytes,
        Source::File(folder, name) => {
            let file = exact_fs::open_data_file(&folder, &name);
            let mut bytes = Vec::new();
            let read = file.map_err(|_| "UNREADABLE_SOURCE")?;
            let read = read.take(MAX_BYTES + 1).read_to_end(&mut bytes);
            if read.map_err(|_| "UNREADABLE_SOURCE")? as u64 > MAX_BYTES {
                return Err("PAYLOAD_TOO_LARGE".into());
            }
            bytes.into()
        }
    };
    let png = exact_linux_api::copied_png(&bytes)?;
    // A decoded picture can be larger as a PNG than the file it came from.
    if png.len() as u64 > MAX_BYTES {
        return Err("PAYLOAD_TOO_LARGE".into());
    }
    sanitize_png(&png).map_err(|_| "INVALID_IMAGE".into())
}

#[cfg(test)]
pub(super) mod tests {
    use super::*;

    /// The pictures of the app of `tests/image`, whose folder holds its photo.
    pub fn pictures(plan: &exact_plan::Plan) -> Pictures {
        let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
            .join("../../modules/packages/clipboard/tests/image");
        let linked = exact_linux_api::providers::Linked {
            input: [0; 32],
            collection: None,
            module: None,
        };
        let app = linked.describe(&root, plan, false).unwrap();
        Pictures::new(app.images.photos.clone(), Some(root.join("assets")))
    }

    #[gtk4::test]
    #[ignore = "requires a GTK display"]
    fn a_picture_that_decodes_late_leaves_a_later_copy() {
        let clipboard = gtk4::gdk::Display::default().unwrap().clipboard();
        let pictures = Pictures::default();
        let holds = |kind| clipboard.formats().contain_mime_type(kind);
        let (first, second) = (pictures.take(), pictures.take());
        pictures.copy(second, vec![2], &clipboard).unwrap();
        assert!(holds("image/png"));
        clipboard.set_text("Tea");
        pictures.supersede();
        for turn in [first, second] {
            pictures.copy(turn, vec![1], &clipboard).unwrap();
            assert!(!holds("image/png"));
        }
        pictures.copy(pictures.take(), vec![3], &clipboard).unwrap();
        assert!(holds("image/png"));
    }

    #[test]
    fn a_picture_that_cannot_be_copied_has_its_reason() {
        let folder = tempfile::tempdir().unwrap();
        let write =
            |name: &str, bytes: &[u8]| std::fs::write(folder.path().join(name), bytes).unwrap();
        write("notes.txt", b"Tea at four");
        std::fs::File::create(folder.path().join("large.png"))
            .unwrap()
            .set_len(MAX_BYTES + 1)
            .unwrap();
        std::os::unix::fs::symlink("/etc/hostname", folder.path().join("link.png")).unwrap();
        let pictures = Pictures::new(Photos::default(), Some(folder.path().into()));
        for (name, code) in [
            ("app:/data/notes.txt", "INVALID_IMAGE"),
            ("app:/data/large.png", "PAYLOAD_TOO_LARGE"),
            ("app:/data/link.png", "UNREADABLE_SOURCE"),
            ("app:/data/missing.png", "UNREADABLE_SOURCE"),
            ("app:/data/../photo.jpg", "UNREADABLE_SOURCE"),
            ("assets/missing.png", "UNREADABLE_SOURCE"),
            ("/etc/hostname", "UNREADABLE_SOURCE"),
            ("https://example.org/a.png", "UNREADABLE_SOURCE"),
        ] {
            let refused = pictures.source(name).and_then(png);
            assert_eq!(refused, Err(code.into()), "{name}");
        }
    }

    #[test]
    fn a_picture_of_the_app_is_found_by_the_spellings_of_its_name() {
        let (plan, ..) = crate::providers::tests::clipboard_app("image");
        let pictures = pictures(&plan);
        for name in ["assets/badge.png", "./assets/badge.png"] {
            assert!(pictures.source(name).and_then(png).is_ok(), "{name}");
        }
    }
}
