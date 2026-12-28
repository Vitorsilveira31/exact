//! Where a page of the web goes, and what the app learns of it (LLP 1231.000 D20).
use super::*;
use exact_plan::EventKind::{self, Currententrychange, Navigate, Navigateerror, Navigatesuccess};

/// The site that a page of the web stays on.
pub(super) struct Site {
    /// What the app asked for last. A page that starts again goes there.
    asked: RefCell<String>,
    /// The site of the page that is there, or none until that page has come. The view cannot
    /// tell it: while a step waits, the view gives the address of that step.
    home: RefCell<Option<Option<String>>>,
    /// The page that is there while another one is on its way for the app.
    before: RefCell<Option<Before>>,
    /// The steps that wait for the rule that keeps the page on its site, until it is there.
    steps: RefCell<Option<Vec<glib::Object>>>,
    /// Another number for each rule.
    turn: Cell<u32>,
}

struct Before {
    asked: String,
    home: Option<String>,
    /// WebKit has begun with the address of the app.
    left: bool,
    /// The page there has started.
    started: bool,
}

impl Site {
    pub(super) fn new(address: String) -> Self {
        Self {
            asked: address.into(),
            home: RefCell::default(),
            before: RefCell::default(),
            steps: RefCell::new(Some(Vec::new())),
            turn: Cell::default(),
        }
    }

    pub(super) fn asked(&self) -> String {
        self.asked.borrow().clone()
    }

    /// Until the page that the app asked for is there, a server can send it on to another
    /// secure address.
    pub(super) fn admits(&self, address: &str) -> bool {
        match &*self.home.borrow() {
            Some(home) => origin(address) == *home,
            None => secure(address) || !secure(&self.asked.borrow()),
        }
    }

    pub(super) fn opens(&self) -> bool {
        self.home.borrow().is_none()
    }

    /// Whether a step before that is the app's, and not one of the page that is still there.
    pub(super) fn asks_for(&self, step: &webkit::Step) -> bool {
        let mut before = self.before.borrow_mut();
        before.as_mut().is_none_or(|before| {
            let same = |to: String| to == *self.asked.borrow();
            let begins = || exact_core_link::reader::page_address(&step.address).is_some_and(same);
            let ours = (step.redirect && before.left) || begins();
            before.left |= ours;
            ours
        })
    }

    /// Whether a step has to wait for the rule.
    pub(super) fn waits(&self, step: &glib::Object) -> bool {
        let mut steps = self.steps.borrow_mut();
        steps
            .as_mut()
            .map(|steps| steps.push(step.clone()))
            .is_some()
    }
}

#[derive(Default)]
pub(super) struct Moves {
    last: RefCell<Place>,
    /// The last report, while it waits for the app.
    waits: RefCell<std::sync::Weak<Mutex<Option<Told>>>>,
    /// The link that the person pressed, if the last step was one. The next page to start is its.
    pub(super) link: RefCell<Option<String>>,
    /// The page that still loads is there.
    arrived: Cell<bool>,
    /// A page is on its way or still loads. Its end is one event.
    busy: Cell<bool>,
    /// The app has stopped that page.
    stopped: Cell<bool>,
    /// That page has failed. WebKit then also reports it as finished.
    broken: Cell<bool>,
    /// The HTTP status of the page, or 0 without one.
    pub(super) status: Cell<u32>,
}

#[derive(Clone, Default, PartialEq)]
struct Place {
    url: String,
    title: String,
    back: bool,
    forward: bool,
}

/// Whether `to` is a place in the page at `from`, so that going there starts no page.
fn within(from: &str, to: &str) -> bool {
    to.contains('#') && from.split('#').next() == to.split('#').next()
}

/// Whether WebKit is about to load a page, or does.
fn loads(view: &Widget) -> bool {
    view.property("is-loading")
}

impl Mount {
    /// Take the page of the web where an action asks for.
    pub(super) fn travel(&mut self, load: &Rc<Load>, ask: Ask) {
        let Ok(webkit) = self.app.webkit() else {
            return;
        };
        match (ask, load.view()) {
            (Ask::Refused, _) => {
                let takes = "navigate takes an http or https address";
                load.fails("NotSupportedError", takes.into());
            }
            (Ask::Navigate(to), None) => self.again(load, to),
            (Ask::Navigate(to), Some(view)) => {
                load.leaves(&webkit, &to, true);
                webkit.load(&view, &to);
            }
            (Ask::Traverse(0), _) => self.ask(Ask::Reload { whole: false }),
            (Ask::Traverse(delta), view) => {
                let entry = |view| Some((webkit.entry(&view, delta)?, view));
                match view.and_then(entry) {
                    Some(((entry, to), view)) => {
                        load.leaves(&webkit, &to, false);
                        webkit.traverse(&view, &entry);
                    }
                    None => load.fails("InvalidStateError", format!("no history entry at {delta}")),
                }
            }
            (Ask::Stop, None) if !load.failed.get() => {
                load.refuse(FAILED);
                load.stops();
            }
            (Ask::Stop, Some(view)) => {
                // WebKit stops only what has started. A page that has not is stopped as it starts.
                let goes = load.site.opens() || loads(&view);
                load.moves.stopped.set(goes);
                if load.moves.busy.get() {
                    webkit.stop(&view);
                }
            }
            _ => {}
        }
    }
}

impl Load {
    /// The view of a page of the web, once a page is there.
    pub(super) fn view(&self) -> Option<Widget> {
        let view = self.root.first_child();
        view.filter(|_| self.ready.get() && !self.failed.get())
    }

    /// Let the page go to an address of the app. A place in the page, or an entry of the history
    /// at this site, needs no other rule. An `open` step can be sent on to any site.
    pub(super) fn leaves(self: &Rc<Self>, webkit: &Rc<WebKit>, to: &str, open: bool) {
        self.moves.stopped.set(false);
        self.moves.link.take();
        let site = &self.site;
        let here = self.here().map(|here| here.url);
        let stays = site.home.borrow().as_ref() == Some(&origin(to));
        if here.is_some_and(|here| within(&here, to)) || !open && stays {
            self.restore(webkit);
            return;
        }
        let asked = site.asked.replace(to.to_owned());
        let home = site.home.take().flatten();
        let mut before = site.before.borrow_mut();
        let before = before.get_or_insert(Before {
            asked,
            home,
            left: false,
            started: false,
        });
        (before.left, before.started) = (false, false);
        site.turn.set(site.turn.get() + 1);
        let steps = site.steps.replace(Some(Vec::new()));
        for step in steps.into_iter().flatten() {
            webkit.decide(&step, false);
        }
        self.content
            .get()
            .inspect(|content| webkit.release(content));
    }

    /// Whether the history has a page at this address. While WebKit asks for a step there, it can
    /// already be the current entry.
    pub(super) fn recalls(&self, webkit: &WebKit, address: &str) -> bool {
        let Some(view) = self.view() else {
            return false;
        };
        let has = |way: i32| {
            let mut entries = (0..).map_while(|n| webkit.entry(&view, n * way));
            entries.any(|(_, to)| to == address)
        };
        has(-1) || has(1)
    }

    /// The page that is there stays, since the one of the app has not come.
    pub(super) fn restore(self: &Rc<Self>, webkit: &Rc<WebKit>) {
        if let Some(before) = self.site.before.take() {
            self.site.asked.replace(before.asked);
            self.settle(webkit, before.home);
        }
    }

    /// Keep the page on this site from now on.
    fn settle(self: &Rc<Self>, webkit: &Rc<WebKit>, home: Option<String>) {
        self.site.home.replace(Some(home.clone()));
        let turn = self.site.turn.get() + 1;
        self.site.turn.set(turn);
        let (webkit, owner) = (webkit.clone(), Rc::downgrade(self));
        glib::spawn_future_local(stay(webkit, owner, home, turn));
    }

    /// Follow the title, the history and the place within the page.
    pub(super) fn watch(self: &Rc<Self>, webkit: &WebKit, view: &Widget, content: glib::Object) {
        let _ = self.content.set(content);
        for name in ["title", "uri", "is-loading"] {
            let load = Rc::downgrade(self);
            view.connect_notify_local(Some(name), move |_, _| {
                load.upgrade().inspect(|load| load.changes());
            });
        }
        let load = Rc::downgrade(self);
        let history = webkit.history(view);
        history.connect_local("changed", false, move |_| {
            load.upgrade().inspect(|load| load.changes());
            None
        });
    }

    fn changes(&self) {
        // A place in the page loads nothing, so no stop waits for it.
        if !self.moves.busy.get() && !self.view().is_some_and(|view| loads(&view)) {
            self.moves.stopped.set(false);
        }
        let here = self.here();
        if here.is_some_and(|here| here != *self.moves.last.borrow()) {
            self.tells(Currententrychange, String::new(), Default::default());
        }
    }

    /// Where the page is. While another one is on its way, WebKit gives the address of that.
    fn here(&self) -> Option<Place> {
        let view = self.view()?;
        if loads(&view) && !self.moves.arrived.get() {
            return None;
        }
        let webkit = self.app.webkit().ok()?;
        let (back, forward) = webkit.ways(&view);
        Some(Place {
            url: webkit.address(&view).unwrap_or_default(),
            title: webkit.title(&view).unwrap_or_default(),
            back,
            forward,
        })
    }

    /// A page has started, is there or has loaded.
    pub(super) fn passes(self: &Rc<Self>, webkit: &Rc<WebKit>, view: &Widget, event: i32) {
        let moves = &self.moves;
        let address = || webkit.address(view).unwrap_or_default();
        match event {
            webkit::STARTED => {
                moves.busy.set(true);
                moves.arrived.set(false);
                moves.broken.set(false);
                moves.status.set(0);
                if let Some(before) = self.site.before.borrow_mut().as_mut() {
                    before.started = before.left;
                }
                if let Some(link) = moves.link.take() {
                    self.tells(Navigate, link, Default::default());
                }
                if moves.stopped.get() {
                    webkit.stop(view);
                }
            }
            webkit::COMMITTED => {
                self.ready.set(true);
                moves.arrived.set(true);
                let left = self.site.before.borrow().as_ref().is_none_or(|b| b.left);
                let site = origin(&address());
                if self.site.opens() && left {
                    self.site.before.take();
                    self.settle(webkit, site);
                } else if self.site.before.borrow().is_none() && !self.site.admits(&address()) {
                    // Should a page of another site come without a step, it is bound to that site.
                    self.site.asked.replace(address());
                    self.settle(webkit, site);
                }
                self.tells(Currententrychange, String::new(), Default::default());
            }
            webkit::FINISHED if !moves.broken.take() => {
                moves.busy.set(false);
                moves.arrived.set(false);
                moves.stopped.set(false);
                match moves.status.get() {
                    status @ 400.. => self.fails("NetworkError", format!("HTTP {status}")),
                    _ => {
                        self.report(None);
                        self.tells(Navigatesuccess, String::new(), Default::default());
                    }
                }
            }
            _ => {}
        }
    }

    /// The page that is on its way, or that still loads, has failed. The one before it stays.
    pub(super) fn breaks(self: &Rc<Self>, webkit: &Rc<WebKit>, error: &glib::Error) {
        // Of `WebKitNetworkError` and of `WebKitPolicyError`.
        const CANCELLED: i32 = 302;
        const BLOCKED: i32 = 104;
        let stopped = self.moves.stopped.take();
        let code = unsafe { (*error.as_ptr()).code };
        if self.ready.get() {
            self.moves.broken.set(true);
            // Not when a link of the page that is there took the place of the app's page.
            let dropped = self
                .site
                .before
                .borrow()
                .as_ref()
                .is_some_and(|b| b.started);
            if !stopped && code == CANCELLED && !dropped {
                // Another step has taken its place.
                self.moves.busy.set(false);
                self.moves.arrived.set(false);
                return;
            }
            if code == BLOCKED && self.site.before.borrow().is_none() {
                // The page tried to leave its site.
                self.moves.busy.set(false);
                return;
            }
            self.restore(webkit);
        } else {
            self.refuse(FAILED);
        }
        match (stopped, code) {
            (true, _) => self.stops(),
            (_, CANCELLED) => self.fails("AbortError", "the page took another step".into()),
            _ => self.fails("NetworkError", error.message().into()),
        }
    }

    fn stops(&self) {
        self.fails("AbortError", "stopLoading".into());
    }

    pub(super) fn crashes(&self) {
        self.fails("crashed", "the page's process ended".into());
    }

    /// The last page on its way, or a step to one, has ended without it.
    fn fails(&self, error: &'static str, message: String) {
        if !matches!(error, "InvalidStateError" | "NotSupportedError") {
            self.moves.busy.set(false);
            self.moves.arrived.set(false);
        }
        self.tells(Navigateerror, String::new(), (error, message));
    }

    fn tells(&self, event: EventKind, destination: String, why: (&'static str, String)) {
        if !matches!(self.page, Some(Page::Web { listens: true, .. })) {
            return;
        }
        let moves = &self.moves;
        let last = moves.last.borrow().clone();
        let here = self.here().unwrap_or(match self.failed.get() {
            // The history has ended with the page.
            true => Place {
                back: false,
                forward: false,
                ..last
            },
            false => last,
        });
        moves.last.replace(here.clone());
        let (error, message) = why;
        let told = Told {
            event,
            url: here.url,
            title: here.title,
            back: here.back,
            forward: here.forward,
            loading: moves.arrived.get(),
            destination,
            error,
            message,
        };
        // A page can change its title faster than the app follows. The last change counts.
        let changes = |told: &Told| told.event == Currententrychange;
        if let Some(waits) = moves.waits.borrow().upgrade().filter(|_| changes(&told)) {
            let mut waits = waits.lock().unwrap();
            if waits.as_ref().is_some_and(changes) {
                *waits = Some(told);
                return;
            }
        }
        let told = Arc::new(Mutex::new(Some(told)));
        moves.waits.replace(Arc::downgrade(&told));
        self.tell(Said::Moved(told), Arc::default());
    }
}

/// Keep a web page on its site. WebKit does not tell whether the page or a frame in it takes a
/// step, so a rule for the top frame alone stops the page before its request.
async fn stay(webkit: Rc<WebKit>, owner: Weak<Load>, site: Option<String>, turn: u32) {
    let current = || owner.upgrade().filter(|load| load.site.turn.get() == turn);
    let Some(content) = current().and_then(|load| load.content.get().cloned()) else {
        return;
    };
    let top = r#""resource-type":["document"],"load-context":["top-frame"]"#;
    let mut rules =
        format!(r#"[{{"trigger":{{"url-filter":".*",{top}}},"action":{{"type":"block"}}}}"#);
    // An empty page has no site, and nowhere to go.
    if let Some(site) = site {
        let mut own = String::new();
        for c in site.chars() {
            if !c.is_ascii_alphanumeric() && !"-_:/".contains(c) {
                own.push_str(r"\\");
            }
            own.push(c);
        }
        rules += &format!(
            r#",{{"trigger":{{"url-filter":"^{own}/",{top}}},"action":{{"type":"ignore-previous-rules"}}}}"#
        );
    }
    rules.push(']');
    let rules = glib::Bytes::from_owned(rules.into_bytes());
    let wanted = || current().is_some();
    let kept = webkit.restrict_if(&content, rules, wanted).await.is_some();
    let Some(load) = current() else {
        return;
    };
    for step in load.site.steps.take().unwrap_or_default() {
        webkit.decide(&step, kept);
    }
    if !kept {
        refuse(&owner);
    }
}
