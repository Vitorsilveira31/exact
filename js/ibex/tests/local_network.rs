//! Plain HTTP on the local network (LLP 1133.036 D5): where a request of an app may go, by the
//! name in its URL, by the addresses behind that name and by the redirects that it meets.
use exact_grants::policy::AppGrantPolicy;
use exact_grants::GrantSet;
use exact_js_ibex::capsec_carriers::{
    CarrierError, ExactHttpCarrier, HttpRequest, HttpResponse, HttpTransport,
};
use exact_js_ibex::CapSecSession;
use std::net::IpAddr;
use std::sync::{Arc, Mutex};

const HOME: &str = "fd00::7";
const OUTSIDE: &str = "2606:4700::1";
const LINK: &str = "fe80::7";

/// Answers with a redirect until the path is `/`, and keeps each request with its address.
#[derive(Default)]
struct Network {
    names: Vec<(&'static str, &'static [&'static str])>,
    redirect: Option<(u16, &'static str)>,
    sent: Mutex<Vec<(HttpRequest, IpAddr)>>,
}

impl HttpTransport for Network {
    fn resolve_ips(&self, host: &str) -> Result<Vec<IpAddr>, String> {
        if let Ok(ip) = host.trim_matches(['[', ']']).parse() {
            return Ok(vec![ip]);
        }
        let (_, ips) = self
            .names
            .iter()
            .find(|(name, _)| *name == host)
            .ok_or(host)?;
        Ok(ips.iter().map(|ip| ip.parse().unwrap()).collect())
    }

    fn send_hop(
        &self,
        request: &HttpRequest,
        ip: IpAddr,
        _: &mut dyn FnMut(usize) -> Result<(), CarrierError>,
    ) -> Result<HttpResponse<Box<dyn std::io::Read>>, CarrierError> {
        self.sent.lock().unwrap().push((request.clone(), ip));
        let first = self.sent.lock().unwrap().len() == 1;
        let redirect = self.redirect.filter(|_| first);
        let location = |(_, to): (u16, &str)| ("Location".to_owned(), to.to_owned());
        Ok(HttpResponse {
            status: redirect.map_or(200, |(status, _)| status),
            headers: redirect.map(location).into_iter().collect(),
            body: Box::new(std::io::empty()),
        })
    }
}

/// The addresses that the requests went to, or the refusal.
fn send(grants: &str, network: Network, url: &str) -> (Result<Vec<IpAddr>, String>, Arc<Network>) {
    let policy = AppGrantPolicy {
        app: GrantSet::parse(grants).unwrap(),
        ..AppGrantPolicy::empty()
    };
    let session = CapSecSession::new(Arc::new(policy.resolve(&Default::default()).unwrap()));
    let network = Arc::new(network);
    let carrier = ExactHttpCarrier::new(session, network.clone());
    let headers = vec![
        ("Authorization".to_owned(), "Bearer t".to_owned()),
        ("Cookie".to_owned(), "a=1".to_owned()),
        ("X-Trace".to_owned(), "1".to_owned()),
    ];
    let body = b"volume=3".to_vec();
    let reply = carrier.fetch("app", url, "POST", headers, body, 4096);
    let reply = reply.map_err(|error| match error {
        CarrierError::Denied(denial) => denial
            .suggested_minimal_grant
            .map_or("outside the grants".to_owned(), |grant| {
                format!("add {grant}")
            }),
        CarrierError::Transport(why) => why,
        other => panic!("{other:?}"),
    });
    let sent = network
        .sent
        .lock()
        .unwrap()
        .iter()
        .map(|(_, ip)| *ip)
        .collect();
    (reply.map(|_| sent), network)
}

fn ips(ips: &[&str]) -> Result<Vec<IpAddr>, String> {
    Ok(ips.iter().map(|ip| ip.parse().unwrap()).collect())
}

fn names(names: &[(&'static str, &'static [&'static str])]) -> Network {
    Network {
        names: names.to_vec(),
        ..Default::default()
    }
}

const LOCAL: &str = "net.fetch local-network";

#[test]
fn plain_http_needs_the_grant_a_local_name_and_a_local_address() {
    let home = || names(&[("speaker.local", &[HOME]), ("example.com", &[HOME])]);
    let at_home = "http://speaker.local:1400/";
    assert_eq!(send(LOCAL, home(), at_home).0, ips(&[HOME]));
    let address = "http://[fd00::7]:1400/";
    assert_eq!(send(LOCAL, home(), address).0, ips(&[HOME]));
    // The grant can name the device itself.
    let exact = "net.fetch http://[fd00::7]:1400";
    assert_eq!(send(exact, home(), address).0, ips(&[HOME]));

    // A name alone does not grant the address that it leads to.
    let name = "net.fetch http://speaker.local:1400";
    for (grants, why) in [
        (
            "net.fetch https:",
            "add net.fetch origin=http://speaker.local:1400 methods=[POST]",
        ),
        ("net.fetch http:", "add net.fetch local-network"),
        (name, "add net.fetch local-network"),
    ] {
        let (refused, network) = send(grants, home(), at_home);
        assert_eq!(refused.unwrap_err(), why, "{grants}");
        assert!(network.sent.lock().unwrap().is_empty());
    }
    // The grant would not be enough for these.
    for (network, url) in [
        (home(), "http://example.com/"),
        (names(&[("speaker.local", &["::1"])]), at_home),
        (names(&[("speaker.local", &["169.254.169.254"])]), at_home),
    ] {
        let refused = send("net.fetch http:", network, url).0;
        assert_eq!(refused.unwrap_err(), "outside the grants", "{url}");
    }
    let both = format!("{LOCAL} development\nnet.fetch http:");
    for here in ["127.0.0.1", "::1", "::ffff:127.0.0.1"] {
        let own = names(&[("localhost", &["127.0.0.1"])]);
        let url = match here {
            "127.0.0.1" => "http://localhost/".to_owned(),
            here => format!("http://[{here}]/"),
        };
        assert_eq!(send(&both, own, &url).0, ips(&[here]));
    }
    for (network, url) in [
        (names(&[("example.com", &[OUTSIDE])]), "http://example.com/"),
        // A public name that leads to a device at home.
        (home(), "http://example.com/"),
        // A local name that leads outside.
        (names(&[("speaker.local", &[OUTSIDE])]), at_home),
        (names(&[]), "http://[2606:4700::1]/"),
        // Names that lead to this device.
        (names(&[("speaker.local", &["::1"])]), at_home),
        (
            names(&[("example.com", &["127.0.0.1"])]),
            "http://example.com/",
        ),
        // This device's own name, answered from the network.
        (names(&[("localhost", &[HOME])]), "http://localhost/"),
    ] {
        let (refused, network) = send(&both, network, url);
        let why = refused.unwrap_err();
        assert!(why.starts_with("Use HTTPS for "), "{url}: {why}");
        assert!(network.sent.lock().unwrap().is_empty(), "{url}");
    }
}

#[test]
fn a_local_name_reaches_its_device_by_the_address_that_works() {
    // The address of the link comes first and cannot be used without its interface.
    let device = || names(&[("speaker.local", &[LINK, OUTSIDE, HOME])]);
    let sent = send(LOCAL, device(), "http://speaker.local/").0;
    assert_eq!(sent, ips(&[HOME]));
    // TLS knows the device by its certificate, at any address.
    let sent = send(LOCAL, device(), "https://speaker.local/").0;
    assert_eq!(sent, ips(&[OUTSIDE]));
    let only = names(&[("speaker.local", &[LINK])]);
    assert_eq!(send(LOCAL, only, "http://speaker.local/").0, ips(&[LINK]));
}

#[test]
fn a_narrowed_session_does_not_need_another_app_grant() {
    let name = "speaker.example.test";
    let url = "https://speaker.example.test:1400";
    let grant = format!("net.fetch {url}");
    let policy = AppGrantPolicy {
        app: GrantSet::parse(&format!("{grant}\n{LOCAL}")).unwrap(),
        ..AppGrantPolicy::empty()
    };
    let session = CapSecSession::new(Arc::new(policy.resolve(&Default::default()).unwrap()));
    session
        .set_session_grant(GrantSet::parse(&grant).unwrap())
        .unwrap();
    let network = Arc::new(names(&[(name, &[LINK])]));
    let carrier = ExactHttpCarrier::new(session, network.clone());
    let Err(CarrierError::Denied(denial)) = carrier.fetch_simple("app", url, "GET", vec![], 4096)
    else {
        panic!("the session does not allow local addresses");
    };
    assert_eq!(denial.suggested_minimal_grant, None);
    assert!(network.sent.lock().unwrap().is_empty());
}

#[test]
fn a_redirect_does_not_cross_the_edge_of_the_local_network() {
    let everywhere = format!("{LOCAL}\nnet.fetch https:\nnet.fetch http:");
    let redirect = |status, to| Network {
        names: vec![
            ("speaker.local", &[HOME]),
            ("lamp.local", &["fd00::8"]),
            ("example.com", &[OUTSIDE]),
        ],
        redirect: Some((status, to)),
        ..Default::default()
    };
    for (from, to) in [
        ("http://speaker.local/", "https://example.com/"),
        ("https://example.com/", "http://speaker.local/"),
        ("https://example.com/", "http://[fd00::7]/"),
    ] {
        for status in [302, 307] {
            let (refused, network) = send(&everywhere, redirect(status, to), from);
            let why = refused.unwrap_err();
            assert!(why.contains("the local network"), "{from} {to}: {why}");
            assert_eq!(network.sent.lock().unwrap().len(), 1, "{from} {to}");
        }
    }
    // Another device gets the body, and not what the app wrote to prove itself to the first.
    let to_lamp = redirect(307, "http://lamp.local/");
    let (sent, network) = send(LOCAL, to_lamp, "http://speaker.local/");
    assert_eq!(sent, ips(&[HOME, "fd00::8"]));
    let sent = network.sent.lock().unwrap();
    assert_eq!(sent[0].0.headers.len(), 3);
    assert_eq!(sent[1].0.headers, [("X-Trace".into(), "1".into())]);
    assert_eq!(sent[1].0.body, b"volume=3");
}
