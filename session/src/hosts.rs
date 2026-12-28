//! The hosts a session holds by name (LLP 1172.025 A2a). Each is launched by the launcher
//! registered under its name, at the first record aimed at it, and keeps its own journal:
//! the opens, inputs and completions the session sent it since launch, each with the URL
//! and requests it reached. A completion names its request by its order of release since
//! launch, as the session first saw it among the host's requests, since a relaunched app
//! mints its own tickets. A checkpoint is a prefix of the journal. Scoped checkpoints
//! are specific to the launch that recorded them.
//!
//! A token edit aimed at a host is checked against the app's design file, sent to the host,
//! and written to the file once the host has taken it: the file is the session's, so it
//! changes once per accepted edit, and a replay sends the edit to the host alone. A typed
//! edit is the same against the app's source.
//!
//! A close ends a host and the session forgets it, so the next record aimed at it launches
//! it fresh. The host's directory, which the session keyed, goes once the host has closed.
use crate::api::{self, Answer as Said, Code, Refused, Until};
use crate::condition::presented_on;
use crate::edit::WriteError;
use crate::waiting::{recheck, Waiting};
use exact_diag::{ids, Applicability, Diagnostic, Fix};
use exact_session_host::selection::{Identity, Query, Selection};
use exact_session_host::{
    same_request, Answer, Answered, CapabilityInfo, CheckedStyle, CheckedToken, Host,
    JournalDisposition, JournalReceipt, Launched, Record, Reopened, ReplayCheck, ReplayPoint,
    Revisions, Ticket, Work,
};
#[cfg(test)]
use exact_session_host::{selection::Place, StyleAccepted};
use std::collections::BTreeMap;
use std::hash::{BuildHasher, RandomState};
use std::path::{Path, PathBuf};
use std::sync::{
    atomic::{AtomicU64, Ordering},
    mpsc, Arc,
};
use std::time::Instant;

pub(crate) mod journal;
mod replay;
mod running;
mod style;
mod undo;
use journal::Sent;
use replay::ReplayLaunch;
use undo::{AcceptedEdit, SavedSplice, UndoEdit};

pub use exact_session_host::Hosts;

/// A host's URL and outstanding requests in release order. Equality ignores capabilities.
#[derive(Clone, Debug, Default)]
struct Reached(String, Vec<Work<CapabilityInfo>>);

impl Reached {
    fn matches(&self, url: &str, work: &[Work<CapabilityInfo>]) -> bool {
        self.0 == url
            && self.1.len() == work.len()
            && self.1.iter().zip(work).all(|(a, b)| same_request(a, b))
    }
}

impl PartialEq for Reached {
    fn eq(&self, other: &Self) -> bool {
        self.matches(&other.0, &other.1)
    }
}

enum OfferError {
    Write {
        error: WriteError,
        recovery: Option<String>,
    },
    Refused(Refused),
}

impl From<OfferError> for Refused {
    fn from(error: OfferError) -> Self {
        match error {
            OfferError::Write { error, recovery } => {
                let mut message = String::from(error);
                if let Some(recovery) = recovery {
                    message.push_str("; ");
                    message.push_str(&recovery);
                }
                Refused::new(Code::EditRefused, message)
            }
            OfferError::Refused(refusal) => refusal,
        }
    }
}

enum PointReached {
    Observed(Reached),
    Prior(usize),
}

impl From<Reached> for PointReached {
    fn from(reached: Reached) -> Self {
        Self::Observed(reached)
    }
}

type ReleaseKey = (u64, u64, u64, Ticket);

fn release_key(capability: &CapabilityInfo) -> ReleaseKey {
    (
        capability.session,
        capability.generation,
        capability.owner,
        capability.ticket,
    )
}

fn remember_releases(released: &mut Vec<CapabilityInfo>, work: &[Work<CapabilityInfo>]) {
    for item in work {
        if !released.contains(&item.capability) {
            released.push(item.capability.clone());
        }
    }
}

/// Wire aliases for work verified by a carrier's replay.
#[derive(Default)]
struct RestoredReleases {
    by_ticket: BTreeMap<Ticket, (CapabilityInfo, CapabilityInfo)>,
}
impl RestoredReleases {
    fn verified(before: &[Work<CapabilityInfo>], after: &[Work<CapabilityInfo>]) -> Self {
        let by_ticket = before
            .iter()
            .zip(after)
            .filter(|(old, new)| {
                old.capability.ticket == new.capability.ticket
                    && old.capability != new.capability
                    && same_request(old, new)
            })
            .map(|(old, new)| {
                (
                    new.capability.ticket,
                    (old.capability.clone(), new.capability.clone()),
                )
            })
            .collect();
        Self { by_ticket }
    }

    fn issued<'a>(&'a self, claimed: &'a CapabilityInfo) -> &'a CapabilityInfo {
        match self.by_ticket.get(&claimed.ticket) {
            Some((old, live)) if claimed == old => live,
            _ => claimed,
        }
    }

    fn publish(&self, work: &mut [Work<CapabilityInfo>]) {
        if self.by_ticket.is_empty() {
            return;
        }
        for work in work {
            if let Some((old, live)) = self.by_ticket.get(&work.capability.ticket) {
                if work.capability == *live {
                    work.capability.clone_from(old);
                }
            }
        }
    }
}

#[cfg(test)]
#[derive(Default)]
struct ReleaseProbe {
    lookups: usize,
    visits: usize,
    scan: bool,
}

struct ReplayScope {
    /// The replay cursor and the length of the request log at each checkpoint.
    points: Vec<(ReplayPoint, usize)>,
    wake: Option<Arc<()>>,
    releases: BTreeMap<ReleaseKey, usize>,
    #[cfg(test)]
    release_probe: ReleaseProbe,
}

pub(crate) struct Held {
    host: Launched,
    /// This host's name, once it runs on live time.
    live: Option<String>,
    launch: ReplayLaunch,
    replay_dir: Option<tempfile::TempDir>,
    at: Revisions,
    /// Each event sent since launch.
    journal: Vec<Sent>,
    /// Zero-based index of the earliest secure type on the current replay baseline.
    first_secure_type: Option<usize>,
    /// `points[n]`: the digest of the journal's first `n` events, and what they reached.
    points: Vec<(u64, PointReached)>,
    replay: Option<Box<ReplayScope>>,
    /// Every request released since launch, in order of release.
    released: Vec<CapabilityInfo>,
    aliases: RestoredReleases,
    /// The texts read under a test id after the journal's first `n` events.
    reads: Vec<(usize, String, Vec<String>)>,
    selection: Vec<(usize, Option<Identity>)>,
    edit_serial: Arc<AtomicU64>,
    edits: Vec<AcceptedEdit>,
    unrestored: Option<Refused>,
}

impl Held {
    fn ready(&mut self) -> Result<(), Refused> {
        if let Launched::InPlace(carrier) = &mut self.host {
            carrier
                .ready()
                .map_err(|error| Refused::new(Code::Busy, error))?;
        }
        Ok(())
    }

    fn available(&self) -> Result<(), Refused> {
        self.unrestored.clone().map_or(Ok(()), Err)
    }

    /// The verb of `record`, if the host stated it refuses it.
    fn refuses(&self, record: &Record) -> Option<&'static str> {
        let refuses = &self.host.about().refuses;
        record.verb().filter(|v| refuses.iter().any(|r| r == v))
    }

    /// One record; a verb the host stated it refuses is refused by name, unsent.
    fn send(&mut self, record: Record) -> Answer {
        self.send_journaled(record).answer
    }

    fn send_journaled(&mut self, record: Record) -> JournalReceipt {
        if let Some(verb) = self.refuses(&record) {
            let (at, result) = (self.at, Err(Box::new(self.host.about().refusal(verb))));
            return JournalReceipt {
                answer: Answer { at, result },
                disposition: JournalDisposition::Omit,
            };
        }
        let mut receipt = self.host.send_journaled(record);
        self.at = receipt.answer.at;
        if let Ok(Answered::Requests(work)) = &mut receipt.answer.result {
            self.remember(work);
            self.aliases.publish(work);
        }
        receipt
    }

    fn remember(&mut self, work: &[Work<CapabilityInfo>]) {
        if let Some(scope) = &mut self.replay {
            for work in work {
                #[cfg(test)]
                {
                    scope.release_probe.lookups += 1;
                    if scope.release_probe.scan {
                        for capability in &self.released {
                            std::hint::black_box(capability);
                            scope.release_probe.visits += 1;
                        }
                    }
                }
                let capability = &work.capability;
                if let std::collections::btree_map::Entry::Vacant(entry) =
                    scope.releases.entry(release_key(capability))
                {
                    entry.insert(self.released.len());
                    self.released.push(capability.clone());
                }
            }
            return;
        }
        remember_releases(&mut self.released, work);
    }

    fn release_position(&self, capability: &CapabilityInfo) -> Option<usize> {
        let capability = self.aliases.issued(capability);
        if let Some(scope) = &self.replay {
            let &position = scope.releases.get(&release_key(capability))?;
            return (self.released[position] == *capability).then_some(position);
        }
        self.released.iter().position(|c| c == capability)
    }

    fn reached(&mut self) -> Result<Reached, String> {
        if self.replay.is_some() {
            let replay = self.host.calls().expect("scoped replay host");
            let Reopened { at, url, work } = replay.observe()?;
            self.at = at;
            self.remember(&work);
            return Ok(Reached(url, work));
        }
        let (url, requests) = (self.send(Record::Url), self.send(Record::Requests));
        let (Ok(Answered::Url(url)), Ok(Answered::Requests(work))) = (url.result, requests.result)
        else {
            return Err("the host did not answer its URL and requests".into());
        };
        Ok(Reached(url, work))
    }

    fn reached_at(&self, point: usize) -> usize {
        match self.points[point].1 {
            PointReached::Observed(_) => point,
            PointReached::Prior(prior) => prior,
        }
    }

    fn observation(&self, point: usize) -> &Reached {
        let PointReached::Observed(reached) = &self.points[self.reached_at(point)].1 else {
            unreachable!("a checkpoint refers directly to the last observation");
        };
        reached
    }

    fn publish(&mut self, sent: Sent, reached: impl Into<PointReached>) {
        self.publish_splice(sent, reached, None);
    }

    fn publish_splice(
        &mut self,
        sent: Sent,
        reached: impl Into<PointReached>,
        source: Option<UndoEdit>,
    ) {
        let mut at = self.points[self.journal.len()].0;
        if let Some(scope) = &mut self.replay {
            let replay = self.host.calls().expect("scoped replay host");
            let points = &mut scope.points;
            let point = replay.replay_point();
            if points
                .last()
                .is_some_and(|(prior, _)| prior.answer != point.answer)
            {
                at = crate::digest(at, &point.answer.to_le_bytes());
            }
            points.push((point, self.released.len()));
        }
        self.points.push((sent.digest(at), reached.into()));
        if sent.is_edit() {
            let serial = self.edit_serial.fetch_add(1, Ordering::Relaxed) + 1;
            let head = self.undo_head(source.as_ref());
            self.edits.push(AcceptedEdit {
                point: self.journal.len() + 1,
                id: format!("host-{serial}"),
                source,
                head,
                previous: self.edits.last().and_then(|edit| edit.head),
            });
        }
        match sent {
            Sent::SecureType => {
                self.first_secure_type.get_or_insert(self.journal.len());
            }
            Sent::ReopenedToken(..) => self.first_secure_type = None,
            _ => {}
        }
        self.journal.push(sent);
    }

    fn edited(
        &self,
        answer: Answer,
        diff: Vec<String>,
        design: Option<String>,
        place: Option<api::EditPlace>,
        undid: Option<String>,
    ) -> Result<Said, Refused> {
        let edit = self
            .edits
            .last()
            .expect("an accepted edit has a journal entry");
        assert_eq!(edit.point, self.journal.len());
        Ok(Said::Edited {
            diff,
            host: serde_json::to_value(answer)
                .map_err(|e| Refused::new(Code::Malformed, e.to_string()))?,
            design: design.unwrap_or_else(|| self.host.about().design.clone()),
            edit: edit.id.clone(),
            place,
            undid,
        })
    }

    fn rewind_to(&mut self, n: usize) {
        self.points.truncate(n + 1);
        self.reads.retain(|r| r.0 <= n);
        self.selection.retain(|(after, _)| *after <= n);
        self.truncate_journal(n);
    }

    fn truncate_journal(&mut self, n: usize) {
        self.edits.retain(|edit| edit.point <= n);
        self.journal.truncate(n);
        if self.first_secure_type.is_some_and(|index| index >= n) {
            self.first_secure_type = None;
        }
        shrink!(self.journal, self.edits, self.points);
        shrink!(self.reads, self.selection, self.released);
    }

    fn note_answers(&mut self) -> Result<bool, String> {
        if self.live.is_some() {
            return Ok(false);
        }
        if let Some(scope) = &self.replay {
            let replay = self.host.calls().expect("scoped replay host");
            if scope
                .points
                .last()
                .is_some_and(|(prior, _)| prior.answer != replay.replay_point().answer)
            {
                let Reopened { at, url, work } = replay.observe()?;
                self.at = at;
                self.remember(&work);
                self.publish(Sent::Carrier, Reached(url, work));
                return Ok(true);
            }
        }
        Ok(false)
    }

    fn attach_wake(&mut self, name: &str, owner: Option<&mpsc::Sender<crate::Msg>>) {
        if let Some(scope) = &mut self.replay {
            let host = self.host.calls().expect("scoped replay host");
            let Some(owner) = owner else {
                host.set_wake(None);
                return;
            };
            let tag = Arc::new(());
            let key = tag.clone();
            let name: Arc<str> = name.into();
            let tell = owner.clone();
            host.set_wake(Some(Arc::new(move || {
                let _ = tell.send(crate::Msg::Hosted(name.clone(), key.clone()));
            })));
            scope.wake = Some(tag);
        }
    }

    fn detach_wake(&mut self) {
        if self
            .replay
            .as_mut()
            .and_then(|scope| scope.wake.take())
            .is_some()
        {
            self.host
                .calls()
                .expect("scoped replay host")
                .set_wake(None);
        }
    }

    fn reopen_in_place(&mut self, n: usize, app: Option<&Path>) -> Result<String, String> {
        for event in &self.journal[n..] {
            let path = match event {
                Sent::Styled(_, file, _) => file,
                Sent::Inverse(_, index) => &self.edits[*index].saved().splice.file,
                Sent::Record(Record::SetToken { .. }) | Sent::ReopenedToken(..) => "app.forma",
                _ => continue,
            };
            return Err(format!(
                "The checkpoint predates the saved edit in {path}; revert that edit before reopening"
            ));
        }
        if let Some(app) = app {
            if exact_session_host::revision(app)? != self.host.about().design {
                return Err(
                    "app.contract or app.forma changed since publication; open a new session"
                        .into(),
                );
            }
        }
        let wanted = self.observation(n).clone();
        let base = self.journal[..n]
            .iter()
            .rposition(|sent| matches!(sent, Sent::ReopenedToken(..)));
        let base_url = base.map(|i| self.observation(i + 1).0.clone());
        let journal = &self.journal[..n];
        let points = &self.points[..=n];
        let checks = self.reads.iter().filter(|(point, _, _)| *point == n);
        let mut reached_at = Revisions::default();
        let mut released = vec![];
        let Launched::InPlace(carrier) = &mut self.host else {
            unreachable!("the in-place carrier stages its replay");
        };
        carrier.replay_checkpoint(&mut |host| {
            let mut start = 0;
            let mut current_url = String::new();
            if let Some((base, url)) = base.zip(base_url.as_ref()) {
                let Sent::ReopenedToken(_, prior) = &journal[base] else {
                    unreachable!()
                };
                released.extend_from_slice(&self.released[..*prior]);
                Self::replay_url(host, url)?;
                let (_, reached) = Self::observe(host)?;
                remember_releases(&mut released, &reached.1);
                current_url = reached.0;
                start = base + 1;
            }
            for (i, event) in journal.iter().enumerate().skip(start) {
                if matches!(
                    event,
                    Sent::Selection(_)
                        | Sent::Styled(..)
                        | Sent::Inverse(..)
                        | Sent::Record(Record::SetToken { .. })
                ) {
                    if let PointReached::Observed(expected) = &points[i + 1].1 {
                        if current_url != expected.0 {
                            Self::replay_url(host, &expected.0)?;
                            let (_, reached) = Self::observe(host)?;
                            remember_releases(&mut released, &reached.1);
                            current_url = reached.0;
                        }
                    }
                }
                if matches!(event, Sent::Selection(_)) {
                    continue;
                }
                let record = Self::replay_record(event, &released)?;
                let receipt = match event {
                    Sent::Styled(_, _, Some(place)) => {
                        match undo::argument_splice(&self.edits, i) {
                            Some(splice) => JournalReceipt::keep(host.send_inverse(record, splice)),
                            None => JournalReceipt::keep(host.replay_style_at(record, place)),
                        }
                    }
                    Sent::Inverse(_, index) => JournalReceipt::keep(
                        host.send_inverse(record, &self.edits[*index].saved().splice),
                    ),
                    _ => host.send_journaled(record),
                };
                let answer = event.replayed(i, receipt)?;
                if !answer
                    .result
                    .as_ref()
                    .is_ok_and(|answer| event.admits(answer))
                {
                    return Err(format!("Event {i} replays refused: {:?}", answer.result));
                }
                let (_, reached) = Self::observe(host)?;
                remember_releases(&mut released, &reached.1);
                current_url = reached.0;
            }
            let (at, reached) = Self::observe(host)?;
            reached_at = at;
            if reached != wanted {
                return Err(format!(
                    "The replay reaches {reached:?}, expected {wanted:?}"
                ));
            }
            for (_, test_id, expected) in checks.clone() {
                match host.send(Record::Texts(test_id.clone())).result {
                    Ok(Answered::Texts(actual)) if &actual == expected => {}
                    actual => {
                        return Err(format!(
                            "`{test_id}` replays as {actual:?}, expected {expected:?}"
                        ));
                    }
                }
            }
            Ok(())
        })?;
        self.at = reached_at;
        self.released = released;
        self.rewind_to(n);
        Ok(wanted.0)
    }

    fn replay_url(host: &mut dyn Host, url: &str) -> Result<(), String> {
        match host.send(Record::Open(url.to_owned())).result {
            Ok(Answered::Opened(Ok(_))) => Ok(()),
            result => Err(format!("Open the replay at {url}: {result:?}")),
        }
    }

    fn reopen_by_records(&mut self, n: usize) -> Result<String, String> {
        self.ensure_replayable(n)?;
        let (dir, mut candidate) = self.launch.candidate(&self.host)?;
        let result = self.replay_records(n, &mut candidate);
        if result.is_ok() {
            let mut retired = std::mem::replace(&mut self.host, candidate);
            retired.send(Record::Close);
            self.replay_dir = Some(dir);
        } else {
            candidate.send(Record::Close);
        }
        result
    }

    fn replay_records(&mut self, n: usize, candidate: &mut Launched) -> Result<String, String> {
        let reached_at = self.reached_at(n);
        let PointReached::Observed(wanted) = &self.points[reached_at].1 else {
            unreachable!("a checkpoint observation");
        };
        let mut released = Vec::new();
        for (i, sent) in self.journal[..n].iter().enumerate() {
            if matches!(sent, Sent::Selection(_)) {
                continue;
            }
            let record = Held::replay_record(sent, &released)?;
            let receipt = match sent {
                Sent::Styled(_, _, Some(place)) => JournalReceipt::keep(
                    candidate
                        .staged_at()
                        .ok_or("The carrier cannot replay a selected style edit")?
                        .replay_style_at(record, place),
                ),
                _ => candidate.send_journaled(record),
            };
            let answer = sent.replayed(i, receipt)?;
            match answer.result {
                Ok(answer) if sent.admits(&answer) => {}
                Ok(answer) => return Err(format!("event {i} replays refused: {answer:?}")),
                Err(d) => return Err(format!("event {i} replays refused: {}", d.message)),
            }
            let (_, reached) = Held::observe(candidate)?;
            remember_releases(&mut released, &reached.1);
        }
        candidate.send(Record::Cancelled);
        let (mut at, reached) = Held::observe(candidate)?;
        remember_releases(&mut released, &reached.1);
        let mut differs = (&reached != wanted).then(|| format!("{reached:?}, not {wanted:?}"));
        for (_, test_id, texts) in self.reads.iter().filter(|r| r.0 == n) {
            let answer = candidate.send(Record::Texts(test_id.clone()));
            at = answer.at;
            match answer.result {
                Ok(Answered::Texts(t)) if t == *texts => {}
                now => differs = differs.or(Some(format!("`{test_id}`: {now:?}, not {texts:?}"))),
            }
        }
        if let Some(message) = differs {
            return Err(format!(
                "the replay reaches {message}; the app or the host changed since"
            ));
        }
        self.at = at;
        if candidate.about().host == exact_session_host::ENGINE {
            self.aliases = RestoredReleases::verified(&wanted.1, &reached.1);
        }
        self.released = released;
        self.rewind_to(n);
        self.unrestored = None;
        Ok(reached.0)
    }

    fn checkpoint(&self, n: usize) -> String {
        if self.live.is_some() {
            return "live".into();
        }
        api::checkpoint(n as u64, self.points[n].0)
    }

    /// A token edit: checked against the design file, then sent; the file is written once
    /// the host takes it, and as it was when either refuses. A host that states it refuses
    /// the verb is not asked, and the file is not read.
    fn edit(
        &mut self,
        app: Option<PathBuf>,
        record: Record,
        permit: Option<&crate::paint_requests::Permit>,
    ) -> Result<Said, Refused> {
        self.require_replay("set-token", Code::EditRefused)?;
        let (Record::SetToken { name, value, range }, None) = (&record, self.refuses(&record))
        else {
            return host_said(self.send(record));
        };
        let no_app = "the session acts for no app directory, so it holds no design to edit";
        let app = app.ok_or_else(|| Refused::new(Code::Malformed, no_app))?;
        if matches!(self.host, Launched::InPlace(_)) {
            return self.edit_kept_design(&app, record, permit);
        }
        if range.is_some() {
            return token_refused(
                self.at,
                format!("`{name}`: use a kept web session to supply a dial range"),
            );
        }
        if contract::design_path(&app).is_none() {
            return token_refused(
                self.at,
                format!("set-token {name}: add app.forma beside app.contract; it has none"),
            );
        }
        let mut answer = None;
        let mut reached = None;
        let platform = self.host.about().platform.clone();
        let mut session = contract::CompileSession::for_target(platform.as_deref());
        let edit = session.edit_design_token(&app, name, value, |_, _| {
            let mut taken = self.host.send(record.clone());
            if let Ok(other) = &taken.result {
                if !matches!(other, Answered::TokenSet(_)) {
                    taken = Answer {
                        at: self.at,
                        result: Err(Box::new(style::protocol_refusal("set-token", other))),
                    };
                }
            }
            let refused = taken.result.as_ref().err().map(|d| d.message.clone());
            answer = Some(taken);
            if let Some(refused) = refused {
                return Err(refused);
            }
            reached = Some(self.reached()?);
            Ok(())
        });
        let edit = edit.and_then(|edit| {
            let rev = exact_session_host::revision(app.parent().expect("app directory"))?;
            Ok((edit.changed_lines(), rev))
        });
        match (edit, answer) {
            (Ok((diff, design)), Some(taken)) => {
                self.publish(
                    Sent::Record(record),
                    reached.expect("an accepted edit observed the host"),
                );
                self.edited(taken, diff, Some(design), None, None)
            }
            (Err(_), Some(taken)) if taken.result.is_err() => host_said(taken),
            (Err(e), _) => token_refused(self.at, format!("the design refused the edit: {e}")),
            (Ok(_), None) => unreachable!("the file is written only once the host took the edit"),
        }
    }
}

fn token_refused(at: Revisions, message: impl Into<String>) -> Result<Said, Refused> {
    style::edit_refused(
        at,
        Diagnostic::new(ids::SESSION_REFUSED, message).lost("Nothing ran."),
    )
}

impl Held {
    fn edit_kept_design(
        &mut self,
        app: &Path,
        record: Record,
        permit: Option<&crate::paint_requests::Permit>,
    ) -> Result<Said, Refused> {
        let malformed = |e: String| Refused::new(Code::Malformed, e);
        let Launched::InPlace(carrier) = &mut self.host else {
            unreachable!("only a kept carrier prepares and stages its design")
        };
        let dir = app.parent().expect("app directory");
        if exact_session_host::revision(dir).map_err(malformed)? != carrier.about().design {
            return token_refused(
                self.at,
                "The app changed since the page was published. Reopen it before editing.",
            );
        }
        let path = contract::design_path(app);
        let mut staged = None;
        let mut diff = Vec::new();
        let mut splice = None;
        let holder = carrier.edit_holder().clone();
        let mut stage = |before: &str, after: &str| {
            let path = path
                .as_deref()
                .ok_or("The app has no selected design. Reopen it after adding one.")?;
            staged = Some(crate::edit::stage_text_for(
                path,
                before,
                after,
                holder.clone(),
            )?);
            splice = SavedSplice::design(dir, path, before, after);
            for (old, new) in before.lines().zip(after.lines()) {
                if old != new {
                    diff.extend([format!("-{old}"), format!("+{new}")]);
                }
            }
            Ok(())
        };
        let checked = CheckedToken {
            stage: &mut stage,
            claim: &|| permit.is_none_or(crate::paint_requests::Permit::publish),
        };
        let mut taken = carrier.send_token(record.clone(), checked);
        if !matches!(taken.result, Ok(Answered::TokenSet(_))) {
            return host_said(taken);
        }
        let stage = staged.expect("a kept design is staged before the carrier sends it");
        let sent = if matches!(
            taken.result,
            Ok(Answered::TokenSet(exact_session_host::Applied::Reopen))
        ) {
            Sent::ReopenedToken(record, self.released.len())
        } else {
            Sent::Record(record)
        };
        let undo = splice.map_or(UndoEdit::Barrier, UndoEdit::Splice);
        self.commit_offer(stage, sent, &mut taken, undo)?;
        self.edited(taken, diff, None, None, None)
    }

    fn commit_offer(
        &mut self,
        stage: crate::edit::Staged,
        sent: Sent,
        taken: &mut Answer,
        source: UndoEdit,
    ) -> Result<(), OfferError> {
        let Launched::InPlace(carrier) = &mut self.host else {
            unreachable!("only a kept carrier can offer an edit")
        };
        let position = carrier
            .position(false)
            .map_err(|error| {
                WriteError::Failed(format!("Read the edit URL and outstanding work: {error}"))
            })
            .and_then(|frame| stage.commit().map(|()| frame));
        let frame = match position {
            Ok(frame) => frame,
            Err(error) => {
                let recovery = carrier
                    .decide_edit(false)
                    .err()
                    .map(|why| format!("restore the accepted page: {why}"));
                return Err(OfferError::Write { error, recovery });
            }
        };
        self.at = frame.at;
        self.remember(&frame.work);
        self.publish_splice(sent, Reached(frame.url, frame.work), Some(source));
        taken.at = frame.at;
        let Launched::InPlace(carrier) = &mut self.host else {
            unreachable!("only a kept carrier can offer an edit")
        };
        let reloaded = carrier.decide_edit(true).map_err(|error| {
            OfferError::Refused(Refused::new(
                Code::Busy,
                format!("The edit was saved. Reload its publication: {error}"),
            ))
        })?;
        if let Some(at) = reloaded {
            self.at = at;
            taken.edit_reloaded(at);
        }
        Ok(())
    }

    fn observe(host: &mut dyn Host) -> Result<(Revisions, Reached), String> {
        let url = host.send(Record::Url);
        let Ok(Answered::Url(url)) = url.result else {
            return Err(format!("Read the edit URL: {:?}", url.result));
        };
        let requests = host.send(Record::Requests);
        let at = requests.at;
        let Ok(Answered::Requests(work)) = requests.result else {
            return Err(format!(
                "Read the edit's outstanding work: {:?}",
                requests.result
            ));
        };
        Ok((at, Reached(url, work)))
    }
}

pub(crate) enum Hold {
    Met(String),
    Pending(String),
    Refused(Refused),
}

/// The hosts a session holds, under its directory.
pub(crate) struct Running {
    hosts: Arc<Hosts>,
    dir: PathBuf,
    /// The app's Contract, beside the design file token edits write; `None` for a session
    /// outside an app's `.exact` directory.
    app: Option<PathBuf>,
    held: BTreeMap<String, Held>,
    /// Records sent to any host, so that a wait on one is checked after each.
    pub sent: u64,
    owner: Option<mpsc::Sender<crate::Msg>>,
    edit_serial: Arc<AtomicU64>,
}

pub(crate) fn check_name(name: &str, remedy: &str) -> Result<(), Refused> {
    let mut parts = Path::new(name).components();
    match (parts.next(), parts.next()) {
        (Some(std::path::Component::Normal(_)), None) => Ok(()),
        _ => Err(Refused::new(
            Code::NoHost,
            format!("a host name must be one directory component; {remedy}"),
        )),
    }
}

fn host_said(answer: Answer) -> Result<Said, Refused> {
    serde_json::to_value(answer)
        .map(Said::Host)
        .map_err(|e| Refused::new(Code::Malformed, e.to_string()))
}

impl Drop for Running {
    fn drop(&mut self) {
        self.close();
    }
}

#[cfg(test)]
#[path = "hosts_tests.rs"]
mod tests;
