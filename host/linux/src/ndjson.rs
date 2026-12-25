//! An explicit POST with a declared, ordered JSON response (LLP 1016.000 D5).
use crate::{reads::refused, HttpAnswer};
use exact_core_engine::{
    stream::{Record, ResponseStream},
    Capability, CoreEngine,
};
use exact_core_link::PostStream;
use exact_engine_api::{FailureKind, Reply, Ticket, Verdict, Work};
use std::{io::Read, sync::mpsc, thread::JoinHandle, time::Duration};

pub(crate) struct Streams {
    settings: PostStream,
    interrupt: fn(&JoinHandle<()>),
    released: Option<ResponseStream>,
    active: Option<Active>,
}

impl Streams {
    pub(crate) fn new(settings: PostStream, interrupt: fn(&JoinHandle<()>)) -> Self {
        Self {
            settings,
            interrupt,
            released: None,
            active: None,
        }
    }
}

struct Active {
    lease: ResponseStream,
    answer: HttpAnswer,
    worker: JoinHandle<()>,
    agent: ureq::Agent,
    resume: mpsc::Sender<()>,
}

pub(crate) struct Batch {
    ticket: Ticket,
    update: Update,
}

enum Update {
    Records(u64, Vec<Vec<u8>>),
    End(Reply),
}

// Let the display settle before the next batch can reach the mailbox.
pub(crate) struct Resume(mpsc::Sender<()>);
impl Drop for Resume {
    fn drop(&mut self) {
        let _ = self.0.send(());
    }
}

impl Streams {
    pub(crate) fn release<const D: bool, const E: bool, const R: bool, const S: u32>(
        &mut self,
        engine: &mut CoreEngine<D, E, R, S>,
    ) -> Vec<Work<Capability>> {
        if self
            .active
            .as_ref()
            .is_some_and(|a| !engine.stream_active(&a.lease))
        {
            self.finish(refused("response stream stopped"));
        }
        let (work, stream) = engine.take_stream_work(&self.settings.profile);
        self.released = stream.filter(|s| engine.stream_active(s));
        work
    }

    pub(crate) fn selected(&self, work: &Work<Capability>) -> Result<bool, &'static str> {
        let requested = serde_json::from_slice::<serde_json::Value>(&work.body)
            .ok()
            .and_then(|v| v[&self.settings.flag].as_bool())
            .ok_or("missing boolean stream request field")?;
        let granted = self
            .released
            .as_ref()
            .is_some_and(|s| s.ticket() == work.capability.ticket());
        if requested != granted {
            return Err("the stream gate must match the declared request field");
        }
        Ok(granted)
    }

    pub(crate) fn start(&mut self, work: &Work<Capability>, answer: HttpAnswer) {
        let lease = self.released.take().unwrap();
        let agent: ureq::Agent = ureq::Agent::config_builder()
            .http_status_as_error(false)
            .max_redirects(0)
            .proxy(None)
            .timeout_connect(Some(Duration::from_secs(5)))
            .timeout_per_write(Some(self.settings.idle))
            .timeout_per_read(Some(self.settings.idle))
            .build()
            .into();
        let (resume, ready) = mpsc::channel();
        let ticket = lease.ticket();
        let report = answer.reporter();
        let url = work.url.clone();
        let body = work.body.clone();
        let reader = agent.clone();
        let worker = std::thread::Builder::new()
            .name("exact-response".into())
            .spawn(move || {
                let send = |sequence, records| {
                    if !report(Batch {
                        ticket,
                        update: Update::Records(sequence, records),
                    }) || ready.recv().is_err()
                    {
                        return Err(refused("response stream stopped"));
                    }
                    Ok(())
                };
                let result = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
                    read(&reader, &url, &body, send)
                }))
                .unwrap_or_else(|_| Err(refused("response reader failed")));
                report(Batch {
                    ticket,
                    update: Update::End(result.unwrap_or_else(|error| error)),
                });
            });
        match worker {
            Ok(worker) => {
                self.active = Some(Active {
                    lease,
                    worker,
                    agent,
                    answer,
                    resume,
                })
            }
            Err(_) => answer.give(refused("could not start the response reader")),
        }
    }

    // The window owns settlement. A blocked read cannot keep Stop pending.
    fn finish(&mut self, reply: Reply) {
        if let Some(active) = self.active.take() {
            active.agent.shutdown();
            (self.interrupt)(&active.worker);
            active.answer.give(reply);
        }
    }

    pub(crate) fn deliver<const D: bool, const E: bool, const R: bool, const S: u32>(
        &mut self,
        engine: &mut CoreEngine<D, E, R, S>,
        batch: Batch,
    ) -> Option<Resume> {
        let active = self
            .active
            .as_mut()
            .filter(|a| a.lease.ticket() == batch.ticket)?;
        let (sequence, records) = match batch.update {
            Update::End(reply) => {
                self.finish(reply);
                return None;
            }
            Update::Records(sequence, records) => (sequence, records),
        };
        let mut send =
            |i, record| engine.deliver_record(&mut active.lease, i, record) == Verdict::Accepted;
        let accepted = if sequence == 0 {
            send(0, Record::Open)
        } else {
            records
                .iter()
                .zip(sequence..)
                .all(|(line, i)| send(i, Record::Json(line)))
        };
        if !accepted {
            self.finish(refused("response record refused"));
            return None;
        }
        Some(Resume(active.resume.clone()))
    }
}

fn interrupted(error: ureq::Error) -> Reply {
    if matches!(error, ureq::Error::Timeout(_))
        || matches!(&error, ureq::Error::Io(e) if e.kind()==std::io::ErrorKind::TimedOut)
    {
        return Reply::Failed {
            kind: FailureKind::Timeout,
            message: "response stream timed out".into(),
        };
    }
    crate::reads::failure(error)
}

fn read(
    agent: &ureq::Agent,
    url: &str,
    body: &[u8],
    send: impl Fn(u64, Vec<Vec<u8>>) -> Result<(), Reply>,
) -> Result<Reply, Reply> {
    let mut response = agent
        .post(url)
        .header("Content-Type", "application/json")
        .header("Accept", "application/x-ndjson")
        .send(body)
        .map_err(interrupted)?;
    let mut headers = response
        .headers()
        .get_all(ureq::http::header::CONTENT_TYPE)
        .iter();
    let media = headers
        .next()
        .and_then(|h| h.to_str().ok())
        .and_then(|s| s.split(';').next())
        .unwrap_or_default()
        .trim();
    if response.status() != 200
        || !media.eq_ignore_ascii_case("application/x-ndjson")
        || headers.next().is_some()
    {
        return Err(refused("expected HTTP 200 and application/x-ndjson"));
    }
    send(0, vec![])?;
    let mut input = response.body_mut().as_reader();
    let mut buffer = [0; 8192];
    let mut total = 0;
    let mut sequence = 1;
    let mut line = Vec::new();
    let mut last = Vec::new();
    loop {
        let n = input.read(&mut buffer).map_err(|e| interrupted(e.into()))?;
        if n == 0 {
            break;
        }
        let mut error = None;
        let mut records = Vec::new();
        for &byte in &buffer[..n] {
            total += 1;
            if total > 8 * 1024 * 1024 {
                error = Some("response stream exceeded 8 MiB");
                break;
            }
            if byte != b'\n' {
                if line.last() == Some(&b'\r') {
                    error = Some("expected LF after CR in response stream");
                    break;
                }
                if line.len() == 65536 && byte != b'\r' {
                    error = Some("response record exceeded 64 KiB");
                    break;
                }
                line.push(byte);
                continue;
            }
            if line.last() == Some(&b'\r') {
                line.pop();
            }
            records.push(std::mem::take(&mut line));
            if records.len() == 16 {
                last.clone_from(records.last().unwrap());
                send(sequence, std::mem::take(&mut records))?;
                sequence += 16;
            }
        }
        if let Some(record) = records.last() {
            last.clone_from(record);
            let count = records.len() as u64;
            send(sequence, records)?;
            sequence += count;
        }
        if let Some(why) = error {
            return Err(refused(why));
        }
    }
    if !line.is_empty() || last.is_empty() {
        return Err(refused("incomplete response stream"));
    }
    Ok(Reply::Response {
        status: 200,
        headers: vec![],
        body: last,
    })
}

impl Drop for Streams {
    fn drop(&mut self) {
        self.finish(refused("response stream closed"));
    }
}
