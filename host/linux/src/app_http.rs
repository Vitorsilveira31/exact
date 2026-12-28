//! Send what app.ts asks of `exact:http`, on Linux and Windows. The carrier checks the grant, the
//! address and each redirect. This sends one request to the address that it checked.
use crate::app_files::{AppFiles, Sending};
use exact_js_ibex::capsec_carriers::{
    CarrierError, HttpCalls, HttpRequest, HttpResponse, HttpTransport, PendingHop,
};
use exact_js_ibex::download::{self, StagedFile};
use exact_js_ibex::upload::{self, AppFile};
use std::{
    io::Read,
    net::{IpAddr, SocketAddr, ToSocketAddrs},
    sync::{Arc, Weak},
    time::Duration,
};
use ureq::{
    config::Config,
    http::{Request, Uri},
    unversioned::{
        resolver::{ResolvedSocketAddrs, Resolver},
        transport::{DefaultConnector, NextTimeout},
    },
    AsSendBody, SendBody,
};

/// A transfer has no limit of its own while bytes move.
const STILL: Duration = Duration::from_secs(60);

/// The address that the carrier checked, whatever the name leads to by now.
#[derive(Debug)]
struct Checked(SocketAddr);

impl Resolver for Checked {
    fn resolve(
        &self,
        _: &Uri,
        _: &Config,
        _: NextTimeout,
    ) -> Result<ResolvedSocketAddrs, ureq::Error> {
        let mut only = self.empty();
        only.push(self.0);
        Ok(only)
    }
}

/// Dropped, it ends the request, or keeps it from connecting.
struct Task(ureq::Agent);

impl Drop for Task {
    fn drop(&mut self) {
        self.0.clone().shutdown();
    }
}

struct Body {
    reader: ureq::BodyReader<'static>,
    _task: PendingHop<()>,
}

impl Read for Body {
    fn read(&mut self, into: &mut [u8]) -> std::io::Result<usize> {
        self.reader.read(into)
    }
}

pub struct Sender {
    pub owner: Weak<crate::worker::Owner>,
    pub files: Arc<AppFiles>,
}

impl HttpTransport for Sender {
    fn resolve_ips(&self, host: &str) -> Result<Vec<IpAddr>, String> {
        let host = host.trim_start_matches('[').trim_end_matches(']');
        let found = (host, 0).to_socket_addrs().map_err(|e| e.to_string())?;
        Ok(found.map(|address| address.ip()).collect())
    }

    fn file_bodies(&self) -> Result<upload::Read, &'static str> {
        Ok(upload::read)
    }

    fn open_file(&self, path: &str) -> Result<AppFile, String> {
        self.files.open(path)
    }

    fn file_replies(&self) -> Result<download::Read, &'static str> {
        Ok(download::read)
    }

    fn stage_file(&self, path: &str) -> Result<Box<dyn StagedFile>, String> {
        self.files.stage(path)
    }

    fn send_hop(
        &self,
        req: &HttpRequest,
        ip: IpAddr,
        reserve: &mut dyn FnMut(usize) -> Result<(), CarrierError>,
    ) -> Result<HttpResponse<Box<dyn Read>>, CarrierError> {
        let invalid = |e: ureq::http::Error| CarrierError::InvalidInput(e.to_string());
        let mut request = Request::builder().method(req.method.as_str()).uri(&req.url);
        for (name, value) in &req.headers {
            request = request.header(name, value.as_bytes());
        }
        let mut bytes = &req.body;
        let mut file = req.file.as_deref().map(Sending::from);
        let body = match &mut file {
            Some(file) => {
                request = request.header("content-length", file.part.len);
                SendBody::from_reader(file)
            }
            None => bytes.as_body(),
        };
        let request = request.body(body).map_err(invalid)?;

        // An agent of its own has no other connection that it could use or try again.
        let to = Checked(SocketAddr::new(ip, req.origin.port));
        let config = crate::http_agent::agent().config().clone();
        let agent = ureq::Agent::with_parts(config, DefaultConnector::default(), to);
        let task = HttpCalls::start(&self.owner, || Task(agent.clone()), |_| ());
        let task = task.map_err(CarrierError::Transport)?;
        let request = agent.configure_request(request).timeout_global(None);
        let request = request.timeout_per_read(Some(STILL));
        let request = request.timeout_per_write(Some(STILL)).build();
        let answer = agent.run(request);
        let answer = answer.map_err(|e| CarrierError::Transport(e.to_string()))?;

        let (head, body) = answer.into_parts();
        let fields = || {
            let fields = head.headers.iter();
            fields.map(|(name, value)| (name.as_str(), String::from_utf8_lossy(value.as_bytes())))
        };
        let sizes = fields().map(|(name, value)| name.len() + value.len());
        reserve(3 + sizes.sum::<usize>())?;
        Ok(HttpResponse {
            status: head.status.as_u16(),
            headers: fields()
                .map(|(name, value)| (name.into(), value.into_owned()))
                .collect(),
            body: Box::new(Body {
                reader: body.into_reader(),
                _task: task,
            }),
        })
    }
}
