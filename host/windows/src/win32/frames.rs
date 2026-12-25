//! A web view in place of each `iframe` (LLP 1271.009).
//!
//! WebView2 answers on the window's thread, through its message loop. A call to
//! it can deliver other messages, so nothing here stays borrowed across one.
use super::{forms::cut, Display, Message, Port, Sender, Targets};
use crate::frames::{Measured, Shown, Web};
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

/// Tell the window where the frame just shown has its web views.
pub(super) fn publish<C: crate::Sources>(
    handle: usize,
    display: &mut Display<C>,
) -> std::result::Result<(), String> {
    let shown = display.frames();
    let mut slot = display.view.targets.frames.lock().unwrap();
    if *slot == shown {
        return Ok(());
    }
    *slot = shown;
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
    placing: Cell<bool>,
    again: Cell<bool>,
}

enum Runtime {
    Unasked,
    Starting,
    Ready(ICoreWebView2Environment),
    Missing,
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
    /// The document on its way into the web view, then the number of its navigation.
    /// Another one waits for the end of it.
    sent: Cell<Option<u64>>,
    navigation: Cell<Option<u64>>,
    loaded: Cell<bool>,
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
        let shown = self.targets.frames.lock().unwrap().clone();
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
                        (made, Some(open)) => {
                            let done = made.and_then(|c| open.attach(c));
                            open.asked.set(false);
                            open.check(done);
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
            sent: Cell::default(),
            navigation: Cell::default(),
            loaded: Cell::default(),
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
        if self.loaded.get() && self.size.get().0 != size.0 {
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
        let Shown { html, document, .. } = self.shown.borrow().clone();
        let Some(html) = html else {
            return self.say(UNAVAILABLE);
        };
        let Some((controller, view)) = self.view() else {
            return self.engine.upgrade().map_or(Ok(()), |e| e.start(self));
        };
        if self.sent.get().is_some() {
            return Ok(());
        }
        SetWindowTextW(self.window, None)?;
        self.sent.set(Some(document));
        self.navigation.set(None);
        let visible = controller.SetIsVisible(true);
        let sent = visible.and_then(|()| view.NavigateToString(&HSTRING::from(&*html)));
        if sent.is_err() {
            self.sent.set(None);
        }
        sent
    }

    /// The document that was sent is there, or it failed.
    unsafe fn arrived(self: &Rc<Self>, whole: bool) -> Result<()> {
        let sent = self.sent.take();
        let shown = self.shown.borrow().clone();
        if sent != Some(shown.document) || shown.html.is_none() {
            return self.load();
        }
        if !whole {
            return self.say(UNAVAILABLE);
        }
        self.loaded.set(true);
        self.measure(Instant::now())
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
        let view = match self.restrict(&controller) {
            Ok(view) => view,
            Err(e) => {
                let _ = controller.Close();
                return Err(e);
            }
        };
        self.view.replace(Some((controller, view)));
        self.fit()?;
        self.load()
    }

    /// An empty `sandbox`: the document runs no script, and leads nowhere else.
    unsafe fn restrict(
        self: &Rc<Self>,
        controller: &ICoreWebView2Controller,
    ) -> Result<ICoreWebView2> {
        let engine = self.engine.upgrade();
        let web = engine.as_ref().and_then(|e| e.web.as_ref());
        let inspect = web.is_some_and(|web| web.inspect);
        let view = controller.CoreWebView2()?;
        let settings = view.Settings()?.cast::<ICoreWebView2Settings3>()?;
        settings.SetIsScriptEnabled(false)?;
        settings.SetIsWebMessageEnabled(false)?;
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
            if uri.starts_with("about:blank#") || whole && open.upgrade().is_some_and(sent) {
                return Ok(());
            }
            args.SetCancel(true)
        }));
        view.add_NavigationStarting(&leaves, &mut token)?;
        let opens = NewWindowRequestedEventHandler::create(Box::new(|_, args| {
            args.map_or(Ok(()), |a| a.SetHandled(true))
        }));
        view.add_NewWindowRequested(&opens, &mut token)?;
        let saves = DownloadStartingEventHandler::create(Box::new(|_, args| {
            args.map_or(Ok(()), |a| a.SetCancel(true))
        }));
        let newer = view.cast::<ICoreWebView2_4>()?;
        newer.add_DownloadStarting(&saves, &mut token)?;
        let open = Rc::downgrade(self);
        let loaded = NavigationCompletedEventHandler::create(Box::new(move |_, args| {
            let (Some(open), Some(args)) = (open.upgrade(), args) else {
                return Ok(());
            };
            let (mut number, mut whole) = (0, Default::default());
            args.NavigationId(&mut number)?;
            args.IsSuccess(&mut whole)?;
            // A link that was refused ends here too.
            if open.sent.get().is_some() && open.navigation.get() == Some(number) {
                open.check(open.arrived(whole.as_bool()));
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
            let whole = [
                COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED,
                COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED,
            ];
            if whole.contains(&kind) {
                open.sent.set(None);
                open.loaded.set(false);
                open.say(UNAVAILABLE)?;
            }
            Ok(())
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
                let _ = engine.tx.try_send(engine.targets.measured(measured));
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
