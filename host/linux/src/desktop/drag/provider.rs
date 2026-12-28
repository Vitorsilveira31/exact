//! Public representations never own a private item or a session. A private drag has none.
mod document;
mod files;

use document::Document;
use exact_core_engine::drag::PublicOffer;
use exact_linux_api::photos::Photos;
use files::{Collection, Content};
use gtk4::{gdk, gio, glib, prelude::*};
use std::sync::Arc;

fn decode(encoded: &str) -> Option<Vec<String>> {
    if !encoded.is_empty() && !encoded.ends_with('\n') || encoded.contains('\0') {
        return None;
    }
    let mut fields = Vec::new();
    for entry in encoded.split_terminator('\n') {
        if fields.len() >= 4096 {
            return None;
        }
        fields.push(glib::Uri::unescape_string(entry, None)?.to_string());
    }
    Some(fields)
}

/// The files that the links of a window can drag.
#[derive(Clone, Default)]
pub struct Store {
    pub photos: Photos,
    /// The app's folder and the `fs.read` lines of its app.ts.
    #[cfg(feature = "script-http")]
    pub app: Option<(std::path::PathBuf, String)>,
}

impl Store {
    pub fn new(app: &exact_linux_api::App) -> Self {
        Self {
            photos: app.images.photos.clone(),
            #[cfg(feature = "script-http")]
            app: crate::desktop::data_dir(app)
                .ok()
                .filter(|_| !app.drag_reads.is_empty())
                .map(|folder| (folder, app.drag_reads.clone())),
        }
    }

    fn open(&self, path: &str) -> Result<Content, String> {
        if !path.starts_with("app:/") {
            let bytes = self.photos.get(path);
            let bytes = bytes.ok_or("the app has no such JPEG or PNG picture below assets/")?;
            return Ok(Content::Bytes(bytes));
        }
        #[cfg(feature = "script-http")]
        if let Some((folder, grants)) = &self.app {
            let file = exact_fs::open_granted_file(folder, grants, path);
            let file = file.map_err(|e| e.to_string())?;
            let len = file.metadata().map_err(|e| e.to_string())?.len();
            return Ok(Content::Open(file, len));
        }
        Err("Linux drags app files only with an app.ts that uses exact:http and has an fs.read line for them".into())
    }
}

/// A drag of a private item has a provider without formats. GDK finds the drag of this process by
/// its identity (`gdk_drop_get_drag`), so another application can neither read nor name the item.
pub(super) fn prepare(
    offer: Option<PublicOffer<'_>>,
    store: &Store,
) -> Option<gdk::ContentProvider> {
    let Some(offer) = offer else {
        return Some(glib::Object::new::<Deferred>().upcast());
    };
    let mut providers = Vec::new();
    match offer {
        PublicOffer::Card {
            text,
            html,
            pictures,
        } => {
            if !text.is_empty() {
                providers.push(gdk::ContentProvider::for_value(&text.to_value()));
            }
            if let Some(doc) = Document::read(html, pictures, &store.photos) {
                providers.push(deferred(Public::Html(Arc::new(doc))));
            }
        }
        PublicOffer::Files { paths, names } => {
            let collection = Collection::read(paths, names, store)
                .inspect_err(|why| eprintln!("Linux cannot start this drag. {why}"))
                .ok()?;
            providers.push(deferred(Public::Files(Arc::new(collection))));
        }
    }
    match providers.len() {
        0 => None,
        1 => providers.pop(),
        _ => Some(gdk::ContentProvider::new_union(&providers)),
    }
}

#[derive(Clone)]
enum Public {
    Html(Arc<Document>),
    Files(Arc<Collection>),
}

glib::wrapper! {
    pub struct Deferred(ObjectSubclass<imp::Deferred>) @extends gdk::ContentProvider;
}

fn deferred(public: Public) -> gdk::ContentProvider {
    use glib::subclass::prelude::*;
    let provider: Deferred = glib::Object::new();
    assert!(provider.imp().public.set(public).is_ok());
    provider.upcast()
}

fn error(message: &str) -> glib::Error {
    glib::Error::new(gio::IOErrorEnum::Failed, message)
}

mod imp {
    use super::*;
    use gdk::subclass::prelude::*;
    use std::{cell::OnceCell, future::Future, pin::Pin};

    #[derive(Default)]
    pub struct Deferred {
        pub(super) public: OnceCell<Public>,
    }

    #[glib::object_subclass]
    impl ObjectSubclass for Deferred {
        const NAME: &'static str = "ExactLinkContent";
        type Type = super::Deferred;
        type ParentType = gdk::ContentProvider;
    }
    impl ObjectImpl for Deferred {}
    impl ContentProviderImpl for Deferred {
        fn formats(&self) -> gdk::ContentFormats {
            match self.public.get() {
                Some(Public::Html(_)) => gdk::ContentFormats::new(&["text/html"]),
                Some(Public::Files(_)) => {
                    // Advertising the GType itself would require synchronous
                    // materialization. Request only the platform serializers.
                    let formats = gdk::ContentFormats::for_type(gdk::FileList::static_type())
                        .union_serialize_mime_types();
                    let names = [
                        "application/vnd.portal.filetransfer",
                        "application/vnd.portal.files",
                        "text/uri-list",
                    ];
                    gdk::ContentFormats::new(
                        &names
                            .into_iter()
                            .filter(|m| formats.contain_mime_type(m))
                            .collect::<Vec<_>>(),
                    )
                }
                None => gdk::ContentFormats::new(&[]),
            }
        }

        fn write_mime_type_future(
            &self,
            mime: &str,
            stream: &gio::OutputStream,
            priority: glib::Priority,
        ) -> Pin<Box<dyn Future<Output = Result<(), glib::Error>> + 'static>> {
            let stream = stream.clone();
            let mime = mime.to_owned();
            let public = self
                .public
                .get()
                .filter(|_| self.formats().contain_mime_type(&mime))
                .cloned();
            Box::pin(async move {
                let public = public.ok_or_else(|| error("unknown link representation"))?;
                match public {
                    Public::Html(doc) => {
                        let bytes = gio::spawn_blocking(move || doc.bytes())
                            .await
                            .map_err(|_| error("HTML transfer interrupted"))?;
                        let (_, _, err) = stream
                            .write_all_future(bytes, priority)
                            .await
                            .map_err(|(_, e)| e)?;
                        if let Some(e) = err {
                            return Err(e);
                        }
                        Ok(())
                    }
                    Public::Files(collection) => {
                        let files = collection.clone();
                        let paths = gio::spawn_blocking(move || files.paths())
                            .await
                            .map_err(|_| error("file transfer interrupted"))?
                            .inspect_err(|why| eprintln!("Linux cannot finish this drag: {why}"))
                            .map_err(|e| error(&e))?;
                        let files: Vec<_> = paths.into_iter().map(gio::File::for_path).collect();
                        let value = gdk::FileList::from_array(&files).to_value();
                        gdk::content_serialize_future(&stream, &mime, &value, priority).await
                    }
                }
            })
        }
    }
}

#[cfg(test)]
#[path = "provider_tests.rs"]
mod tests;
