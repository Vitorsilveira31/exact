use super::super::{
    tests::{private_session, LIMIT},
    *,
};
use super::Nearby;
use exact_module_schema::local;
use gtk4::{
    gio::{self, DBusConnection},
    glib::{self, variant::ToVariant, Variant},
};
use std::{
    fs,
    future::Future,
    sync::{atomic::AtomicBool, mpsc::Receiver, Mutex},
    time::{Duration, Instant},
};

const AVAHI: &str = r#"<node>
<interface name="org.freedesktop.Avahi.Server">
<method name="ServiceBrowserNew"><arg type="i"/><arg type="i"/><arg type="s"/><arg type="s"/><arg type="u"/><arg type="o" direction="out"/></method>
<method name="ServiceResolverNew"><arg type="i"/><arg type="i"/><arg type="s"/><arg type="s"/><arg type="s"/><arg type="i"/><arg type="u"/><arg type="o" direction="out"/></method>
</interface>
<interface name="org.freedesktop.Avahi.ServiceBrowser"><method name="Free"/></interface>
<interface name="org.freedesktop.Avahi.ServiceResolver"><method name="Free"/></interface>
</node>"#;
const BROWSER: &str = "/Client0/ServiceBrowser1";
const WIFI: i32 = 3;
const V4: i32 = 0;
const V6: i32 = 1;

/// Avahi on the test's own bus. The resolver of a service has the path of its name and family.
struct Avahi {
    bus: DBusConnection,
    calls: Receiver<String>,
    refuse: Arc<AtomicBool>,
    /// While a test holds it, a call for a resolver waits for its answer.
    answers: Arc<Mutex<()>>,
}

fn resolver(name: &str, family: i32) -> String {
    format!("/Client0/{name}{family}")
}

impl Avahi {
    fn start() -> Self {
        let address = std::env::var("DBUS_SYSTEM_BUS_ADDRESS").unwrap();
        let (tell, calls) = mpsc::channel();
        let (ready, started) = mpsc::channel();
        let refuse = Arc::<AtomicBool>::default();
        let refused = refuse.clone();
        let answers = Arc::<Mutex<()>>::default();
        let held = answers.clone();
        thread::spawn(move || {
            let main = glib::MainContext::new();
            let run = main.with_thread_default(|| {
                let flags = gio::DBusConnectionFlags::AUTHENTICATION_CLIENT
                    | gio::DBusConnectionFlags::MESSAGE_BUS_CONNECTION;
                let bus =
                    DBusConnection::for_address_sync(&address, flags, None, gio::Cancellable::NONE);
                let bus = bus.unwrap();
                let node = gio::DBusNodeInfo::for_xml(AVAHI).unwrap();
                let speakers =
                    ["Kitchen", "Hall", "Attic"].map(|name| [V4, V6].map(|v| resolver(name, v)));
                let objects = speakers.into_iter().flatten();
                let objects = objects.map(|path| (path, "ServiceResolver"));
                let served = [
                    ("/".to_owned(), "Server"),
                    (BROWSER.to_owned(), "ServiceBrowser"),
                ];
                for (path, interface) in served.into_iter().chain(objects) {
                    let name = format!("org.freedesktop.Avahi.{interface}");
                    let info = node.lookup_interface(&name).unwrap();
                    let (tell, refused, held) = (tell.clone(), refused.clone(), held.clone());
                    let answer =
                        move |_,
                              _: Option<&str>,
                              path: &str,
                              _: Option<&str>,
                              method: &str,
                              args: Variant,
                              reply: gio::DBusMethodInvocation| {
                            let made = match method {
                                "ServiceBrowserNew" => BROWSER.to_owned(),
                                "ServiceResolverNew" => {
                                    let name = args.child_value(2);
                                    resolver(
                                        name.str().unwrap(),
                                        args.child_value(1).get().unwrap(),
                                    )
                                }
                                _ => {
                                    let _ = tell.send(format!("{method} {path}"));
                                    return reply.return_value(None);
                                }
                            };
                            if refused.load(Ordering::Acquire) {
                                let error = "org.freedesktop.DBus.Error.AccessDenied";
                                return reply.return_dbus_error(error, "Denied");
                            }
                            tell.send(format!("{method} {}", args.print(false)))
                                .unwrap();
                            if method == "ServiceResolverNew" {
                                drop(held.lock().unwrap());
                            }
                            let made = glib::variant::ObjectPath::try_from(made).unwrap();
                            reply.return_value(Some(&(made,).to_variant()));
                        };
                    let object = bus.register_object(&path, &info).method_call(answer);
                    object.build().unwrap();
                }
                let flags = gio::BusNameOwnerFlags::NONE;
                let owned = move |bus: DBusConnection, _: &str| ready.send(bus).unwrap();
                gio::bus_own_name_on_connection(&bus, super::AVAHI, flags, owned, |_, _| {});
                glib::MainLoop::new(Some(&main), false).run();
            });
            run.unwrap();
        });
        Self {
            bus: started.recv_timeout(LIMIT).unwrap(),
            calls,
            refuse,
            answers,
        }
    }

    fn call(&self) -> String {
        self.calls.recv_timeout(LIMIT).unwrap()
    }

    fn emit(&self, path: &str, interface: &str, signal: &str, values: Variant) {
        let bus = &self.bus;
        bus.emit_signal(None, path, interface, signal, Some(&values))
            .unwrap();
    }

    fn browser(&self, signal: &str, name: &str, family: i32) {
        let service = (WIFI, family, name, "_speaker._tcp", "local", 0u32);
        self.emit(BROWSER, super::BROWSER, signal, service.to_variant());
    }

    fn found(&self, name: &str, address: &str, port: u16, txt: &[&[u8]]) {
        let family = if address.contains(':') { V6 } else { V4 };
        let txt: Vec<Vec<u8>> = txt.iter().map(|text| text.to_vec()).collect();
        let service = (
            WIFI,
            family,
            name,
            "_speaker._tcp",
            "local",
            "kitchen.example",
        );
        let place = (family, address, port, txt, 0u32);
        let (service, place) = (service.to_variant(), place.to_variant());
        let values = Variant::tuple_from_iter(service.iter().chain(place.iter()));
        self.emit(&resolver(name, family), super::RESOLVER, "Found", values);
    }
}

struct Window {
    host: crate::Host<Services, ()>,
    wake: Receiver<()>,
}

impl Window {
    fn open(links: &Path) -> Self {
        let root = Path::new(env!("CARGO_MANIFEST_DIR"))
            .join("../../modules/packages/local-network/tests/search");
        let compiled =
            contract::compile_path_ported_for_target(&root.join("app.contract"), "linux");
        let contract::PortCompiled::Ordinary(plan, _) = compiled.unwrap() else {
            panic!()
        };
        let (release, schemas) = local::linux_providers(&root, &plan, b"nearby", |id| {
            (id == exact_pkg_local_network::PACKAGE_ID).then(exact_pkg_local_network::schema)
        })
        .unwrap();
        let grants = SessionGrants {
            capabilities: release.linux_capabilities(&[&schemas[0]]).unwrap(),
            ..Default::default()
        };
        let schema = serde_json::to_vec(&schemas[0]).unwrap();
        let links = links.to_owned();
        let package = Package::linked(&schema, || Box::new(Nearby(links))).unwrap();
        let calls = Services::start(&plan, vec![package], grants, None, Target::Linux).unwrap();
        let mut host = crate::Host::boot(plan, "/", calls, (), (480, 360)).unwrap();
        let (tell, wake) = mpsc::channel();
        host.wake_with(Box::new(move || {
            let _ = tell.send(());
        }));
        Self { host, wake }
    }

    /// Wait until each of these has its text. One without text is not on the page.
    fn shows(&mut self, texts: &[(&str, &str)]) {
        let end = Instant::now() + LIMIT;
        loop {
            self.host.settle().unwrap();
            self.host.frame().unwrap();
            let shown = texts.iter().map(|(id, _)| self.host.text(id));
            let shown: Vec<_> = shown.map(Option::unwrap_or_default).collect();
            if shown
                .iter()
                .zip(texts)
                .all(|(shown, (_, text))| shown == text)
            {
                return;
            }
            assert!(Instant::now() < end, "{shown:?} is not {texts:?}");
            let _ = self.wake.recv_timeout(Duration::from_millis(50));
        }
    }
}

/// The network interfaces of a computer with Wi-Fi.
fn links(up: bool) -> tempfile::TempDir {
    let dir = tempfile::tempdir().unwrap();
    for (name, kind, state) in [("lo", "772", "unknown"), ("wlan0", "1", "down")] {
        fs::create_dir(dir.path().join(name)).unwrap();
        fs::write(dir.path().join(name).join("type"), format!("{kind}\n")).unwrap();
        fs::write(
            dir.path().join(name).join("operstate"),
            format!("{state}\n"),
        )
        .unwrap();
    }
    if up {
        fs::write(dir.path().join("wlan0/operstate"), "up\n").unwrap();
    }
    dir
}

#[test]
fn seeded_a_search_follows_a_service_and_ends_with_its_page() {
    if !private_session() {
        return;
    }
    let links = links(true);
    let mut window = Window::open(links.path());
    window.shows(&[("status", "unavailable")]);

    let avahi = Avahi::start();
    window.shows(&[("status", "searching")]);
    assert_eq!(
        avahi.call(),
        "ServiceBrowserNew (-1, -1, '_speaker._tcp', 'local', 0)"
    );
    for (family, asked) in [(V6, "3, 1"), (V4, "3, 0")] {
        avahi.browser("ItemNew", "Kitchen", family);
        let kitchen = format!("({asked}, 'Kitchen', '_speaker._tcp', 'local', -1, 0)");
        assert_eq!(avahi.call(), format!("ServiceResolverNew {kitchen}"));
    }
    // A URL cannot name a link-local address.
    avahi.found("Kitchen", "fe80::1", 1, &[]);
    avahi.found("Kitchen", "fd00::7", 80, &[]);
    window.shows(&[("Kitchen", "[fd00::7]:80")]);
    let txt: &[&[u8]] = &[b"room=kitchen", b"room=hall", b"\xff=x", b"beta", b"=x"];
    avahi.found("Kitchen", "192.0.2.20", 80, txt);
    window.shows(&[
        ("Kitchen", "192.0.2.20:80"),
        ("beta", "="),
        ("room", "=kitchen"),
    ]);
    avahi.found("Kitchen", "192.0.2.21", 8080, &[]);
    window.shows(&[("Kitchen", "192.0.2.21:8080"), ("room", "")]);

    avahi.browser("ItemNew", "Hall", V4);
    avahi.call();
    avahi.found("Hall", "192.0.2.22", 80, &[]);
    window.shows(&[("Hall", "192.0.2.22:80"), ("Kitchen", "192.0.2.21:8080")]);
    for family in [V4, V6] {
        avahi.browser("ItemRemove", "Kitchen", family);
        let kitchen = resolver("Kitchen", family);
        assert_eq!(avahi.call(), format!("Free {kitchen}"));
    }
    window.shows(&[
        ("status", "searching"),
        ("Hall", "192.0.2.22:80"),
        ("Kitchen", ""),
    ]);

    // Avahi finds a service, and withdraws another, before the search knows their resolvers.
    let held = avahi.answers.lock().unwrap();
    avahi.browser("ItemNew", "Attic", V4);
    avahi.call();
    avahi.found("Attic", "192.0.2.23", 80, &[]);
    drop(held);
    window.shows(&[("Attic", "192.0.2.23:80")]);
    let held = avahi.answers.lock().unwrap();
    avahi.browser("ItemNew", "Attic", V6);
    avahi.call();
    for family in [V6, V4] {
        avahi.browser("ItemRemove", "Attic", family);
    }
    drop(held);
    for family in [V6, V4] {
        assert_eq!(avahi.call(), format!("Free {}", resolver("Attic", family)));
    }
    window.shows(&[("Attic", "")]);

    window
        .host
        .press(window.host.find("leave").unwrap())
        .unwrap();
    window.shows(&[("status", "")]);
    assert_eq!(avahi.call(), format!("Free {}", resolver("Hall", V4)));
    assert_eq!(avahi.call(), format!("Free {BROWSER}"));
}

#[test]
fn seeded_a_refused_search_and_a_missing_network_are_not_an_empty_list() {
    if !private_session() {
        return;
    }
    let links = links(false);
    let avahi = Avahi::start();
    avahi.refuse.store(true, Ordering::Release);
    let mut window = Window::open(links.path());
    window.shows(&[("status", "denied")]);
    avahi.refuse.store(false, Ordering::Release);
    window.shows(&[("status", "unavailable")]);
    let wifi = links.path().join("wlan0/operstate");
    fs::write(&wifi, "up\n").unwrap();
    window.shows(&[("status", "searching")]);

    // The network leaves and returns while the only device has no address to show.
    avahi.browser("ItemNew", "Kitchen", V6);
    while !avahi.call().starts_with("ServiceResolverNew") {}
    avahi.found("Kitchen", "fe80::1", 80, &[]);
    fs::write(&wifi, "down\n").unwrap();
    window.shows(&[("status", "unavailable")]);
    fs::write(&wifi, "up\n").unwrap();
    window.shows(&[("status", "searching")]);

    // It leaves while a service is found, and Avahi withdraws the service.
    avahi.found("Kitchen", "fd00::7", 80, &[]);
    window.shows(&[("Kitchen", "[fd00::7]:80")]);
    fs::write(&wifi, "down\n").unwrap();
    avahi.browser("ItemRemove", "Kitchen", V6);
    window.shows(&[("status", "unavailable"), ("Kitchen", "")]);
}

/// The threads that wake a search.
#[derive(Default)]
struct Wakers(Mutex<Vec<thread::ThreadId>>);

impl std::task::Wake for Wakers {
    fn wake(self: Arc<Self>) {
        self.0.lock().unwrap().push(thread::current().id());
    }
}

/// GLib before 2.86 can free the context of a search while another thread wakes its future.
#[test]
fn seeded_only_the_thread_of_a_search_wakes_it() {
    if !private_session() {
        return;
    }
    let (links, avahi) = (links(true), Avahi::start());
    let policy = StreamContract::LatestValue { window_ms: 16 };
    let (output, line, mailbox) = stream::tests::output(policy);
    let page = Sender::new(Arc::new(output));
    let main = glib::MainContext::new();
    let run = main.with_thread_default(|| {
        let wakers = Arc::<Wakers>::default();
        let waker = wakers.clone().into();
        let mut polls = std::task::Context::from_waker(&waker);
        let search = super::follow(page, "_speaker._tcp".into(), links.path().into());
        let mut search = std::pin::pin!(search);
        let mut run = |until: &dyn Fn(bool) -> bool| {
            let end = Instant::now() + LIMIT;
            while !until(search.as_mut().poll(&mut polls).is_ready()) {
                assert!(
                    Instant::now() < end,
                    "the search neither answered nor ended"
                );
                if !main.iteration(false) {
                    thread::sleep(Duration::from_millis(1));
                }
            }
        };
        // Its first answer follows Avahi's signals and a call.
        run(&|_| !mailbox.take(true).is_empty());
        assert!(avahi.call().starts_with("ServiceBrowserNew"));
        thread::spawn(move || line.close()).join().unwrap();
        run(&|ended| ended);
        assert_eq!(avahi.call(), format!("Free {BROWSER}"));
        let woken = wakers.0.lock().unwrap();
        assert!(!woken.is_empty());
        assert!(woken.iter().all(|id| *id == thread::current().id()));
    });
    run.unwrap();
}
