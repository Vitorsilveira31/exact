//! Remote checks may stage bytes. Only the healthy session can change the selection.
use super::*;
use exact_delivery::{Error, Refusal, Selection};
use std::{
    cell::Cell,
    io,
    sync::atomic::{AtomicBool, Ordering},
    time::Duration,
};

pub(super) struct Pending {
    store: Delivery,
    before: Selection,
    id: ReleaseId,
}

impl Pending {
    pub(super) fn select(mut self, now: impl FnOnce() -> Option<u64>) -> Result<(), String> {
        let selected = self
            .store
            .activate_if_current_at(self.id, SCHEMA.writes, self.before, now);
        match &selected {
            Ok(()) => refused::keep(&self.store, None),
            // Another process has selected a release meanwhile.
            Err(Error::StaleRelease) => {}
            Err(error) => {
                refused::keep(&self.store, Some(Refusal::new(error, self.id.sequence)));
            }
        }
        selected.map_err(detail)
    }
}

struct Transfer<'a> {
    agent: ureq::Agent,
    cancel: &'a AtomicBool,
    /// A body stopped early. The store reports that as it reports a full disk.
    broken: Cell<bool>,
}

impl Transfer<'_> {
    fn check(&self) -> io::Result<()> {
        if self.cancel.load(Ordering::Acquire) {
            return Err(io::Error::other("Linux update check cancelled"));
        }
        Ok(())
    }

    /// Requests the metadata, or one file of a release: its sequence and length.
    fn get(&self, url: &str, file: Option<(u64, u64)>) -> Result<impl Read + '_, Failure> {
        self.check().map_err(detail)?;
        let sequence = file.map_or(0, |(sequence, _)| sequence);
        let unanswered = |e: &dyn std::fmt::Display| Failure::new(Network, sequence, e);
        let response = self
            .agent
            .get(url)
            .config()
            .timeout_per_read(Some(Duration::from_secs(5)))
            .build()
            .header("Accept-Encoding", "identity")
            .header("Cache-Control", "no-cache")
            .call()
            .map_err(|e| unanswered(&e))?;
        let status = response.status();
        if status != 200 {
            let detail = format!("Update service returned HTTP {status}. Expected 200.");
            // Without metadata there, no update is published (LLP 1030.006 §4).
            if status == 404 && file.is_none() {
                return Err(detail.into());
            }
            return Err(unanswered(&detail));
        }
        let headers = response.headers();
        if headers
            .get_all("content-encoding")
            .iter()
            .any(|v| !v.as_bytes().eq_ignore_ascii_case(b"identity"))
        {
            return Err(unanswered(&"Serve uncompressed Linux update files."));
        }
        if let Some(value) = headers.get("content-length") {
            let size = value
                .to_str()
                .map_err(|e| unanswered(&e))?
                .parse::<u64>()
                .map_err(|e| unanswered(&e))?;
            let detail = "The update service returned an unexpected file length.";
            match file {
                None if size > METADATA_JSON_LIMIT as u64 => {
                    return Err(Failure::new(Signature, 0, detail));
                }
                Some((_, bytes)) if size != bytes => {
                    return Err(Failure::new(Content, sequence, detail));
                }
                _ => {}
            }
        }
        Ok(Body {
            transfer: self,
            reader: response.into_body().into_reader(),
        })
    }
}

struct Body<'a, R> {
    transfer: &'a Transfer<'a>,
    reader: R,
}

impl<R: Read> Read for Body<'_, R> {
    fn read(&mut self, buf: &mut [u8]) -> io::Result<usize> {
        self.transfer.check()?;
        let read = self.reader.read(buf);
        self.transfer.broken.set(read.is_err());
        read
    }
}

pub(super) fn fetch(
    app: &Installation,
    active: ActiveRelease,
    cancel: &AtomicBool,
    now: impl Fn() -> Option<u64>,
) -> Result<Option<Pending>, Failure> {
    let transfer = Transfer {
        agent: crate::http_agent::agent(),
        cancel,
        broken: Cell::new(false),
    };
    transfer.check().map_err(detail)?;
    let mut store = app.store()?;
    let before = store.selection().map_err(Failure::of(0))?;
    if before.release != active {
        return Ok(None);
    }
    // A timed-out reader can briefly outlive its window. Never queue a
    // second network transfer behind it or hold the store's transaction lock.
    let lease = fs::File::options()
        .create(true)
        .truncate(false)
        .write(true)
        .open(app.config.store_root.join("download.lock"))
        .map_err(|e| {
            let failure = Failure::new(Storage, 0, e);
            failure.record(&store);
            failure
        })?;
    lease.try_lock().map_err(detail)?;
    match download(app, &transfer, &mut store, before, now) {
        Ok(Some(id)) => Ok(Some(Pending { store, before, id })),
        Ok(None) => Ok(None),
        Err(failure) => {
            if transfer.check().is_ok() {
                failure.record(&store);
            }
            Err(failure)
        }
    }
}

/// Stages the published release, or returns `None` if it is the one that runs.
fn download(
    app: &Installation,
    transfer: &Transfer,
    store: &mut Delivery,
    before: Selection,
    now: impl Fn() -> Option<u64>,
) -> Result<Option<ReleaseId>, Failure> {
    let mut metadata = Vec::new();
    transfer
        .get(&app.origin, None)?
        .take(METADATA_JSON_LIMIT as u64 + 1)
        .read_to_end(&mut metadata)
        .map_err(|e| Failure::new(Network, 0, e))?;
    transfer.check().map_err(detail)?;
    if store.selection().map_err(Failure::of(0))? != before {
        return Ok(None);
    }
    let (id, blob) = app.stage(store, &metadata, now())?;
    if before.release == ActiveRelease::Staged(id) {
        return Ok(None);
    }
    let refused = Failure::of(id.sequence);
    if store.missing_blobs(id).map_err(&refused)?.contains(&blob) {
        // The bootstrap admits a bare origin as well as a metadata path.
        let parent = app
            .origin
            .rsplit_once('/')
            .filter(|(base, _)| base.contains("://"))
            .map_or(app.origin.as_str(), |(base, _)| base);
        let url = format!("{parent}/blobs/{}", encode_hex(blob.sha256));
        let input = transfer.get(&url, Some((id.sequence, blob.bytes)))?;
        store.stage_blob(id, blob.sha256, input).map_err(|error| {
            if transfer.broken.get() {
                return Failure::new(Network, id.sequence, error);
            }
            refused(error)
        })?;
    }
    transfer.check().map_err(detail)?;
    let mut data = Vec::new();
    store
        .staged_asset(id, ASSET)
        .map_err(&refused)?
        .read_to_end(&mut data)
        .map_err(|e| Failure::new(Storage, id.sequence, e))?;
    app.validate(&data)
        .map_err(|e| Failure::new(Incompatible, id.sequence, e))?;
    Ok(Some(id))
}

impl Installation {
    /// Check the launcher's configured origin after the first mapped paint.
    /// Selecting a release changes the next launch. Replacing the open view
    /// still requires the app's explicit activation command.
    pub fn run_online(mut self) -> Result<(), String> {
        self.online = true;
        self.run()
    }
}

// A check owns a unique cancellation flag. The worker retains it until
// delivery, so no later mount can accept the same completion by accident.
pub(in crate::desktop) struct Completion {
    ticket: Arc<AtomicBool>,
    result: Result<Option<Box<Pending>>, String>,
}

#[derive(Default)]
pub(super) struct Checks {
    last: Option<Instant>,
    ticket: Option<Arc<AtomicBool>>,
    pending: Option<Box<Pending>>,
}

impl Drop for Checks {
    fn drop(&mut self) {
        if let Some(ticket) = self.ticket.take() {
            ticket.store(true, Ordering::Release);
        }
    }
}

impl Checks {
    pub(super) fn start(
        &mut self,
        app: &Installation,
        current: ActiveRelease,
        notify: impl FnOnce(Completion) + Send + 'static,
    ) {
        if !app.online
            || self.ticket.is_some()
            || self.pending.is_some()
            || self
                .last
                .is_some_and(|at| at.elapsed() < Duration::from_secs(2))
        {
            return;
        }
        self.last = Some(Instant::now());
        let ticket = Arc::new(AtomicBool::new(false));
        self.ticket = Some(ticket.clone());
        let app = app.clone();
        let work = thread::Builder::new()
            .name("exact-update".into())
            .spawn(move || {
                let result = fetch(&app, current, &ticket, timestamp)
                    .map(|next| next.map(Box::new))
                    .map_err(|failure| failure.detail);
                if !ticket.load(Ordering::Acquire) {
                    notify(Completion { ticket, result });
                }
            });
        if let Err(e) = work {
            self.ticket = None;
            eprintln!("Cannot start the Linux update check. {e}");
        }
    }

    pub(super) fn receive(&mut self, response: Completion) -> bool {
        if !self
            .ticket
            .as_ref()
            .is_some_and(|t| Arc::ptr_eq(t, &response.ticket))
        {
            return false;
        }
        self.ticket = None;
        match response.result {
            Ok(next) => self.pending = next,
            Err(e) => eprintln!("Cannot check for a Linux update. {e}"),
        }
        true
    }

    /// Returns whether there was a downloaded release to select.
    pub(super) fn publish(&mut self, healthy: bool) -> bool {
        let Some(next) = self.pending.take_if(|_| healthy) else {
            return false;
        };
        if let Err(e) = next.select(timestamp) {
            eprintln!("Cannot select the downloaded Linux update. {e}");
        }
        true
    }
}

#[cfg(test)]
#[test]
fn seeded_network_gtk_ignores_completions_from_a_closed_mount() {
    let ticket = Arc::new(AtomicBool::new(false));
    let old = Checks {
        ticket: Some(ticket.clone()),
        last: None,
        pending: None,
    };
    let late = Completion {
        ticket: ticket.clone(),
        result: Ok(None),
    };
    drop(old);
    assert!(ticket.load(Ordering::Acquire));
    let current = Arc::new(AtomicBool::new(false));
    let mut checks = Checks {
        ticket: Some(current.clone()),
        last: None,
        pending: None,
    };
    assert!(!checks.receive(late));
    assert!(checks.receive(Completion {
        ticket: current,
        result: Ok(None)
    }));
}
