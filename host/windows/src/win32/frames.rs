//! A web view in place of each `iframe` (LLP 1271.009).
//!
//! WebView2 answers on the window's thread, through its message loop. A call to
//! it can deliver other messages, so nothing here stays borrowed across one.
use super::{forms::cut, Display, Message, Port, Sender, Targets};
use crate::frames::{Content, Heard, Measured, Shown, Web};
use display::host::pages::Ask;
use std::{
    cell::{Cell, RefCell},
    rc::{Rc, Weak},
    sync::Arc,
    time::{Duration, Instant},
};
use webview2_com::{Microsoft::Web::WebView2::Win32::*, *};
use windows::{
    core::{w, Interface, Result, HSTRING, PCWSTR, PWSTR},
    Win32::{
        Foundation::*,
        Graphics::Gdi::{CreateFontIndirectW, DeleteObject, HFONT},
        UI::{
            HiDpi::{GetDpiForWindow, SystemParametersInfoForDpi},
            Input::KeyboardAndMouse::{GetFocus, SetFocus},
            WindowsAndMessaging::*,
        },
    },
};

/// The engine has placed the frames anew.
const PLACED: u32 = WM_APP + 51;

const MISSING: &str = "This part needs the Microsoft Edge WebView2 Runtime. Install it from https://developer.microsoft.com/microsoft-edge/webview2, then open this app again.";
const UNAVAILABLE: &str = "This document is unavailable.";
const STOPPED: &str = "This page stopped working.";

/// What a document can say to the app: texts of so many bytes, and so many in a second.
const LONGEST: usize = 4096;
const EACH_SECOND: u32 = 64;
/// How many posts wait for documents that are loading.
const WAITING: usize = 64;

/// The content security policy does not cover WebRTC. This runs first in each frame of an app's
/// document.
const NO_CALLS: PCWSTR =
    w!("delete window.RTCPeerConnection; delete window.webkitRTCPeerConnection");

/// The width that the document has and the height that it needs, in pixels. A scroll bar
/// would take a part of that width.
const MEASURE: &str = r#"(() => {
  const root = document.documentElement, body = document.body, was = root.style.overflow;
  root.style.overflow = "hidden";
  const below = parseFloat(getComputedStyle(body).marginBottom) || 0;
  const height = body.getBoundingClientRect().top + scrollY
    + Math.max(body.scrollHeight, body.offsetHeight) + below;
  root.style.overflow = was;
  return [innerWidth, Math.max(1, Math.ceil(height))].map(n => n * devicePixelRatio);
})()"#;

/// What the engine's thread left for the window.
#[derive(Default)]
pub(crate) struct Pending {
    shown: Arc<[Shown]>,
    asks: Vec<(u64, Ask)>,
}

/// Tell the window where the frame just shown has its web views, and what the app asked of them.
pub(super) fn publish<C: crate::Sources>(
    handle: usize,
    display: &mut Display<C>,
) -> std::result::Result<(), String> {
    // To load a document again changes what the frame shows.
    let asks = display.asks();
    let shown = display.frames();
    let mut slot = display.view.targets.frames.lock().unwrap();
    if slot.shown == shown && asks.is_empty() {
        return Ok(());
    }
    slot.shown = shown;
    slot.asks.extend(asks);
    unsafe { PostMessageW(Some(HWND(handle as _)), PLACED, WPARAM(0), LPARAM(0)) }
        .map_err(|e| e.to_string())
}

/// The number of a frame's window among the children of the app's window.
fn name(node: u32) -> usize {
    node as usize + 1
}

/// What a frame says in place of its document.
pub(super) fn says(parent: HWND, node: u32) -> String {
    let mut text = [0; 512];
    let read = |window| unsafe { GetWindowTextW(window, &mut text) };
    let length = window(parent, node).map_or(0, read);
    String::from_utf16_lossy(&text[..length as usize])
}

/// The window that has the content of an `iframe`.
pub(super) fn window(parent: HWND, node: u32) -> Result<HWND> {
    unsafe { GetDlgItem(Some(parent), name(node) as i32) }
}

/// The `iframe` whose content is in `window`.
pub(super) fn node(parent: HWND, window: HWND) -> Option<u32> {
    let node = unsafe { GetDlgCtrlID(window) }
        .checked_sub(1)?
        .try_into()
        .ok()?;
    (self::window(parent, node).ok()? == window).then_some(node)
}

pub(super) struct Frames(Rc<Engine>);

/// The one WebView2 environment of a window, started for its first document.
struct Engine {
    web: Option<Arc<Web>>,
    tx: Sender<Message>,
    targets: Targets,
    runtime: RefCell<Runtime>,
    open: RefCell<Vec<Rc<Open>>>,
    /// Posts to documents that cannot hear yet come first.
    asks: RefCell<Vec<(u64, Ask)>>,
    placing: Cell<bool>,
    again: Cell<bool>,
}

enum Runtime {
    Unasked,
    Starting,
    Ready(ICoreWebView2Environment),
    Missing,
}

/// Whether a document and the app hear each other.
#[derive(Clone, Copy, Default, PartialEq)]
enum Talk {
    #[default]
    Opens,
    Hears,
    Ended,
}

/// One `iframe`. The window says why when no web view covers it.
struct Open {
    engine: Weak<Engine>,
    window: HWND,
    shown: RefCell<Shown>,
    /// The last size at which the page had it.
    size: Cell<(i32, i32)>,
    /// None until WebView2 has made what it was asked for.
    view: RefCell<Option<(ICoreWebView2Controller, ICoreWebView2)>>,
    asked: Cell<bool>,
    /// The web view is for a page of the web, and not for a document of the app.
    web: Cell<bool>,
    /// The browser of the web view ended. The next web view starts another one.
    lost: Cell<bool>,
    /// The document whose process ended. It stays so until the app loads it again.
    stopped: Cell<Option<u64>>,
    /// The document of the app on its way into the web view, then the number of its navigation.
    /// Another one waits for the end of it. For a page of the web, the last navigation counts.
    sent: Cell<Option<u64>>,
    navigation: Cell<Option<u64>>,
    /// The page of the web that the app asked for is there, or it failed.
    begun: Cell<bool>,
    loaded: Cell<bool>,
    /// The number of the document in the web view, and how far it is.
    talk: Cell<(u64, Talk)>,
    /// How many messages came in the second that began then.
    came: Cell<Option<(Instant, u32)>>,
    font: Cell<HFONT>,
}

impl Frames {
    pub fn new(web: Option<Arc<Web>>, tx: Sender<Message>, targets: Targets) -> Self {
        Self(Rc::new(Engine {
            web,
            tx,
            targets,
            runtime: RefCell::new(Runtime::Unasked),
            open: RefCell::default(),
            asks: RefCell::default(),
            placing: Cell::default(),
            again: Cell::default(),
        }))
    }

    /// Whether the message was for the frames alone.
    pub unsafe fn handle(&self, port: &Port, message: u32) -> bool {
        let parent = HWND(port.hwnd);
        match message {
            PLACED => {
                self.0.place(parent);
                return true;
            }
            // The page takes the keyboard back from a document.
            WM_LBUTTONDOWN => {
                let focus = GetFocus();
                let within = |open: &Rc<Open>| IsChild(open.window, focus).as_bool();
                let within = self.0.open.borrow().iter().any(within);
                if within {
                    let _ = SetFocus(Some(parent));
                }
            }
            WM_MOVE => {
                let open = self.0.open.borrow().clone();
                for (controller, _) in open.iter().filter_map(|open| open.view()) {
                    let _ = controller.NotifyParentWindowPositionChanged();
                }
            }
            _ => (),
        }
        false
    }
}

impl Engine {
    unsafe fn place(self: &Rc<Self>, parent: HWND) {
        // A call to WebView2 can hand this thread the next message before it returns.
        self.again.set(true);
        if self.placing.replace(true) {
            return;
        }
        while self.again.replace(false) {
            self.arrange(parent);
        }
        self.placing.set(false);
    }

    unsafe fn arrange(self: &Rc<Self>, parent: HWND) {
        let (shown, asks) = {
            let mut slot = self.targets.frames.lock().unwrap();
            (slot.shown.clone(), std::mem::take(&mut slot.asks))
        };
        self.asks.borrow_mut().extend(asks);
        let last = self.open.borrow().clone();
        let mut placed = Vec::new();
        for next in shown.iter() {
            let node = |open: &&Rc<Open>| open.shown.borrow().node == next.node;
            let open = match last.iter().find(node) {
                Some(open) => Ok(open.clone()),
                None => Open::new(self, parent, next.node),
            };
            match open {
                Ok(open) => placed.push((open, next)),
                Err(e) => eprintln!("Windows made no window for an iframe: {e}"),
            }
        }
        let open = placed.iter().map(|(open, _)| open.clone()).collect();
        // The frames that the page removed close here.
        drop((last, self.open.replace(open)));
        for (open, next) in placed {
            open.check(open.place(next.clone()));
        }
        self.answer();
    }

    /// Load pages again, and give each document that hears the app what the app posted to it.
    unsafe fn answer(&self) {
        let open = self.open.borrow().clone();
        let mut later = Vec::new();
        for (document, ask) in self.asks.take() {
            // The page has replaced the others.
            let shows = |open: &&Rc<Open>| open.shown.borrow().document == document;
            let Some(open) = open.iter().find(shows) else {
                continue;
            };
            match (&ask, open.talk.get()) {
                (Ask::Reload { whole }, _) => open.check(open.reload(*whole)),
                (Ask::Post(text), (here, Talk::Hears)) if here == document => open.post(text),
                (_, (here, Talk::Ended)) if here == document => (),
                _ if later.len() < WAITING => later.push((document, ask)),
                _ => (),
            }
        }
        self.asks.borrow_mut().splice(0..0, later);
    }

    fn tell(&self, heard: Heard) {
        let _ = self.tx.try_send(self.targets.heard(heard));
    }

    /// Start WebView2, or make the web view of `open` once it has started.
    unsafe fn start(self: &Rc<Self>, open: &Rc<Open>) -> Result<()> {
        let environment = match &*self.runtime.borrow() {
            Runtime::Ready(environment) => Some(environment.clone()),
            Runtime::Starting => return Ok(()),
            Runtime::Missing => return open.say(MISSING),
            Runtime::Unasked => None,
        };
        if let Some(environment) = environment {
            if open.asked.replace(true) {
                return Ok(());
            }
            let frame = Rc::downgrade(open);
            let made = CreateCoreWebView2ControllerCompletedHandler::create(Box::new(
                move |result, controller| {
                    let made = result.and(controller.ok_or_else(|| E_FAIL.into()));
                    match (made, frame.upgrade()) {
                        (Ok(controller), Some(open)) => open.check(open.attach(controller)),
                        (Err(e), Some(open)) => {
                            open.asked.set(false);
                            open.check(Err(e));
                        }
                        // The page removed the frame meanwhile.
                        (Ok(controller), None) => controller.Close()?,
                        (Err(_), None) => (),
                    }
                    Ok(())
                },
            ));
            let asked = environment.CreateCoreWebView2Controller(open.window, &made);
            if asked.is_err() {
                open.asked.set(false);
            }
            return asked;
        }
        self.runtime.replace(Runtime::Starting);
        let engine = Rc::downgrade(self);
        let started = CreateCoreWebView2EnvironmentCompletedHandler::create(Box::new(
            move |result, environment| {
                let started = result.and(environment.ok_or_else(|| E_FAIL.into()));
                engine.upgrade().map_or(Ok(()), |e| e.started(started))
            },
        ));
        let folder = self.web.as_ref().map(|web| HSTRING::from(&*web.folder));
        let folder = folder.unwrap_or_default();
        let none = PCWSTR::null();
        match CreateCoreWebView2EnvironmentWithOptions(none, &folder, None, &started) {
            Err(e) => self.started(Err(e)),
            Ok(()) => Ok(()),
        }
    }

    unsafe fn started(self: &Rc<Self>, result: Result<ICoreWebView2Environment>) -> Result<()> {
        self.runtime.replace(match result {
            Ok(environment) => Runtime::Ready(environment),
            Err(e) => {
                eprintln!("WebView2 did not start: {e}");
                Runtime::Missing
            }
        });
        let open = self.open.borrow().clone();
        open.iter().for_each(|open| open.check(open.load()));
        Ok(())
    }
}

impl Open {
    unsafe fn new(engine: &Rc<Engine>, parent: HWND, node: u32) -> Result<Rc<Self>> {
        // Show `&` as it is, and break an address that is longer than a line.
        const TEXT: WINDOW_STYLE = WINDOW_STYLE(0x80 | 0x2000);
        let window = CreateWindowExW(
            WINDOW_EX_STYLE(0),
            w!("STATIC"),
            None,
            WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS | TEXT,
            0,
            0,
            0,
            0,
            Some(parent),
            Some(HMENU(name(node) as _)),
            None,
            None,
        )?;
        Ok(Rc::new(Self {
            engine: Rc::downgrade(engine),
            window,
            shown: RefCell::new(Shown {
                node,
                ..Shown::default()
            }),
            size: Cell::default(),
            view: RefCell::default(),
            asked: Cell::default(),
            web: Cell::default(),
            lost: Cell::default(),
            stopped: Cell::default(),
            sent: Cell::default(),
            navigation: Cell::default(),
            begun: Cell::default(),
            loaded: Cell::default(),
            talk: Cell::default(),
            came: Cell::default(),
            font: Cell::default(),
        }))
    }

    fn view(&self) -> Option<(ICoreWebView2Controller, ICoreWebView2)> {
        self.view.borrow().clone()
    }

    /// Say so when the document cannot show. The developer reads why.
    unsafe fn check(&self, done: Result<()>) {
        if let Err(e) = done {
            eprintln!("WebView2 did not show an iframe: {e}");
            let _ = self.say(UNAVAILABLE);
        }
    }

    unsafe fn place(self: &Rc<Self>, next: Shown) -> Result<()> {
        let last = self.shown.replace(next.clone());
        let (area, size) = (next.area, self.size.get());
        if area.is_empty() {
            let _ = ShowWindow(self.window, SW_HIDE);
        } else if (last.area, last.clip, &last.covers) != (area, next.clip, &next.covers) {
            // A document that is scrolled away stays, so that a screen reader can go on to it.
            let flags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW;
            SetWindowPos(self.window, None, area.x, area.y, area.w, area.h, flags)?;
            cut(self.window, area, next.clip, &next.covers)?;
            if self.size.replace((area.w, area.h)) != (area.w, area.h) {
                self.fit()?;
            }
        }
        if last.document != next.document {
            return self.load();
        }
        if self.loaded.get() && !self.web.get() && self.size.get().0 != size.0 {
            self.measure(Instant::now())?;
        }
        Ok(())
    }

    unsafe fn fit(&self) -> Result<()> {
        let Some((controller, _)) = self.view() else {
            return Ok(());
        };
        let mut inside = RECT::default();
        GetClientRect(self.window, &mut inside)?;
        controller.SetBounds(inside)
    }

    /// Show the document that the page asks for now.
    unsafe fn load(self: &Rc<Self>) -> Result<()> {
        self.loaded.set(false);
        let shown = self.shown.borrow().clone();
        if self.stopped.get() == Some(shown.document) {
            return Ok(());
        }
        self.stopped.set(None);
        let nothing = shown.content == Content::Nothing;
        if nothing {
            self.say(UNAVAILABLE)?;
        }
        // A page of the web and a document of the app share no history and no limits.
        let web = matches!(shown.content, Content::Web(_));
        if self.lost.take() || !nothing && web != self.web.get() {
            if let Some((controller, _)) = self.view.take() {
                self.sent.set(None);
                let _ = controller.Close();
            }
        }
        let Some((controller, view)) = self.view() else {
            let start = self.engine.upgrade().filter(|_| !nothing);
            return start.map_or(Ok(()), |e| e.start(self));
        };
        if self.sent.get().is_some() {
            return Ok(());
        }
        let settings = view.Settings()?;
        settings.SetIsScriptEnabled(shown.scripts)?;
        settings.SetIsWebMessageEnabled(shown.scripts && !web)?;
        if !nothing {
            SetWindowTextW(self.window, None)?;
            controller.SetIsVisible(true)?;
        }
        self.navigation.set(None);
        self.begun.set(false);
        let html = match &shown.content {
            Content::Web(address) => return view.Navigate(&HSTRING::from(&**address)),
            Content::Html(html) => html,
            // An empty document ends the scripts of the last one.
            Content::Nothing => "",
        };
        self.sent.set(Some(shown.document));
        let sent = view.NavigateToString(&HSTRING::from(html));
        if sent.is_err() {
            self.sent.set(None);
        }
        sent
    }

    /// The document that was sent is there, or it failed.
    unsafe fn arrived(self: &Rc<Self>, whole: bool) -> Result<()> {
        let sent = self.sent.take();
        let shown = self.shown.borrow().clone();
        if sent != Some(shown.document) {
            return self.load();
        }
        if shown.content == Content::Nothing {
            return Ok(());
        }
        if !whole {
            return self.say(UNAVAILABLE);
        }
        self.loaded.set(true);
        self.measure(Instant::now())
    }

    /// Load the page of the web that is there now again.
    unsafe fn reload(self: &Rc<Self>, whole: bool) -> Result<()> {
        let stopped = self.stopped.take().is_some();
        let Some((_, view)) = self.view().filter(|_| !stopped) else {
            return self.load();
        };
        if !self.begun.get() {
            // To load now would bring back the page before it.
            return Ok(());
        }
        if whole {
            let whole = w!(r#"{"ignoreCache":true}"#);
            return view.CallDevToolsProtocolMethod(w!("Page.reload"), whole, None);
        }
        view.Reload()
    }

    unsafe fn post(&self, text: &str) {
        let json = serde_json::Value::from(text).to_string();
        if let Some((_, view)) = self.view() {
            // It fails when the browser has ended.
            let _ = view.PostWebMessageAsJson(&HSTRING::from(json));
        }
    }

    /// Take what the document's page sent. Its scripts can send anything.
    unsafe fn hear(&self, json: &str) {
        let Some(engine) = self.engine.upgrade() else {
            return;
        };
        let document = self.shown.borrow().document;
        let (here, talk) = self.talk.get();
        if here != document || talk == Talk::Ended {
            return;
        }
        if json.parse() == Ok(document) {
            self.talk.set((document, Talk::Hears));
            return engine.answer();
        }
        let now = Instant::now();
        let second = |(since, _): &(Instant, u32)| now - *since < Duration::from_secs(1);
        let (since, came) = self.came.get().filter(second).unwrap_or((now, 0));
        // JSON writes a byte with at most six letters.
        if talk != Talk::Hears || came == EACH_SECOND || json.len() > 6 * LONGEST + 32 {
            return;
        }
        match serde_json::from_str::<(u64, String)>(json) {
            Ok((number, text)) if number == document && text.len() <= LONGEST => {
                self.came.set(Some((since, came + 1)));
                engine.tell(Heard::Said(document, text))
            }
            _ => (),
        }
    }

    /// The document that the page asks for closed its window, or its process ended.
    fn end(&self) {
        let shown = self.shown.borrow();
        let talks = shown.scripts && matches!(shown.content, Content::Html(_));
        let document = shown.document;
        let ended = (document, Talk::Ended);
        let first = self.talk.replace(ended) != ended;
        if let Some(engine) = self.engine.upgrade().filter(|_| first && talks) {
            engine.tell(Heard::Closed(document));
        }
    }

    /// Say something in place of the document.
    unsafe fn say(&self, text: &str) -> Result<()> {
        if let Some((controller, _)) = self.view() {
            // It fails when the browser has ended, and then nothing covers the text.
            let _ = controller.SetIsVisible(false);
        }
        let size = size_of::<NONCLIENTMETRICSW>() as u32;
        let mut metrics = NONCLIENTMETRICSW {
            cbSize: size,
            ..Default::default()
        };
        let dpi = GetDpiForWindow(self.window);
        let into = Some((&raw mut metrics).cast());
        SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS.0, size, into, 0, dpi)?;
        let font = CreateFontIndirectW(&metrics.lfMessageFont);
        let handle = Some(WPARAM(font.0 as usize));
        SendMessageW(self.window, WM_SETFONT, handle, Some(LPARAM(1)));
        let _ = DeleteObject(self.font.replace(font).into());
        SetWindowTextW(self.window, &HSTRING::from(text))
    }

    unsafe fn attach(self: &Rc<Self>, controller: ICoreWebView2Controller) -> Result<()> {
        let web = matches!(self.shown.borrow().content, Content::Web(_));
        self.web.set(web);
        let view = self.restrict(&controller, web);
        // The next load can replace this web view.
        self.asked.set(false);
        let view = match view {
            Ok(view) => view,
            Err(e) => {
                let _ = controller.Close();
                return Err(e);
            }
        };
        self.view.replace(Some((controller, view.clone())));
        self.fit()?;
        if web {
            return self.load();
        }
        // No document loads before the script is in place.
        self.sent.set(Some(0));
        let open = Rc::downgrade(self);
        let ready = AddScriptToExecuteOnDocumentCreatedCompletedHandler::create(Box::new(
            move |result, _| {
                if let Some(open) = open.upgrade() {
                    open.check(result.and_then(|()| open.arrived(true)));
                }
                Ok(())
            },
        ));
        view.AddScriptToExecuteOnDocumentCreated(NO_CALLS, &ready)
    }

    /// The `sandbox`: a document of the app leads nowhere else and a page of the web only to
    /// others, and neither asks a person anything.
    unsafe fn restrict(
        self: &Rc<Self>,
        controller: &ICoreWebView2Controller,
        web: bool,
    ) -> Result<ICoreWebView2> {
        let engine = self.engine.upgrade();
        let host = engine.as_ref().and_then(|e| e.web.as_ref());
        let inspect = host.is_some_and(|host| host.inspect);
        let view = controller.CoreWebView2()?;
        let settings = view.Settings()?.cast::<ICoreWebView2Settings3>()?;
        settings.SetAreDefaultScriptDialogsEnabled(false)?;
        settings.SetAreHostObjectsAllowed(false)?;
        settings.SetIsStatusBarEnabled(false)?;
        settings.SetIsZoomControlEnabled(false)?;
        settings.SetAreDevToolsEnabled(inspect)?;
        settings.SetAreDefaultContextMenusEnabled(inspect)?;
        settings.SetAreBrowserAcceleratorKeysEnabled(inspect)?;
        let mut token = 0;
        let open = Rc::downgrade(self);
        let leaves = NavigationStartingEventHandler::create(Box::new(move |_, args| {
            let Some(args) = args else { return Ok(()) };
            let mut uri = PWSTR::null();
            args.Uri(&mut uri)?;
            let uri = take_pwstr(uri);
            let mut number = 0;
            args.NavigationId(&mut number)?;
            // The document that was sent, or a place in it.
            let sent = |open: Rc<Open>| {
                let first = open.navigation.get().unwrap_or(number);
                open.navigation.set(Some(first));
                open.sent.get().is_some() && first == number
            };
            let whole = uri.starts_with("data:text/html");
            let stays = if web {
                let link = uri.starts_with("https://") || uri.starts_with("http://");
                if let Some(open) = open.upgrade().filter(|_| link) {
                    open.navigation.set(Some(number));
                }
                link
            } else {
                uri.starts_with("about:blank#") || whole && open.upgrade().is_some_and(sent)
            };
            args.SetCancel(!stays)
        }));
        view.add_NavigationStarting(&leaves, &mut token)?;
        let open = Rc::downgrade(self);
        let comes = ContentLoadingEventHandler::create(Box::new(move |_, args| {
            let (Some(open), Some(args)) = (open.upgrade(), args) else {
                return Ok(());
            };
            let mut number = 0;
            args.NavigationId(&mut number)?;
            if open.navigation.get() != Some(number) {
                return Ok(());
            }
            open.begun.set(true);
            if web {
                open.loaded.set(false);
            }
            if let Some(document) = open.sent.get() {
                open.talk.set((document, Talk::Opens));
                open.came.set(None);
            }
            Ok(())
        }));
        view.add_ContentLoading(&comes, &mut token)?;
        let opens = NewWindowRequestedEventHandler::create(Box::new(|_, args| {
            args.map_or(Ok(()), |a| a.SetHandled(true))
        }));
        view.add_NewWindowRequested(&opens, &mut token)?;
        let asks = PermissionRequestedEventHandler::create(Box::new(|_, args| {
            args.map_or(Ok(()), |a| a.SetState(COREWEBVIEW2_PERMISSION_STATE_DENY))
        }));
        view.add_PermissionRequested(&asks, &mut token)?;
        // A document cannot keep the page from replacing it.
        let leaves = ScriptDialogOpeningEventHandler::create(Box::new(|_, args| {
            let Some(args) = args else { return Ok(()) };
            let mut kind = Default::default();
            args.Kind(&mut kind)?;
            match kind {
                COREWEBVIEW2_SCRIPT_DIALOG_KIND_BEFOREUNLOAD => args.Accept(),
                _ => Ok(()),
            }
        }));
        view.add_ScriptDialogOpening(&leaves, &mut token)?;
        let open = Rc::downgrade(self);
        let says = WebMessageReceivedEventHandler::create(Box::new(move |_, args| {
            let (Some(open), Some(args)) = (open.upgrade(), args) else {
                return Ok(());
            };
            let mut json = PWSTR::null();
            args.WebMessageAsJson(&mut json)?;
            open.hear(&take_pwstr(json));
            Ok(())
        }));
        view.add_WebMessageReceived(&says, &mut token)?;
        let open = Rc::downgrade(self);
        let closes = WindowCloseRequestedEventHandler::create(Box::new(move |_, _| {
            // The last document can still close its window after the page has replaced it.
            let here = |open: &Rc<Open>| open.talk.get().0 == open.shown.borrow().document;
            open.upgrade()
                .filter(here)
                .iter()
                .for_each(|open| open.end());
            Ok(())
        }));
        view.add_WindowCloseRequested(&closes, &mut token)?;
        let saves = DownloadStartingEventHandler::create(Box::new(|_, args| {
            args.map_or(Ok(()), |a| a.SetCancel(true))
        }));
        let newer = view.cast::<ICoreWebView2_4>()?;
        newer.add_DownloadStarting(&saves, &mut token)?;
        if web {
            // A server can ask for a password or a certificate of the person.
            let signs = BasicAuthenticationRequestedEventHandler::create(Box::new(|_, args| {
                args.map_or(Ok(()), |a| a.SetCancel(true))
            }));
            let newer = view.cast::<ICoreWebView2_10>()?;
            newer.add_BasicAuthenticationRequested(&signs, &mut token)?;
            let signs = ClientCertificateRequestedEventHandler::create(Box::new(|_, args| {
                let Some(args) = args else { return Ok(()) };
                args.SetCancel(true)?;
                args.SetHandled(true)
            }));
            let newer = view.cast::<ICoreWebView2_5>()?;
            newer.add_ClientCertificateRequested(&signs, &mut token)?;
            // A frame in a page can ask Windows to open an address in another program.
            let leaves = LaunchingExternalUriSchemeEventHandler::create(Box::new(|_, args| {
                args.map_or(Ok(()), |a| a.SetCancel(true))
            }));
            let newer = view.cast::<ICoreWebView2_18>()?;
            newer.add_LaunchingExternalUriScheme(&leaves, &mut token)?;
        }
        let open = Rc::downgrade(self);
        let loaded = NavigationCompletedEventHandler::create(Box::new(move |_, args| {
            let (Some(open), Some(args)) = (open.upgrade(), args) else {
                return Ok(());
            };
            let (mut number, mut whole) = (0, Default::default());
            args.NavigationId(&mut number)?;
            args.IsSuccess(&mut whole)?;
            // A link that was refused ends here too.
            if open.navigation.get() != Some(number) {
                return Ok(());
            }
            open.begun.set(true);
            if open.sent.get().is_some() {
                open.check(open.arrived(whole.as_bool()));
            }
            // A failed page says why. A place within a page is no other page.
            if web && whole.as_bool() && !open.loaded.replace(true) {
                if let Some(engine) = open.engine.upgrade() {
                    engine.tell(Heard::Loaded(open.shown.borrow().document));
                }
            }
            Ok(())
        }));
        view.add_NavigationCompleted(&loaded, &mut token)?;
        let open = Rc::downgrade(self);
        let ended = ProcessFailedEventHandler::create(Box::new(move |_, args| {
            let (Some(open), Some(args)) = (open.upgrade(), args) else {
                return Ok(());
            };
            let mut kind = Default::default();
            args.ProcessFailedKind(&mut kind)?;
            // The browser starts its other processes again by itself.
            let browser = kind == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED;
            if !browser && kind != COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED {
                return Ok(());
            }
            open.lost.set(browser);
            open.stopped.set(Some(open.shown.borrow().document));
            open.sent.set(None);
            open.loaded.set(false);
            open.end();
            open.say(STOPPED)
        }));
        view.add_ProcessFailed(&ended, &mut token)?;
        // Tab past the last link gives the keyboard back to the page.
        let window = self.window;
        let tabbed = MoveFocusRequestedEventHandler::create(Box::new(move |_, args| {
            let _ = SetFocus(Some(GetParent(window)?));
            args.map_or(Ok(()), |a| a.SetHandled(true))
        }));
        controller.add_MoveFocusRequested(&tabbed, &mut token)?;
        Ok(view)
    }

    /// Ask the document for its height. A new width reaches it a little later.
    unsafe fn measure(self: &Rc<Self>, since: Instant) -> Result<()> {
        let (Some((_, view)), (width, _)) = (self.view(), self.size.get()) else {
            return Ok(());
        };
        // The page shows it for the first time later.
        if width == 0 {
            return Ok(());
        }
        let (document, frame) = (self.shown.borrow().document, Rc::downgrade(self));
        let answered = ExecuteScriptCompletedHandler::create(Box::new(move |_, json| {
            let Some(open) = frame.upgrade().filter(|open| open.loaded.get()) else {
                return Ok(());
            };
            let now = open.shown.borrow().clone();
            if now.document != document || open.size.get().0 != width {
                return Ok(());
            }
            let numbers = json.trim_matches(['[', ']']).split(',');
            let numbers: Vec<f32> = numbers.filter_map(|n| n.trim().parse().ok()).collect();
            let [seen, height] = numbers[..] else {
                return Ok(());
            };
            // The document's own width is a whole number of its units.
            let old = (seen - width as f32).abs() > 4.;
            if old && since.elapsed() < Duration::from_secs(2) {
                return open.measure(since);
            }
            if let Some(engine) = open.engine.upgrade() {
                let measured = Measured {
                    document,
                    width: now.width,
                    inside: (width as f32, height),
                };
                engine.tell(Heard::Measured(measured));
            }
            Ok(())
        }));
        view.ExecuteScript(&HSTRING::from(MEASURE), &answered)
    }
}

impl Drop for Open {
    fn drop(&mut self) {
        unsafe {
            if let Some((controller, _)) = self.view.take() {
                let _ = controller.Close();
            }
            let _ = DestroyWindow(self.window);
            let _ = DeleteObject(self.font.get().into());
        }
    }
}
