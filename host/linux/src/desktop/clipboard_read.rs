//! Answer the clipboard package in the window that sent the call (LLP 1172.008 E3).
use crate::providers::{Json, Notice, Package, Sender};
#[cfg(feature = "clipboard-image")]
use exact_module_schema::local::clipboard::WRITE_IMAGE;
use exact_module_schema::local::clipboard::{CHANGES, MAX_READ_BYTES, READ_TEXT};
use futures_channel::mpsc::{unbounded, UnboundedReceiver};
use futures_util::{
    future::{select, Either},
    StreamExt,
};
use gtk4::{gdk, glib, prelude::*, Window};
use serde_json::json;
use std::time::Duration;

#[cfg(feature = "clipboard-image")]
pub(super) mod image;
#[cfg(feature = "clipboard-rich")]
mod rich;

/// The app that copied the text sends it, and may have stopped answering.
const WAIT: Duration = Duration::from_secs(5);

impl Package {
    pub fn clipboard_reader(bytes: &[u8]) -> Result<Self, String> {
        Self::linked(bytes, || unreachable!("the window reads the clipboard"))
    }
}

/// The calls that use the clipboard, and the reads that wait for its owner. Dropping them ends them.
pub(super) struct Reads {
    pub requests: UnboundedReceiver<Notice>,
    pub wait: Duration,
    #[cfg(feature = "clipboard-image")]
    pub pictures: image::Pictures,
}

impl Reads {
    pub fn new(requests: UnboundedReceiver<Notice>) -> Self {
        let wait = WAIT;
        Self {
            requests,
            wait,
            #[cfg(feature = "clipboard-image")]
            pictures: Default::default(),
        }
    }

    /// Starts the calls in their order, and answers each read when its text arrives, whatever
    /// the window shows meanwhile. `write` does the calls that have no operation here.
    pub async fn serve(self, parent: &Window, write: impl Fn(Notice)) {
        let (wait, write) = (self.wait, &write);
        #[cfg(feature = "clipboard-image")]
        let pictures = &self.pictures;
        let answer = |notice| async move {
            let mut request = match notice {
                Notice::Read(request) => request,
                notice => {
                    #[cfg(feature = "clipboard-image")]
                    pictures.supersede();
                    return write(notice);
                }
            };
            if request.operation == CHANGES {
                if let Some(page) = request.sender().filter(|_| request.live()) {
                    follow(parent, page).await;
                }
                return;
            }
            // Reading for a call that has ended could still show the person a system notice.
            let result = if !request.live() || !parent.is_mapped() || !parent.is_active() {
                Err(format!("{} requires the active window", request.operation))
            } else if request.operation == READ_TEXT {
                text(parent, wait).await.map(|text| json!({ "text": text }))
            } else {
                #[cfg(feature = "clipboard-image")]
                if request.operation == WRITE_IMAGE {
                    let result = pictures.write(parent, &request).await;
                    return request.finish(result);
                }
                #[cfg(feature = "clipboard-image")]
                pictures.supersede();
                #[cfg(feature = "clipboard-rich")]
                let result = rich::write(parent, &request.operation, &request.arguments);
                #[cfg(not(feature = "clipboard-rich"))]
                let result = Err(format!("{} is not linked", request.operation));
                result
            };
            request.finish(result);
        };
        self.requests.for_each_concurrent(None, answer).await
    }
}

/// The kinds that the clipboard's owner offers. This asks it for no content.
fn kinds(clipboard: &gdk::Clipboard) -> Json {
    let offered = clipboard.formats();
    let (url, html) = ["text/uri-list", "text/html"]
        .map(|kind| offered.contain_mime_type(kind))
        .into();
    let read = offered.union_deserialize_types();
    json!({
        "text": read.contains_type(String::static_type()),
        "url": url,
        "html": html,
        "image": read.contains_type(gdk::Texture::static_type()),
    })
}

/// Sends the kinds now, and again when they differ in the active window, until the page leaves.
async fn follow(parent: &Window, page: Sender<Json>) {
    let clipboard = parent.clipboard();
    let (tell, mut told) = unbounded();
    let changed = {
        let tell = tell.clone();
        clipboard.connect_changed(move |_| drop(tell.unbounded_send(())))
    };
    let active = {
        let tell = tell.clone();
        parent.connect_is_active_notify(move |_| drop(tell.unbounded_send(())))
    };
    let _signals = Signals(vec![
        (clipboard.clone().upcast(), Some(changed)),
        (parent.clone().upcast(), Some(active)),
    ]);
    page.on_close(move || drop(tell.unbounded_send(())));
    let mut shown = None;
    while !page.closed() {
        if shown.is_none() || parent.is_active() {
            let now = kinds(&clipboard);
            if shown.as_ref() != Some(&now) {
                let _ = page.send(now.clone());
                shown = Some(now);
            }
        }
        told.next().await;
    }
}

/// Ends its handlers when the page leaves or the window closes.
struct Signals(Vec<(glib::Object, Option<glib::SignalHandlerId>)>);

impl Drop for Signals {
    fn drop(&mut self) {
        for (object, handler) in &mut self.0 {
            object.disconnect(handler.take().expect("one handler"));
        }
    }
}

async fn text(parent: &Window, wait: Duration) -> Result<Option<String>, String> {
    let clipboard = parent.clipboard();
    // An empty clipboard, or one that holds only pictures or files, offers no text.
    let offered = clipboard.formats().union_deserialize_types();
    if !offered.contains_type(String::static_type()) {
        return Ok(None);
    }
    let read = Box::pin(clipboard.read_text_future());
    let text = match select(read, glib::timeout_future(wait)).await {
        Either::Left((Ok(text), _)) => text.unwrap_or_default(),
        Either::Left((Err(e), _)) => return Err(format!("Cannot read the clipboard: {e}")),
        Either::Right(_) => return Err("The app that copied the text does not answer".into()),
    };
    if text.len() > MAX_READ_BYTES {
        return Err("The clipboard holds more than 1 MiB of text".into());
    }
    Ok((!text.is_empty()).then(|| text.into()))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::answer::{Mail, Mailbox};
    use crate::desktop::{editor, native::DialogSlot, views};
    #[cfg(feature = "clipboard-rich")]
    use crate::providers::{tests::clipboard_app, Services};
    use crate::providers::{tests::Pasting, Fields};
    #[cfg(feature = "clipboard-rich")]
    use exact_module_schema::Target;
    use gtk4::gdk::{subclass::prelude::*, ContentFormats, ContentProvider, Texture};
    use std::{cell::Cell, future::Future, pin::Pin, rc::Rc, sync::Arc, time::Instant};

    #[gtk4::test]
    #[ignore = "requires a GTK display with xdotool"]
    fn the_window_reads_text_of_at_most_one_mebibyte() {
        let window = Window::new();
        window.present();
        let clipboard = window.clipboard();
        let read = || glib::MainContext::default().block_on(text(&window, WAIT));
        let picture = {
            let pixels = glib::Bytes::from_static(&[0; 4]);
            let format = gtk4::gdk::MemoryFormat::R8g8b8a8;
            let texture: Texture = gtk4::gdk::MemoryTexture::new(1, 1, format, &pixels, 4).upcast();
            ContentProvider::for_value(&texture.to_value())
        };
        clipboard.set_content(None::<&ContentProvider>).unwrap();
        assert_eq!(read(), Ok(None));
        clipboard.set_content(Some(&picture)).unwrap();
        assert_eq!(read(), Ok(None));
        clipboard.set_text("");
        assert_eq!(read(), Ok(None));
        clipboard.set_text("npm run build\n");
        assert_eq!(read(), Ok(Some("npm run build\n".into())));
        clipboard.set_text(&"é".repeat(MAX_READ_BYTES / 2));
        assert_eq!(read().unwrap().unwrap().len(), MAX_READ_BYTES);
        clipboard.set_text(&"a".repeat(MAX_READ_BYTES + 1));
        assert!(read().unwrap_err().contains("more than 1 MiB"));
        window.close();
    }

    /// An app that owns the clipboard and has stopped answering.
    #[derive(Default)]
    pub struct Silent(Cell<usize>);

    #[glib::object_subclass]
    impl ObjectSubclass for Silent {
        const NAME: &'static str = "ExactSilentOwner";
        type Type = SilentOwner;
        type ParentType = ContentProvider;
    }

    impl ObjectImpl for Silent {}

    impl ContentProviderImpl for Silent {
        fn formats(&self) -> ContentFormats {
            ContentFormats::new(&["text/plain;charset=utf-8"])
        }

        fn write_mime_type_future(
            &self,
            _: &str,
            _: &gtk4::gio::OutputStream,
            _: glib::Priority,
        ) -> Pin<Box<dyn Future<Output = Result<(), glib::Error>> + 'static>> {
            self.0.set(self.0.get() + 1);
            Box::pin(std::future::pending())
        }
    }

    glib::wrapper! {
        pub struct SilentOwner(ObjectSubclass<Silent>) @extends ContentProvider;
    }

    fn pause(time: Duration) {
        glib::MainContext::default().block_on(glib::timeout_future(time));
    }

    fn until(what: &str, mut done: impl FnMut() -> bool) {
        let end = Instant::now() + Duration::from_secs(20);
        while !done() {
            assert!(Instant::now() < end, "waited too long for {what}");
            pause(Duration::from_millis(10));
        }
    }

    /// Shows the window and gives it the focus. A display without a window manager gives a new
    /// window none once another test has moved the focus.
    fn focus(window: &Window) {
        let title = format!("Clipboard-{}-{:p}", std::process::id(), window.as_ptr());
        window.set_title(Some(&title));
        window.present();
        until("the window", || window.is_mapped());
        if !gdk::Display::default().unwrap().backend().is_wayland() {
            let mut xdotool = std::process::Command::new("xdotool");
            let window = ["search", "--sync", "--onlyvisible", "--name", &title];
            let mut xdotool = xdotool.args(window).arg("windowfocus").spawn().unwrap();
            until("xdotool", || {
                let ended = xdotool.try_wait().unwrap();
                ended.inspect(|status| assert!(status.success())).is_some()
            });
        }
        until("the focus", || window.is_active());
    }

    fn edit(_: &str, _: &str, _: &Fields) -> Result<editor::Action, String> {
        let editor = editor::Editor {
            title: "Edit".into(),
            content: gtk4::Label::new(None).upcast(),
            finish: Box::new(|_| "edited".to_owned()),
        };
        Ok(editor.encode())
    }

    fn editing() -> bool {
        let mut windows = Window::list_toplevels().into_iter();
        windows.any(|w| {
            let w = w.downcast::<Window>().unwrap();
            w.title().as_deref() == Some("Edit") && w.is_mapped()
        })
    }

    /// Drops what the window awaits, as closing it does.
    fn end(serving: glib::JoinHandle<()>) {
        serving.abort();
    }

    #[gtk4::test]
    #[ignore = "requires a GTK display with xdotool"]
    fn a_silent_owner_holds_up_no_dialog_and_ends_with_its_limit_or_the_window() {
        const LIMIT: Duration = Duration::from_millis(1500);
        let app = Pasting::new();
        let mut calls = app.services();
        let factories = [views::Bindings {
            package: "local/meter",
            views: &[],
            present: Some(edit),
        }];
        let registry = views::Registry::bind(&app.plan, &calls, &factories).unwrap();
        let (window, root) = (Window::new(), gtk4::Overlay::new());
        let page = gtk4::ScrolledWindow::new();
        root.set_child(Some(&page));
        window.set_child(Some(&root));
        focus(&window);
        let card = Rc::new(DialogSlot::new(&root));
        let serve = |calls: &mut _| {
            let inbox = editor::Inbox::connect(calls, &factories, &registry).unwrap();
            let mut inbox = inbox.unwrap();
            inbox.reads.as_mut().unwrap().wait = LIMIT;
            let (window, card) = (window.clone(), card.clone());
            glib::spawn_future_local(async move { editor::serve(Some(inbox), &window, card).await })
        };
        let mail = Arc::new(Mailbox::default());
        let replies = || {
            let replies = mail.take(true).into_iter().map(|mail| match mail {
                Mail::Called(key, reply) => (key, reply.map_err(|e| e.message)),
                _ => panic!("expected a reply"),
            });
            replies.collect::<Vec<_>>()
        };
        let owner: SilentOwner = glib::Object::new();
        let clipboard = window.clipboard();
        clipboard.set_content(Some(&owner)).unwrap();

        let serving = serve(&mut calls);
        until("the focus", || calls.foreground.active());
        app.press(&mut calls, 1, "readText", &mail);
        until("the owner", || owner.imp().0.get() == 1);
        app.press(&mut calls, 2, "read", &mail);
        until("the dialog", editing);
        assert!(replies().is_empty(), "the dialog waited for the read");
        pause(LIMIT);
        let replied = replies();
        let [(1, Err(refusal))] = &replied[..] else {
            panic!("expected one refused read, got {replied:?}")
        };
        assert!(refusal.contains("does not answer"), "{refusal}");
        assert!(editing(), "the read closed the dialog");
        end(serving);
        until("the dialog's end", || !editing());
        focus(&window);

        // A press inside a dialog of the page reads too.
        let serving = serve(&mut calls);
        until("the focus", || calls.foreground.active());
        card.display(&page, true);
        assert!(card.is_open());
        clipboard.set_text("npm run build");
        app.press(&mut calls, 3, "readText", &mail);
        pause(LIMIT / 2);
        assert!(matches!(&replies()[..], [(3, Ok(_))]));

        clipboard.set_content(Some(&owner)).unwrap();
        app.press(&mut calls, 4, "readText", &mail);
        until("the owner", || owner.imp().0.get() == 2);
        end(serving);
        pause(LIMIT * 2);
        assert!(replies().is_empty(), "the read outlived its window");
        window.close();
    }

    /// Names the file where a second process of this test writes what it reads.
    #[cfg(feature = "clipboard-rich")]
    const READER: &str = "EXACT_CLIPBOARD_READER";

    #[cfg(feature = "clipboard-rich")]
    fn read_as_another_app(file: &std::ffi::OsStr) {
        let display = gdk::Display::default().unwrap();
        let clipboard = display.clipboard();
        // Wayland offers the clipboard only to the window that has the focus.
        if display.backend().is_wayland() {
            Window::new().present();
        }
        until("the owner", || !clipboard.formats().mime_types().is_empty());
        let mut kinds = serde_json::Map::new();
        let kinds_read = [
            "text/uri-list",
            "text/html",
            "text/plain;charset=utf-8",
            "image/png",
        ];
        for kind in kinds_read {
            if !clipboard.formats().contain_mime_type(kind) {
                continue;
            }
            let read = async {
                let (stream, _) = clipboard
                    .read_future(&[kind], glib::Priority::DEFAULT)
                    .await?;
                stream
                    .read_bytes_future(1 << 16, glib::Priority::DEFAULT)
                    .await
            };
            let bytes = glib::MainContext::default().block_on(read).unwrap();
            let held = match String::from_utf8(bytes.to_vec()) {
                Ok(text) => text.into(),
                Err(_) => json!(&bytes[..]),
            };
            kinds.insert(kind.into(), held);
        }
        std::fs::write(file, Json::Object(kinds).to_string()).unwrap();
    }

    /// What another app finds on the clipboard, which this process must meanwhile serve.
    #[cfg(feature = "clipboard-rich")]
    fn found(test: &str) -> Json {
        let dir = tempfile::tempdir().unwrap();
        let file = dir.path().join("kinds");
        let mut reader = std::process::Command::new(std::env::current_exe().unwrap())
            .args(["--ignored", "--exact", test])
            .env(READER, &file)
            .spawn()
            .unwrap();
        let end = Instant::now() + Duration::from_secs(20);
        let status = loop {
            if let Some(status) = reader.try_wait().unwrap() {
                break status;
            }
            assert!(Instant::now() < end, "the reader does not end");
            pause(Duration::from_millis(10));
        };
        assert!(status.success());
        serde_json::from_slice(&std::fs::read(file).unwrap()).unwrap()
    }

    /// An app of `clipboard_app` in a window that has the focus.
    #[cfg(feature = "clipboard-rich")]
    struct Page {
        host: std::cell::RefCell<crate::Host<Services, ()>>,
        window: Window,
        serving: Option<glib::JoinHandle<()>>,
    }

    #[cfg(feature = "clipboard-rich")]
    impl Page {
        fn open(app: &str) -> Self {
            let (plan, bytes, grants) = clipboard_app(app);
            let package = Package::clipboard_reader(&bytes).unwrap();
            let mut calls =
                Services::start(&plan, vec![package], grants, None, Target::Linux).unwrap();
            let registry = views::Registry::bind(&plan, &calls, &[]).unwrap();
            #[cfg_attr(not(feature = "clipboard-image"), allow(unused_mut))]
            let mut inbox = editor::Inbox::connect(&mut calls, &[], &registry).unwrap();
            #[cfg(feature = "clipboard-image")]
            if app == "image" {
                let reads = inbox.as_mut().unwrap().reads.as_mut().unwrap();
                reads.pictures = image::tests::pictures(&plan);
            }
            let foreground = calls.foreground.clone();
            let window = Window::new();
            focus(&window);
            let none = None::<&ContentProvider>;
            window.clipboard().set_content(none).unwrap();
            let card = Rc::new(DialogSlot::new(&gtk4::Overlay::new()));
            let serving = {
                let window = window.clone();
                glib::spawn_future_local(async move { editor::serve(inbox, &window, card).await })
            };
            until("the focus", || foreground.active());

            let links = exact_linux_api::providers::links(&plan);
            let host =
                crate::Host::<Services, ()>::boot_product(plan, "/", calls, (), (480, 720), links);
            Self {
                host: host.unwrap().into(),
                window,
                serving: Some(serving),
            }
        }

        fn text(&self, id: &str) -> Option<String> {
            let mut host = self.host.borrow_mut();
            host.settle().unwrap();
            host.frame().unwrap();
            host.text(id)
        }

        fn shows(&self, id: &str, expected: &str) {
            until(expected, || self.text(id).as_deref() == Some(expected));
        }

        fn press(&self, id: &str) {
            until("the focus", || self.window.is_active());
            let mut host = self.host.borrow_mut();
            let button = host.find(id).unwrap();
            host.press(button).unwrap();
            host.settle().unwrap();
        }

        fn has(&self, id: &str) -> bool {
            self.host.borrow().find(id).is_some()
        }
    }

    #[cfg(feature = "clipboard-rich")]
    impl Drop for Page {
        fn drop(&mut self) {
            end(self.serving.take().unwrap());
            self.window.close();
        }
    }

    #[gtk4::test]
    #[ignore = "requires a GTK display with xdotool"]
    #[cfg(feature = "clipboard-rich")]
    fn another_app_reads_each_kind_and_the_page_follows_them() {
        if let Some(file) = std::env::var_os(READER) {
            return read_as_another_app(&file);
        }
        let page = Page::open("copy");
        let clipboard = page.window.clipboard();
        let name =
            "desktop::clipboard_read::tests::another_app_reads_each_kind_and_the_page_follows_them";
        let html = |html: &str| {
            format!(r#"<meta http-equiv="content-type" content="text/html; charset=utf-8">{html}"#)
        };
        page.shows("offered", "nothing");
        assert!(!page.has("paste"));

        page.press("message");
        page.shows("copied", "<b>Tea</b> at four");
        page.shows("offered", "text html");
        assert!(page.has("paste"));
        assert_eq!(
            found(name),
            json!({
                "text/html": html("<b>Tea</b> at four"),
                "text/plain;charset=utf-8": "*Tea* at four",
            })
        );
        page.press("derived");
        page.shows("copied", "<b>Tea</b> at five");
        assert_eq!(found(name)["text/plain;charset=utf-8"], "Tea at five");
        page.press("address");
        page.shows("offered", "text url html");
        assert_eq!(
            found(name),
            json!({
                "text/uri-list": "https://example.org/k%C3%A4se?a=1&b=2\r\n",
                "text/html": html(
                    r#"<a href="https://example.org/käse?a=1&amp;b=2">Käse &amp; Tee</a>"#
                ),
                "text/plain;charset=utf-8": "https://example.org/käse?a=1&b=2",
            })
        );
        page.press("bare");
        page.shows("offered", "text url");
        assert_eq!(
            found(name),
            json!({
                "text/uri-list": "https://example.org/a\r\n",
                "text/plain;charset=utf-8": "https://example.org/a",
            })
        );

        // The clipboard changes without the app.
        clipboard.set_text("npm run build");
        page.shows("offered", "text");
        let pixels = glib::Bytes::from_static(&[0; 4]);
        let format = gdk::MemoryFormat::R8g8b8a8;
        let picture: Texture = gdk::MemoryTexture::new(1, 1, format, &pixels, 4).upcast();
        clipboard.set_texture(&picture);
        page.shows("offered", "image");
        assert!(!page.has("paste"));
    }

    #[gtk4::test]
    #[ignore = "requires a GTK display with xdotool"]
    #[cfg(feature = "clipboard-image")]
    fn another_app_reads_a_copied_picture_without_its_metadata() {
        if let Some(file) = std::env::var_os(READER) {
            return read_as_another_app(&file);
        }
        let page = Page::open("image");
        let clipboard = page.window.clipboard();
        let name = "desktop::clipboard_read::tests::another_app_reads_a_copied_picture_without_its_metadata";
        // The photo is stored on its side, 32 by 16 pixels, with red to the left of blue.
        for (button, size, first, last) in [
            ("photo", (16, 32), [255, 0, 0], [0, 0, 255]),
            ("badge", (2, 1), [255, 0, 0], [0, 255, 0]),
        ] {
            clipboard.set_text("Tea");
            page.press(button);
            until(button, || {
                clipboard.formats().contain_mime_type("image/png")
            });
            let held = found(name);
            let kinds: Vec<_> = held.as_object().unwrap().keys().collect();
            assert_eq!(kinds, ["image/png"]);
            let png: Vec<u8> = serde_json::from_value(held["image/png"].clone()).unwrap();
            let text = String::from_utf8_lossy(&png);
            for private in ["taken at home", "private note", "eXIf", "tEXt"] {
                assert!(!text.contains(private), "{button} holds {private}");
            }
            let mut picture = png::Decoder::new(std::io::Cursor::new(&png))
                .read_info()
                .unwrap();
            assert_eq!(picture.info().size(), size, "{button}");
            let mut pixels = vec![0; picture.output_buffer_size().unwrap()];
            picture.next_frame(&mut pixels).unwrap();
            for (corner, wanted) in [(&pixels[..3], first), (&pixels[pixels.len() - 3..], last)] {
                let near = corner.iter().zip(wanted).all(|(a, b)| a.abs_diff(b) < 8);
                assert!(near, "{button}: {corner:?} is not {wanted:?}");
            }
        }
    }

    #[gtk4::test]
    #[ignore = "requires a GTK display with xdotool"]
    #[cfg(all(feature = "clipboard", feature = "clipboard-rich"))]
    fn a_press_reads_and_writes_the_clipboard_in_its_order() {
        if let Some(file) = std::env::var_os(READER) {
            return read_as_another_app(&file);
        }
        let page = Page::open("order");
        let name =
            "desktop::clipboard_read::tests::a_press_reads_and_writes_the_clipboard_in_its_order";
        let plain = |text: &str| json!({ "text/plain;charset=utf-8": text });

        page.press("plain-last");
        page.shows("offered", "text");
        assert_eq!(found(name), plain("Tea at five"));
        page.press("link-last");
        page.shows("held", "Tea at six");
        page.shows("offered", "a link");
        assert_eq!(
            found(name),
            json!({
                "text/uri-list": "https://example.org/tea\r\n",
                "text/plain;charset=utf-8": "https://example.org/tea",
            })
        );
        page.press("plain-after-read");
        page.shows("held", "https://example.org/cake");
        page.shows("offered", "text");
        assert_eq!(found(name), plain("Tea at seven"));
    }

    #[gtk4::test]
    #[ignore = "requires a GTK display with xdotool"]
    #[cfg(all(feature = "clipboard", feature = "clipboard-rich", feature = "origin"))]
    fn another_app_reads_what_a_window_with_a_collection_copies() {
        use crate::desktop::{origin::tests::clipboard::Notes, worker::Action};
        if let Some(file) = std::env::var_os(READER) {
            return read_as_another_app(&file);
        }
        let name = "desktop::clipboard_read::tests::another_app_reads_what_a_window_with_a_collection_copies";
        let window = Window::new();
        focus(&window);
        let none = None::<&ContentProvider>;
        window.clipboard().set_content(none).unwrap();
        let mut foreground = None;
        let mut serving = None;
        let mut notes = Notes::open(|plan, calls| {
            let registry = views::Registry::bind(plan, calls, &[]).unwrap();
            let inbox = editor::Inbox::connect(calls, &[], &registry).unwrap();
            foreground = Some(calls.foreground.clone());
            let card = Rc::new(DialogSlot::new(&gtk4::Overlay::new()));
            let window = window.clone();
            serving = Some(glib::spawn_future_local(async move {
                editor::serve(inbox, &window, card).await
            }));
        });
        let foreground = foreground.unwrap();
        until("the focus", || foreground.active());
        let input = notes.input.clone();
        let mut shows = |text: &str| {
            let end = Instant::now() + Duration::from_secs(20);
            while !notes.shows(text) {
                assert!(Instant::now() < end, "waited too long for {text}");
                pause(Duration::from_millis(10));
            }
            notes.target(text)
        };
        shows("nothing");
        input.send(Action::Press(shows("Copy a message"))).unwrap();
        shows("<b>Tea</b> at four");
        shows("text html");
        assert_eq!(found(name)["text/plain;charset=utf-8"], "*Tea* at four");
        input.send(Action::Press(shows("Copy a link"))).unwrap();
        shows("text url html");
        assert_eq!(found(name)["text/uri-list"], "https://example.org/tea\r\n");
        input.send(Action::Press(shows("Copy the text"))).unwrap();
        shows("text");
        assert_eq!(
            found(name),
            json!({ "text/plain;charset=utf-8": "Tea at five" })
        );
        end(serving.unwrap());
        window.close();
    }

    #[gtk4::test]
    #[ignore = "requires a GTK display with xdotool"]
    #[cfg(feature = "clipboard-rich")]
    fn the_page_learns_the_kinds_when_its_window_becomes_active_again() {
        let page = Page::open("copy");
        let clipboard = page.window.clipboard();
        clipboard.set_text("npm run build");
        page.shows("offered", "text");

        let other = Window::new();
        focus(&other);
        until("the page loses it", || !page.window.is_active());
        clipboard.set_content(None::<&ContentProvider>).unwrap();
        while glib::MainContext::default().iteration(false) {}
        assert_eq!(page.text("offered").as_deref(), Some("text"));

        other.destroy();
        focus(&page.window);
        page.shows("offered", "nothing");
    }
}
