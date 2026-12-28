//! The bytes of a WebSocket connection, over TCP or TLS. One thread reads while another writes.
use rustls::{ClientConfig, ClientConnection};
use rustls_platform_verifier::BuilderVerifierExt;
use std::io::{self, ErrorKind, Read, Write};
use std::net::{Shutdown, TcpStream, ToSocketAddrs};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};
use ureq::http::Uri;

pub(super) struct Wire {
    tcp: TcpStream,
    stopped: AtomicBool,
    /// Locked to encrypt or decrypt, never during a socket call.
    tls: Option<Mutex<ClientConnection>>,
    /// TLS records must leave in the order in which they were sealed.
    output: Mutex<()>,
}

/// Fails with `TimedOut` once `deadline` has passed.
fn left(deadline: Instant) -> io::Result<Duration> {
    let left = deadline.saturating_duration_since(Instant::now());
    let some = (!left.is_zero()).then_some(left);
    some.ok_or_else(|| ErrorKind::TimedOut.into())
}

fn host(uri: &Uri) -> String {
    let host = uri.host().unwrap_or_default();
    host.trim_matches(['[', ']']).into()
}

/// Try each address of the host, and leave the later ones a share of the time.
pub(super) fn connect(
    uri: &Uri,
    deadline: Instant,
    stopped: impl Fn() -> bool,
) -> io::Result<TcpStream> {
    let secure = uri.scheme_str() == Some("wss");
    let port = uri.port_u16().unwrap_or(if secure { 443 } else { 80 });
    let host = host(uri);
    let addresses: Vec<_> = (host.as_str(), port).to_socket_addrs()?.collect();
    let mut failure = io::Error::other("The host has no address");
    for (at, address) in addresses.iter().enumerate() {
        if stopped() {
            break;
        }
        let share = left(deadline)? / (addresses.len() - at) as u32;
        match TcpStream::connect_timeout(address, share) {
            Ok(tcp) => {
                tcp.set_nodelay(true)?;
                return Ok(tcp);
            }
            Err(error) => failure = error,
        }
    }
    Err(failure)
}

/// The system decides which certificates it trusts, as for the other requests of the host.
pub(super) fn config() -> io::Result<Arc<ClientConfig>> {
    // The one that the HTTP client uses. Another would add a library.
    #[allow(deprecated)]
    let provider = Arc::new(rustls::crypto::ring::default_provider());
    let config = ClientConfig::builder_with_provider(provider)
        .with_safe_default_protocol_versions()
        .and_then(BuilderVerifierExt::with_platform_verifier);
    let mut config = config.map_err(io::Error::other)?.with_no_client_auth();
    config.alpn_protocols = vec![b"http/1.1".into()];
    Ok(Arc::new(config))
}

impl Wire {
    pub fn new(tcp: TcpStream, secure: Option<Arc<ClientConfig>>, uri: &Uri) -> io::Result<Self> {
        let tls = secure.map(|config| {
            let name = host(uri).try_into().map_err(io::Error::other)?;
            let mut tls = ClientConnection::new(config, name).map_err(io::Error::other)?;
            tls.set_buffer_limit(None);
            Ok::<_, io::Error>(Mutex::new(tls))
        });
        let tls = tls.transpose()?;
        Ok(Self {
            tcp,
            stopped: AtomicBool::new(false),
            tls,
            output: Mutex::new(()),
        })
    }

    pub fn shutdown(&self, how: Shutdown) {
        if how != Shutdown::Read {
            self.stopped.store(true, Ordering::Relaxed);
        }
        let _ = self.tcp.shutdown(how);
    }

    pub fn shake_hands(&self, deadline: Instant) -> io::Result<()> {
        let Some(tls) = &self.tls else { return Ok(()) };
        self.flush(tls, deadline)?;
        while tls.lock().unwrap().is_handshaking() {
            // The server has nothing to say before the request.
            if self.receive(tls, &mut Vec::new(), deadline)? {
                return Err(ErrorKind::UnexpectedEof.into());
            }
        }
        Ok(())
    }

    /// Append what arrives next. Only one thread at a time reads.
    pub fn read(&self, into: &mut Vec<u8>, deadline: Instant) -> io::Result<()> {
        let held = into.len();
        while into.len() == held {
            let ended = match &self.tls {
                Some(tls) => self.receive(tls, into, deadline)?,
                None => self.receive_plain(into, deadline)? == 0,
            };
            if ended && into.len() == held {
                return Err(ErrorKind::UnexpectedEof.into());
            }
        }
        Ok(())
    }

    /// Drain handshake records, key updates and alerts even when the app sends nothing.
    fn flush(&self, tls: &Mutex<ClientConnection>, deadline: Instant) -> io::Result<()> {
        let pending = {
            let mut tls = tls.lock().unwrap();
            // rustls queues a key update on the next plaintext write. write_all skips
            // an empty slice. After a fatal error only the alert can still leave.
            let _ = tls.writer().write(&[]);
            tls.wants_write()
        };
        if pending {
            self.write(&[], deadline)?;
        }
        Ok(())
    }

    pub fn write(&self, bytes: &[u8], deadline: Instant) -> io::Result<()> {
        let _output = self.output.lock().unwrap();
        let mut sealed = Vec::new();
        let mut rest = if let Some(tls) = &self.tls {
            let mut tls = tls.lock().unwrap();
            if !bytes.is_empty() {
                tls.writer().write_all(bytes)?;
            }
            while tls.wants_write() {
                tls.write_tls(&mut sealed)?;
            }
            &sealed[..]
        } else {
            bytes
        };
        while !rest.is_empty() {
            if self.stopped.load(Ordering::Relaxed) {
                return Err(ErrorKind::BrokenPipe.into());
            }
            let mut wait = left(deadline)?;
            // On Unix a blocked send can outlast shutdown. Check for a stop
            // between attempts without shortening the write's deadline.
            if cfg!(unix) {
                wait = wait.min(super::GOODBYE / 4);
            }
            self.tcp.set_write_timeout(Some(wait))?;
            match (&self.tcp).write(rest) {
                Ok(0) => return Err(ErrorKind::WriteZero.into()),
                Ok(n) => rest = &rest[n..],
                Err(e) if matches!(e.kind(), ErrorKind::Interrupted | ErrorKind::WouldBlock) => {}
                Err(e) => return Err(e),
            }
        }
        Ok(())
    }

    /// Decrypt one read of the socket, and return whether the server has ended the connection.
    fn receive(
        &self,
        tls: &Mutex<ClientConnection>,
        into: &mut Vec<u8>,
        deadline: Instant,
    ) -> io::Result<bool> {
        let known = tls.lock().unwrap().process_new_packets();
        if known.is_ok_and(|state| state.peer_has_closed()) {
            return Ok(true);
        }
        let mut sealed = Vec::new();
        let ended = self.receive_plain(&mut sealed, deadline)? == 0;
        let result = Self::decrypt(&mut tls.lock().unwrap(), &sealed, into);
        let flushed = self.flush(tls, deadline);
        let closed = result?;
        flushed?;
        Ok(ended || closed)
    }

    fn decrypt(
        tls: &mut ClientConnection,
        mut sealed: &[u8],
        into: &mut Vec<u8>,
    ) -> io::Result<bool> {
        while !sealed.is_empty() {
            tls.read_tls(&mut sealed)?;
            let state = tls.process_new_packets().map_err(io::Error::other)?;
            // TLS takes no more while it holds a record that nobody has read.
            let held = into.len();
            into.resize(held + state.plaintext_bytes_to_read(), 0);
            tls.reader().read_exact(&mut into[held..])?;
            if state.peer_has_closed() {
                return Ok(true);
            }
        }
        Ok(false)
    }

    fn receive_plain(&self, into: &mut Vec<u8>, deadline: Instant) -> io::Result<usize> {
        let mut piece = [0; 4096];
        loop {
            self.tcp.set_read_timeout(Some(left(deadline)?))?;
            match (&self.tcp).read(&mut piece) {
                Ok(length) => {
                    into.extend_from_slice(&piece[..length]);
                    return Ok(length);
                }
                Err(e) if e.kind() == ErrorKind::Interrupted => {}
                // Each system has its own kind for a read that took too long.
                Err(e) if e.kind() == ErrorKind::WouldBlock => {
                    return Err(ErrorKind::TimedOut.into())
                }
                Err(e) => return Err(e),
            }
        }
    }
}
