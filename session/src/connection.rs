//! Route each client’s requests to the session thread and return its replies.
use super::*;

#[cfg(unix)]
pub(super) fn accept(
    listener: UnixListener,
    calls: mpsc::Sender<Msg>,
    closed: Arc<AtomicBool>,
    paint: Option<Arc<paint_requests::Ingress>>,
) {
    for (id, stream) in listener.incoming().enumerate() {
        if closed.load(Ordering::SeqCst) {
            return;
        }
        let Ok(stream) = stream else { continue };
        let calls = calls.clone();
        let paint = paint.clone();
        std::thread::spawn(move || {
            connection(id, stream, &calls, paint.as_deref());
            let _ = calls.send(Msg::Detach(id));
        });
    }
}

pub(super) const CLOSED: &str = "the session has closed";

pub(super) fn refused(seq: u64, code: Code, message: &str) -> Reply {
    let (checkpoint, result) = (String::new(), Err(Refused::new(code, message)));
    Reply {
        seq,
        checkpoint,
        result,
    }
}

/// One client: each request in turn, refused unread when out of sequence.
#[cfg(unix)]
fn connection(
    id: usize,
    stream: UnixStream,
    calls: &mpsc::Sender<Msg>,
    paint: Option<&paint_requests::Ingress>,
) {
    let (Ok(mut out), Ok(closer)) = (stream.try_clone(), stream.try_clone()) else {
        return;
    };
    if calls.send(Msg::Attach(id, closer)).is_err() {
        let _ = send(&mut out, &refused(0, Code::Closed, CLOSED));
        return;
    }
    let (mut lines, mut next, mut line) = (BufReader::new(stream), 1, String::new());
    loop {
        line.clear();
        if !matches!(lines.read_line(&mut line), Ok(1..)) {
            return;
        }
        let (seq, op) = match serde_json::from_str::<Request>(&line) {
            Err(e) => (0, Err((Code::Malformed, format!("not a request: {e}")))),
            Ok(r) if r.seq != next => {
                let message = format!("request {} arrived where {next} was due", r.seq);
                (r.seq, Err((Code::OutOfOrder, message)))
            }
            Ok(Request { seq, op: Op::Close }) => {
                if let Some(paint) = paint {
                    paint.barrier();
                }
                return close_connection(seq, out, lines.into_inner(), calls);
            }
            Ok(r) => {
                next += 1;
                (r.seq, Ok(r.op))
            }
        };
        if line.capacity() > 64 * 1024 {
            line = String::new();
        }
        let op = op.map_err(|(code, message)| Refused { code, message });
        let reply = dispatch(calls, seq, op, paint);
        if send(&mut out, &reply).is_err() {
            return;
        }
    }
}

pub(super) fn dispatch(
    calls: &mpsc::Sender<Msg>,
    seq: u64,
    op: Result<Op, Refused>,
    paint: Option<&paint_requests::Ingress>,
) -> Reply {
    let (tell, told) = mpsc::channel();
    let call = match op {
        Ok(Op::Close) => Msg::Close(Closing {
            seq,
            tell,
            #[cfg(unix)]
            flush: None,
        }),
        op => Msg::Call(seq, op, tell),
    };
    let sent = match paint {
        Some(p) => p.send(calls, call),
        None => calls.send(call),
    };
    sent.ok()
        .and_then(|()| told.recv().ok())
        .unwrap_or_else(|| refused(seq, Code::Closed, CLOSED))
}

#[cfg(unix)]
const CLOSE_WRITE_BOUND: Duration = Duration::from_millis(250);

pub(super) struct Closing {
    pub(super) seq: u64,
    tell: mpsc::Sender<Reply>,
    #[cfg(unix)]
    flush: Option<(mpsc::Receiver<()>, UnixStream)>,
}

impl Closing {
    pub(super) fn answer(self, reply: Reply) {
        if self.tell.send(reply).is_err() {
            return;
        }
        #[cfg(unix)]
        if let Some((written, stream)) = self.flush {
            Self::wait_for_flush(written, stream);
        }
    }

    #[cfg(unix)]
    fn wait_for_flush(written: mpsc::Receiver<()>, stream: UnixStream) {
        // Keep the resident alive until its final reply is flushed. A peer that stops
        // reading can block the writer, so end that write when the wait expires.
        let wait = |bound| written.recv_timeout(bound);
        #[cfg(test)]
        let result = close_tests::wait_for_write(CLOSE_WRITE_BOUND, wait);
        #[cfg(not(test))]
        let result = wait(CLOSE_WRITE_BOUND);
        if result == Err(Woke::Timeout) {
            let _ = stream.shutdown(std::net::Shutdown::Write);
        }
    }
}

#[cfg(unix)]
fn close_connection(seq: u64, mut out: UnixStream, stream: UnixStream, calls: &mpsc::Sender<Msg>) {
    let (tell, told) = mpsc::channel();
    let (done, written) = mpsc::channel();
    let close = Closing {
        seq,
        tell,
        flush: Some((written, stream)),
    };
    let reply = calls
        .send(Msg::Close(close))
        .ok()
        .and_then(|()| told.recv().ok())
        .unwrap_or_else(|| refused(seq, Code::Closed, CLOSED));
    #[cfg(test)]
    if matches!(
        reply.result,
        Ok(api::Answer::Closed(_) | api::Answer::Unsaved { .. })
    ) {
        close_tests::before_write(&mut out);
    }
    if send(&mut out, &reply).is_ok() {
        #[cfg(test)]
        close_tests::flushed();
        let _ = done.send(());
    }
}
