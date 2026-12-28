// Compiled into a Rust provider only when it declares a stream.
use super::{
    module::Json,
    stream::{self, Line},
};

struct Output {
    line: Arc<Line>,
    failure: Arc<Mutex<Option<String>>>,
}

impl stream::Output for Output {
    fn send(&self, value: Json) -> bool {
        self.line.send(value).is_some()
    }

    fn closed(&self) -> bool {
        self.line.closed()
    }

    fn on_close(&self, hook: stream::Hook) {
        self.line.on_close(hook)
    }
}

impl Drop for Output {
    fn drop(&mut self) {
        self.line.end();
    }
}

/// Swift owns the reader. Senders retain only the line, never the worker or Swift objects.
pub struct Reader {
    requests: Sender<Reply>,
    line: Arc<Line>,
}

impl Reader {
    pub fn start(
        worker: &Worker,
        ticket: u64,
        operation: String,
        fields: String,
        capacity: u32,
        lossless: bool,
    ) -> Box<Self> {
        let line = Arc::new(Line::new(capacity, lossless));
        let failure = Arc::new(Mutex::new(None));
        let output = Output {
            line: line.clone(),
            failure: failure.clone(),
        };
        let (requests, queue) = channel::<Reply>();
        let reader = Box::new(Self {
            requests,
            line: line.clone(),
        });
        // Wait away from both the provider and Swift's cooperative thread pool.
        // One request takes one value, even when the opening call is still sending.
        let started = thread::Builder::new()
            .name("module stream".into())
            .spawn(move || {
                for mut reply in queue {
                    let Some(value) = line.next() else {
                        match failure
                            .lock()
                            .unwrap_or_else(PoisonError::into_inner)
                            .take()
                        {
                            Some(reason) => reply.send(REFUSED, &reason),
                            None => reply.send(ANSWERED, ""),
                        }
                        break;
                    };
                    match json::write(&value) {
                        Ok(text) => reply.send(ANSWERED, &text),
                        Err(reason) => {
                            line.close();
                            reply.send(REFUSED, &reason);
                            break;
                        }
                    }
                }
            });
        if started.is_ok() {
            worker.call(
                ticket,
                operation,
                fields,
                Reply {
                    stream: Some(Arc::new(output)),
                    owner: std::ptr::null_mut(),
                    answer: None,
                },
            );
        }
        reader
    }

    pub fn next(&self, reply: Reply) {
        let _ = self.requests.send(reply);
    }

    pub fn stop(&self) {
        self.line.close();
    }
}
