//! Search for DNS-SD services through Avahi's D-Bus interface (LLP 1133.036).
use super::*;
use futures_channel::mpsc::{unbounded, UnboundedReceiver};
use futures_util::{future::select, StreamExt};
use gtk4::{
    gio::{self, DBusCallFlags, DBusConnection},
    glib::{self, variant::ToVariant, Variant},
};
use serde_json::json;
use std::{fs, net::IpAddr, path::PathBuf, time::Duration};

const AVAHI: &str = "org.freedesktop.Avahi";
const BROWSER: &str = "org.freedesktop.Avahi.ServiceBrowser";
const RESOLVER: &str = "org.freedesktop.Avahi.ServiceResolver";
/// Any network interface or address family.
const ANY: i32 = -1;
/// How soon a search that did not start is tried again.
const RETRY: Duration = Duration::from_secs(2);
const LIMIT_MS: i32 = 2000;

impl Package {
    /// The provider of an app that follows `nearbyServices`.
    pub fn nearby_services(bytes: &[u8]) -> Result<Self, String> {
        Self::linked(bytes, || Box::new(Nearby("/sys/class/net".into())))
    }
}

/// Holds the folder of the network interfaces.
pub(super) struct Nearby(pub PathBuf);

impl Service for Nearby {
    fn invoke(&mut self, context: &Context, _: &str, args: &Fields) -> Result<Json, String> {
        let kind = args.get("type").and_then(Json::as_str);
        let kind = kind.ok_or("Missing service type")?.to_owned();
        let (page, links) = (context.sender()?, self.0.clone());
        let start = move || {
            let main = glib::MainContext::new();
            // Avahi's signals arrive in the context of the thread that subscribes.
            let _ = main.with_thread_default(|| main.block_on(follow(page, kind, links)));
        };
        let thread = thread::Builder::new().name("nearby".into()).spawn(start);
        thread.map(|_| Json::Null).map_err(|e| e.to_string())
    }
}

enum Heard {
    Running(bool),
    Signal(String, String, Variant),
    Closed,
}

async fn follow(page: Sender<Json>, kind: String, links: PathBuf) {
    let (send, mut heard) = unbounded();
    let closed = send.clone();
    // The page closes on its own thread. GLib before 2.86 can free this context while another
    // thread wakes its future, so the wake runs here and the page only holds the context.
    let main = glib::MainContext::ref_thread_default();
    page.on_close(move || {
        main.invoke(move || drop(closed.unbounded_send(Heard::Closed)));
    });
    let Ok(bus) = gio::bus_get_sync(gio::BusType::System, gio::Cancellable::NONE) else {
        let _ = page.send(answer("unavailable", vec![]));
        while !matches!(heard.next().await, Some(Heard::Closed)) {}
        return;
    };
    // GIO would end the app with the system's bus.
    bus.set_exit_on_close(false);
    // Avahi reports what it knows as soon as a search exists, so listen before asking for one.
    let signals = [BROWSER, RESOLVER].map(|interface| {
        let send = send.clone();
        let flags = gio::DBusSignalFlags::NONE;
        bus.subscribe_to_signal(Some(AVAHI), Some(interface), None, None, None, flags, {
            move |signal| {
                let (path, name) = (signal.object_path.into(), signal.signal_name.into());
                let _ = send.unbounded_send(Heard::Signal(path, name, signal.parameters.clone()));
            }
        })
    });
    let (up, down) = (send.clone(), send);
    let watch = gio::bus_watch_name_on_connection(
        &bus,
        AVAHI,
        gio::BusNameWatcherFlags::AUTO_START,
        move |_, _, _| drop(up.unbounded_send(Heard::Running(true))),
        move |_, _| drop(down.unbounded_send(Heard::Running(false))),
    );
    let mut search = Search {
        bus,
        kind,
        links,
        running: false,
        browser: None,
        refused: None,
        places: BTreeMap::new(),
    };
    search.run(&mut heard, &page).await;
    gio::bus_unwatch_name(watch);
    drop(signals);
    search.stop().await;
}

/// A service as one network interface and address family show it.
type Place = (String, i32, i32);

struct Search {
    bus: DBusConnection,
    kind: String,
    links: PathBuf,
    /// Whether Avahi is on the bus.
    running: bool,
    browser: Option<String>,
    refused: Option<&'static str>,
    /// The resolver of each place, and what it found.
    places: BTreeMap<Place, (String, Option<Found>)>,
}

struct Found {
    address: IpAddr,
    port: u16,
    txt: BTreeMap<String, String>,
}

impl Search {
    async fn run(&mut self, heard: &mut UnboundedReceiver<Heard>, page: &Sender<Json>) {
        let mut shown = None;
        loop {
            // Nothing reports that a network came back or that the system lifted its refusal.
            let found = self.places.values().any(|(_, found)| found.is_some());
            let idle = self.browser.is_none() || !found;
            let next = if idle && shown.is_some() {
                let wait = glib::timeout_future(RETRY);
                match select(heard.next(), wait).await {
                    futures_util::future::Either::Left((next, _)) => next,
                    _ => Some(Heard::Running(self.running)),
                }
            } else {
                heard.next().await
            };
            match next {
                None | Some(Heard::Closed) => return,
                Some(Heard::Running(running)) => {
                    self.running = running;
                    if !running {
                        self.browser = None;
                        self.places.clear();
                    } else if self.browser.is_none() {
                        self.start().await;
                    }
                }
                Some(Heard::Signal(path, name, values)) => self.hear(&path, &name, &values).await,
            }
            let now = self.answer();
            if shown.as_ref() != Some(&now) {
                let _ = page.send(now.clone());
                shown = Some(now);
            }
        }
    }

    async fn start(&mut self) {
        let args = (ANY, ANY, self.kind.as_str(), "local", 0u32).to_variant();
        let made = self.make("ServiceBrowserNew", &args).await;
        (self.browser, self.refused) = match made {
            Ok(path) => (Some(path), None),
            Err(e) => (None, Some(refusal(&e))),
        };
    }

    async fn hear(&mut self, path: &str, signal: &str, values: &Variant) {
        if self.browser.as_deref() == Some(path) {
            let item = values.get::<(i32, i32, String, String, String, u32)>();
            match (signal, item) {
                ("ItemNew", Some((link, family, name, kind, domain, _))) => {
                    let args = (link, family, &name, kind, domain, ANY, 0u32).to_variant();
                    let place = (name, link, family);
                    if self.places.contains_key(&place) {
                        return;
                    }
                    if let Ok(resolver) = self.make("ServiceResolverNew", &args).await {
                        self.places.insert(place, (resolver, None));
                    }
                }
                ("ItemRemove", Some((link, family, name, ..))) => {
                    if let Some((resolver, _)) = self.places.remove(&(name, link, family)) {
                        self.free(RESOLVER, &resolver).await;
                    }
                }
                ("Failure", _) => {
                    self.stop().await;
                    self.refused = Some("unavailable");
                }
                _ => {}
            }
            return;
        }
        let mut places = self.places.values_mut();
        let Some((_, found)) = places.find(|(resolver, _)| resolver == path) else {
            return;
        };
        match signal {
            "Found" => *found = resolved(values),
            // The device is silent. The resolver goes on and reports it when it answers again.
            "Failure" => *found = None,
            _ => {}
        }
    }

    fn answer(&self) -> Json {
        let mut best = BTreeMap::<&str, &Found>::new();
        for ((name, ..), (_, found)) in &self.places {
            let Some(found) = found else { continue };
            let shown = best.entry(name).or_insert(found);
            if found.address.is_ipv4() && !shown.address.is_ipv4() {
                *shown = found;
            }
        }
        let services = best.into_iter().map(|(name, found)| {
            let host = match found.address {
                IpAddr::V4(address) => address.to_string(),
                IpAddr::V6(address) => format!("[{address}]"),
            };
            let txt = found.txt.iter();
            let txt: Vec<_> = txt.map(|(k, v)| json!({ "key": k, "value": v })).collect();
            json!({ "name": name, "host": host, "port": found.port, "txt": txt })
        });
        let services: Vec<_> = services.collect();
        let status = match self.refused {
            _ if !self.running => "unavailable",
            Some(why) => why,
            None if services.is_empty() && !linked(&self.links) => "unavailable",
            None => "searching",
        };
        answer(status, services)
    }

    async fn make(&self, method: &str, args: &Variant) -> Result<String, glib::Error> {
        let server = "org.freedesktop.Avahi.Server";
        let made = self.call("/", server, method, Some(args)).await?;
        let path = made.child_value(0).str().unwrap_or_default().to_owned();
        Ok(path)
    }

    async fn free(&self, interface: &str, path: &str) {
        let _ = self.call(path, interface, "Free", None).await;
    }

    async fn stop(&mut self) {
        for (resolver, _) in std::mem::take(&mut self.places).into_values() {
            self.free(RESOLVER, &resolver).await;
        }
        if let Some(browser) = self.browser.take() {
            self.free(BROWSER, &browser).await;
        }
    }

    async fn call(
        &self,
        path: &str,
        interface: &str,
        method: &str,
        args: Option<&Variant>,
    ) -> Result<Variant, glib::Error> {
        let flags = DBusCallFlags::NO_AUTO_START;
        let (to, bus) = (Some(AVAHI), &self.bus);
        bus.call_future(to, path, interface, method, args, None, flags, LIMIT_MS)
            .await
    }
}

fn answer(status: &str, services: Vec<Json>) -> Json {
    json!({ "status": status, "services": services })
}

fn refusal(error: &glib::Error) -> &'static str {
    let name = gio::DBusError::remote_error(error);
    match name.as_deref() {
        Some(
            "org.freedesktop.DBus.Error.AccessDenied"
            | "org.freedesktop.Avahi.AccessDeniedError"
            | "org.freedesktop.Avahi.NotPermittedError",
        ) => "denied",
        _ => "unavailable",
    }
}

/// Where Avahi says that a service is.
fn resolved(values: &Variant) -> Option<Found> {
    type Fields = (
        (i32, i32, String, String, String, String),
        (i32, String, u16, Vec<Vec<u8>>, u32),
    );
    let parts = [0..6, 6..11].map(|part| {
        let values = part.map(|n| values.try_child_value(n));
        let values = values.collect::<Option<Vec<_>>>();
        Some(Variant::tuple_from_iter(values?))
    });
    let [Some(service), Some(place)] = parts else {
        return None;
    };
    let (_, (_, address, port, txt, _)): Fields = (service.get()?, place.get()?);
    let address = address.parse().ok()?;
    // A URL cannot carry it: it needs the name of the interface beside it.
    if matches!(address, IpAddr::V6(v6) if v6.is_unicast_link_local()) {
        return None;
    }
    let mut values = BTreeMap::new();
    for text in txt
        .iter()
        .filter_map(|bytes| std::str::from_utf8(bytes).ok())
    {
        let (key, value) = text.split_once('=').unwrap_or((text, ""));
        // The first value of a key counts (RFC 6763 section 6.4).
        if !key.is_empty() && !values.contains_key(key) {
            values.insert(key.to_owned(), value.to_owned());
        }
    }
    Some(Found {
        address,
        port,
        txt: values,
    })
}

/// Whether a wired or wireless network is up. The type of Ethernet and Wi-Fi is 1.
fn linked(links: &Path) -> bool {
    let read = |link: &Path, file| fs::read_to_string(link.join(file)).unwrap_or_default();
    let links = fs::read_dir(links).into_iter().flatten().flatten();
    links
        .map(|link| link.path())
        .any(|link| read(&link, "type").trim() == "1" && read(&link, "operstate").trim() == "up")
}

#[cfg(test)]
#[path = "nearby/tests.rs"]
mod tests;
