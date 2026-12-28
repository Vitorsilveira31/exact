//! The hosts of a session by name: launch, records, waits, reopening and closing.
use super::*;

impl Running {
    /// A target names an existing host's publication; a read never launches a host.
    pub fn why_build(&mut self, subject: &str) -> Result<api::Why, String> {
        let name = subject
            .strip_suffix("/publication")
            .ok_or("name a target as <host>/publication")?;
        let held = self.held.get_mut(name).ok_or_else(|| {
            format!("no recorded target `{subject}`; open `{name}` before asking why")
        })?;
        held.available().map_err(|refusal| refusal.message)?;
        match held.send(Record::Build).result {
            Ok(Answered::Build(record)) if record.target == subject => Ok(api::Why::Build(record)),
            Ok(Answered::Build(_)) => {
                Err("the host answered for another target; reopen this host".into())
            }
            Ok(_) => Err("the host did not return its build record; reopen this host".into()),
            Err(d) => Err(d.message),
        }
    }
    pub fn new(
        hosts: Hosts,
        dir: &Path,
        app: Option<&Path>,
        owner: Option<mpsc::Sender<crate::Msg>>,
    ) -> Running {
        let (dir, held, sent) = (dir.to_path_buf(), BTreeMap::new(), 0);
        let app = app.map(|app| app.join("app.contract"));
        Running {
            hosts: Arc::new(hosts),
            dir,
            app,
            held,
            sent,
            owner,
            edit_serial: Arc::new(AtomicU64::new(0)),
        }
    }

    pub fn owner(&self) -> mpsc::Sender<crate::Msg> {
        self.owner.as_ref().expect("resident session owner").clone()
    }

    /// Handle a carrier notice. A live host journals no answer, so its waits are due at once.
    pub fn hear(&mut self, name: &str, key: &Arc<()>, waiting: &mut [Waiting]) {
        let Some(held) = self.held.get_mut(name) else {
            return;
        };
        if held.unrestored.is_some() {
            return;
        }
        let wake = held.replay.as_ref().and_then(|scope| scope.wake.as_ref());
        if !wake.is_some_and(|tag| Arc::ptr_eq(tag, key)) {
            return;
        }
        let carrier = held.host.calls().expect("scoped replay host");
        let woke = carrier.wake();
        let progress = held.note_answers();
        if matches!(progress, Ok(true)) {
            self.sent += 1;
        }
        if let Err(error) = woke.and(progress.map(drop)) {
            eprintln!(
                "{name} carrier notice refused: {error}. Inspect the host or reopen its checkpoint."
            );
        }
        if held.live.is_some() {
            recheck(waiting, name);
        }
    }

    /// The host held by `name`, launched now if it is not yet running.
    pub fn get(&mut self, name: &str) -> Result<&mut Held, Refused> {
        let held = self.carrier(name)?;
        held.ready()?;
        held.available()?;
        Ok(held)
    }

    fn carrier(&mut self, name: &str) -> Result<&mut Held, Refused> {
        check_name(name, "use a name such as web#detail")?;
        if !self.held.contains_key(name) {
            let failed = |e| Refused::new(Code::NoHost, format!("`{name}` did not launch: {e}"));
            let carrier = name.split('#').next().unwrap_or(name);
            if !self.hosts.carries(carrier) {
                return Err(failed(format!(
                    "the session holds no `{name}`; register its carrier"
                )));
            }
            let app = self
                .app
                .as_deref()
                .and_then(Path::parent)
                .unwrap_or(Path::new("."));
            let mut host = self
                .hosts
                .launch_resident(carrier, app, &self.dir.join(name))
                .map_err(failed)?;
            let (at, journal, released, reads) = (Revisions::default(), vec![], vec![], vec![]);
            let replay = host.calls().map(|replay| {
                Box::new(ReplayScope {
                    points: vec![(replay.replay_point(), 0)],
                    wake: None,
                    releases: BTreeMap::new(),
                    #[cfg(test)]
                    release_probe: ReleaseProbe::default(),
                })
            });
            let initial = if replay.is_some() {
                RandomState::new().hash_one(name)
            } else {
                crate::digest(0, name.as_bytes())
            };
            let points = vec![(initial, PointReached::Observed(Reached::default()))];
            let launch = ReplayLaunch {
                hosts: self.hosts.clone(),
                carrier: carrier.into(),
                app: app.to_owned(),
                scratch: self.dir.clone(),
            };
            let mut held = Held {
                host,
                live: None,
                launch,
                replay_dir: None,
                at,
                journal,
                first_secure_type: None,
                points,
                replay,
                released,
                aliases: RestoredReleases::default(),
                reads,
                selection: vec![],
                edit_serial: Arc::clone(&self.edit_serial),
                edits: vec![],
                unrestored: None,
            };
            held.points[0].1 = held.reached().map_err(failed)?.into();
            if let Some(scope) = &mut held.replay {
                scope.points[0].1 = held.released.len();
            }
            held.attach_wake(name, self.owner.as_ref());
            self.held.insert(name.into(), held);
        }
        Ok(self.held.get_mut(name).expect("launched"))
    }

    /// The named host's checkpoint; empty when it is not running.
    pub fn checkpoint(&self, name: &str) -> String {
        (self.held.get(name)).map_or(String::new(), |h| h.checkpoint(h.journal.len()))
    }

    pub fn selection(&mut self, name: &str, query: Query) -> Result<Said, Refused> {
        let Some(held) = self.held.get_mut(name) else {
            if query == Query::Current {
                return Ok(Said::Selection(Ok(Selection::unselected())));
            }
            return Err(Refused::new(
                Code::Busy,
                format!("open `{name}` before selecting a node"),
            ));
        };
        held.available()?;
        let current = held.selection.last().and_then(|(_, mount)| mount.as_ref());
        let mut identity = None;
        let result = match query.candidate(current) {
            Some(candidate) => {
                let record = Record::SelectNode(candidate);
                let answer = if let Launched::InPlace(carrier) = &mut held.host {
                    carrier.send(record)
                } else {
                    held.send(record)
                };
                match answer.result {
                    Ok(Answered::SelectionRead(mut found)) => {
                        if let Ok(found) = &mut found {
                            identity = found.identity.take();
                        }
                        Selection::from_read(found, answer.at.presented)
                    }
                    Ok(Answered::SelectionStale(stale)) => Ok(Selection::Stale(stale)),
                    Ok(other) => Err(format!("selection received {other:?}; reopen the host")),
                    Err(error) if error.id == ids::CLI_HOST_UNSUPPORTED.name => {
                        return host_said(Answer {
                            at: answer.at,
                            result: Err(error),
                        });
                    }
                    Err(error) => Err(error.message),
                }
            }
            None => Ok(Selection::unselected()),
        };
        if matches!(
            (&query, &result),
            (Query::Select(_), Ok(Selection::Mounted(_)))
        ) && identity.is_none()
        {
            return Ok(Said::Selection(Err(
                "the host supplied no authored identity; reopen the host and select again".into(),
            )));
        }
        if result.is_ok() {
            let current = held.selection.last().and_then(|(_, mount)| mount.as_ref());
            if let Some(change) = query.change(identity, current) {
                let reached = if let Launched::InPlace(carrier) = &mut held.host {
                    match carrier.position(matches!(query, Query::Select(_))) {
                        Ok(frame) => {
                            held.at = frame.at;
                            held.remember(&frame.work);
                            PointReached::Observed(Reached(frame.url, frame.work))
                        }
                        Err(error) => return Ok(Said::Selection(Err(error))),
                    }
                } else {
                    PointReached::Prior(held.reached_at(held.journal.len()))
                };
                held.publish(Sent::Selection(change.clone()), reached);
                held.selection.push((held.journal.len(), change));
            }
        }
        Ok(Said::Selection(result))
    }

    pub fn checked_edit(
        &mut self,
        name: &str,
        edit: crate::paint_requests::Edit,
        permit: &crate::paint_requests::Permit,
    ) -> Result<Said, Refused> {
        use crate::paint_requests::Edit;
        if let Some(held) = self.held.get(name) {
            held.available()?;
        }
        if permit.superseded() {
            let at = self
                .held
                .get(name)
                .map_or_else(Revisions::default, |host| host.at);
            let verb = match edit {
                Edit::Style(..) => "set-style",
                Edit::Token(_) => "set-token",
            };
            return host_said(exact_session_host::superseded_edit(at, verb));
        }
        match edit {
            Edit::Style(test_id, property, value) => {
                self.edit_style(name, test_id, property, value, None, Some(permit))
            }
            Edit::Token(record) => self.edit_token(name, record, Some(permit)),
        }
    }

    pub fn edit_token(
        &mut self,
        name: &str,
        record: Record,
        permit: Option<&crate::paint_requests::Permit>,
    ) -> Result<Said, Refused> {
        let app = self.app.clone();
        self.sent += 1;
        self.get(name)?.edit(app, record, permit)
    }

    /// One record for the named host, as a client wrote it.
    pub fn record(&mut self, name: &str, record: serde_json::Value) -> Result<Said, Refused> {
        let malformed = |e: String| Refused::new(Code::Malformed, e);
        let record = serde_json::from_value(record).map_err(|e| malformed(e.to_string()))?;
        if record == Record::Close {
            let unheld = Refused::new(Code::NoHost, format!("the session holds no `{name}`"));
            if !self.hosts.carries(name.split('#').next().unwrap_or(name)) {
                return Err(unheld);
            }
            self.sent += 1;
            return Ok(Said::Closed(self.end(name).into_iter().collect()));
        }
        if let Record::SetToken { .. } = record {
            return self.edit_token(name, record, None);
        }
        if let Record::SetStyle { .. } = record {
            let app = self.app.clone();
            self.sent += 1;
            return self
                .get(name)?
                .styled(app.as_deref(), record, None, None, None);
        }
        host_said(self.drive(name, record)?)
    }

    pub(crate) fn drive(&mut self, name: &str, record: Record) -> Result<Answer, Refused> {
        if matches!(record, Record::OpenLive(_)) || record.needs_live_host() || self.live(name) {
            return self.drive_live(name, record);
        }
        let held = self.get(name)?;
        let mut read = None;
        let answer = match record {
            Record::Relaunch | Record::Close => Err("the session relaunches hosts".into()),
            Record::Open(_)
            | Record::Press(_)
            | Record::Action { .. }
            | Record::Enter(_)
            | Record::Type { .. }
            | Record::Back
            | Record::Scroll { .. }
            | Record::Clock { .. } => held.event(Sent::Record(record)),
            Record::Reply { capability, reply } => match held.release_position(&capability) {
                Some(n) => held.reply(n, reply),
                None => Ok(held.send(Record::Reply { capability, reply })),
            },
            Record::Texts(id) => {
                let answer = held.send(Record::Texts(id.clone()));
                read = Some(id);
                Ok(answer)
            }
            record => Ok(held.send(record)),
        };
        let progress = held.note_answers();
        let answer = answer.and_then(|answer| {
            progress?;
            if let (Some(id), Ok(Answered::Texts(texts))) = (read, &answer.result) {
                held.reads.push((held.journal.len(), id, texts.clone()));
            }
            Ok(answer)
        });
        self.sent += 1;
        answer.map_err(|message| Refused::new(Code::Malformed, message))
    }

    /// Relaunch the named host and replay its journal to checkpoint `id`; refused when the
    /// replay does not reach the URL, requests and texts read there.
    pub fn reopen(&mut self, name: &str, id: &str) -> Result<Said, Refused> {
        let message = format!("no checkpoint {id} on `{name}`'s journal");
        if !self.held.contains_key(name) {
            let carrier = name.split('#').next().unwrap_or(name);
            if !self.hosts.carries(carrier) {
                return Err(Refused::new(
                    Code::NoHost,
                    format!("the session holds no `{name}`; register its carrier"),
                ));
            }
            return Err(Refused::new(Code::UnknownCheckpoint, message));
        }
        let held = self.held.get_mut(name).expect("held");
        let not = |message: String| Refused::new(Code::NotReproduced, message);
        held.require_replay("reopen", Code::NotReproduced)?;
        let known = |held: &Held| {
            (api::parse_checkpoint(id).map(|c| c.0 as usize))
                .filter(|&n| n <= held.journal.len() && held.checkpoint(n) == id)
        };
        // A checkpoint that cannot be replayed is refused before the carrier is
        // asked to be ready; a carrier that is not ready is busy before an
        // unknown checkpoint is named.
        if let Some(Err(message)) = known(held).map(|n| held.ensure_replayable(n)) {
            self.sent += 1;
            return Err(not(message));
        }
        held.ready()?;
        let n = known(held).ok_or(Refused::new(Code::UnknownCheckpoint, message))?;
        self.sent += 1;
        held.ensure_replayable(n).map_err(not)?;
        let reached_at = held.reached_at(n);
        if let Some(scope) = &mut held.replay {
            let replay = held.host.calls().expect("scoped replay host");
            let points = &mut scope.points;
            let PointReached::Observed(wanted) = &held.points[reached_at].1 else {
                unreachable!("a checkpoint observation");
            };
            let first = held.reads.partition_point(|r| r.0 < n);
            let end = held.reads.partition_point(|r| r.0 <= n);
            let check = ReplayCheck {
                reached: &|url, work| {
                    if wanted.matches(&url, work) {
                        Ok(())
                    } else {
                        let reached = Reached(url, work.to_vec());
                        Err(format!(
                            "the replay reaches {reached:?}, expected {wanted:?}"
                        ))
                    }
                },
                texts: &held.reads[first..end],
            };
            let (point, released) = points[n];
            let Reopened { at, url, work } = replay.reopen(point, check).map_err(not)?;
            points.truncate(n + 1);
            shrink!(*points);
            held.at = at;
            for capability in held.released.drain(released..) {
                scope.releases.remove(&release_key(&capability));
            }
            held.rewind_to(n);
            held.remember(&work);
            return Ok(Said::ReopenedHost {
                url,
                text_verified: first != end,
            });
        }
        if matches!(held.host, Launched::InPlace(_)) {
            return held
                .reopen_in_place(n, self.app.as_deref().and_then(Path::parent))
                .map(Said::Url)
                .map_err(not);
        }
        held.reopen_by_records(n).map(Said::Url).map_err(not)
    }

    /// Refuse unsupported observations before starting a wait; freeze its default revision.
    /// On live time a reading made here is the wait's first, met or not: the app can change
    /// before another one.
    pub fn admit_wait(
        &mut self,
        name: &str,
        until: &mut Until,
    ) -> Result<Option<Result<String, String>>, Refused> {
        if matches!(until, Until::TestData | Until::TestState { .. }) {
            return Err(Refused::new(
                Code::Malformed,
                "authored waits require a hostless test",
            ));
        }
        let held = self.get(name)?;
        let live = held.live.is_some();
        let mut first = None;
        let admitted = (|| {
            match until {
                Until::Presented(wanted) if wanted.is_none() => {
                    let answer = held.send(Record::Revisions);
                    match answer.result {
                        Ok(Answered::Revisions) => {
                            *wanted = Some(answer.at.applied);
                            first = Some(presented_on(answer.at, answer.at.applied));
                        }
                        other => {
                            return Err(Refused::new(
                                Code::Busy,
                                format!("presented wait on `{name}`: {other:?}"),
                            ));
                        }
                    }
                }
                Until::State { read, .. } => {
                    let answer = match held.send(Record::State(read.clone())).result {
                        Ok(Answered::State(values)) => values,
                        other => Err(format!(
                            "{other:?}; install a host that answers state reads"
                        )),
                    };
                    let values = crate::condition::values(until, answer).map_err(|e| {
                        Refused::new(Code::Busy, format!("state wait on `{name}`: {e}"))
                    })?;
                    if let Until::State { expression, .. } = &*until {
                        first = Some(crate::condition::observation(expression, values));
                    }
                }
                _ => {}
            }
            Ok(())
        })();
        let progress = held
            .note_answers()
            .map_err(|message| Refused::new(Code::Busy, message));
        if progress? {
            self.sent += 1;
        }
        admitted.map(|()| first.filter(|_| live))
    }

    /// Whether a wait's condition holds on the named host: what satisfied it, the last
    /// value seen, or a refusal when the host is no longer held. Never launches an absent host.
    /// An app on live time changes while it is read, so there a reading must end `by` the bound.
    pub fn holds(&mut self, name: &str, until: &Until, by: Option<Instant>) -> Hold {
        let Some(held) = self.held.get_mut(name) else {
            return Hold::Refused(Refused::new(
                Code::NoHost,
                format!("`{name}` closed while waiting"),
            ));
        };
        let result = Self::observe_condition(held, until);
        let late = held.live.is_some() && by.is_some_and(|by| Instant::now() > by);
        match held.note_answers() {
            Ok(true) => self.sent += 1,
            Ok(false) => {}
            Err(message) => return Hold::Pending(message),
        }
        match result {
            Ok(seen) if late => Hold::Pending(format!("{seen}, read after the bound")),
            Ok(seen) => Hold::Met(seen),
            Err(last) => Hold::Pending(last),
        }
    }

    fn observe_condition(held: &mut Held, until: &Until) -> Result<String, String> {
        let (record, wanted) = match until {
            Until::TestData | Until::TestState { .. } => {
                return Err("authored waits require a hostless test".into())
            }
            Until::State { read, .. } => {
                let answer = match held.send(Record::State(read.clone())).result {
                    Ok(Answered::State(values)) => values,
                    other => Err(format!("{other:?}")),
                };
                return crate::condition::evaluate(until, answer);
            }
            Until::Presented(wanted) => {
                let answer = held.send(Record::Revisions);
                answer.result.map_err(|refused| refused.message)?;
                let at = answer.at;
                return presented_on(at, wanted.unwrap_or(at.applied));
            }
            Until::Settled(ticket) => (Record::Requests, *ticket),
            Until::Shows { test_id, .. } => (Record::Texts(test_id.clone()), 0),
        };
        match (held.send(record).result, until) {
            (Ok(Answered::Requests(work)), _) => {
                let released = held.released.iter().any(|c| c.ticket == wanted);
                match (work.iter().any(|w| w.capability.ticket == wanted), released) {
                    (false, true) => Ok(format!("request {wanted} settled")),
                    (true, _) => Err(format!("request {wanted} outstanding")),
                    (false, false) => Err(format!("no request {wanted} was released")),
                }
            }
            (Ok(Answered::Texts(texts)), Until::Shows { test_id, text }) => match texts {
                texts if texts.contains(text) => Ok(format!("{texts:?}")),
                texts if texts.is_empty() => Err(format!("no node has test id {test_id}")),
                texts => Err(format!("{texts:?}")),
            },
            (other, _) => Err(format!("{other:?}")),
        }
    }

    /// Close the named host, if it runs, and forget it: its name and its answer, as JSON.
    fn end(&mut self, name: &str) -> Option<(String, serde_json::Value)> {
        let answer = self.end_host(name)?;
        let answer = serde_json::to_value(answer).unwrap_or_else(|e| e.to_string().into());
        Some((name.into(), answer))
    }

    pub(crate) fn end_host(&mut self, name: &str) -> Option<Answer> {
        let mut held = self.held.remove(name)?;
        held.detach_wake();
        let mut answer = held.host.send(Record::Close);
        let dir = self.dir.join(name);
        let closed = matches!(answer.result, Ok(Answered::Closed));
        if let (true, Err(e)) = (closed && dir.exists(), std::fs::remove_dir_all(&dir)) {
            let (shown, path) = (dir.display(), dir.to_string_lossy().into_owned());
            let message = format!("`{name}` closed, and its directory {shown} stays: {e}");
            let rm = ["rm", "-r", &path];
            let fix = Fix::command("Remove it", Applicability::PossiblyWrong, rm);
            let d = Diagnostic::new(ids::CLI_INTERNAL, message).fix(fix);
            answer.result = Err(Box::new(d.host_fact(name, "its close left its directory")));
        }
        Some(answer)
    }

    /// Close every host the session holds, in name order: each one's answer.
    pub fn close(&mut self) -> Vec<(String, serde_json::Value)> {
        let names: Vec<String> = self.held.keys().cloned().collect();
        names.iter().filter_map(|name| self.end(name)).collect()
    }
}

impl Running {
    /// Move one host to its open worker; the session retains every other host.
    pub(crate) fn detach(&mut self, name: &str) -> (Self, PathBuf) {
        let mut task = Self::new(
            (*self.hosts).clone(),
            &self.dir,
            self.app.as_deref().and_then(Path::parent),
            None,
        );
        task.edit_serial = Arc::clone(&self.edit_serial);
        if let Some(mut held) = self.held.remove(name) {
            held.detach_wake();
            task.held.insert(name.into(), held);
        }
        (task, self.dir.join(name))
    }
    /// The session's directory, which each host's and each verify's own is under.
    pub(crate) fn dir(&self) -> &Path {
        &self.dir
    }
    pub(crate) fn adopt(&mut self, mut task: Self) {
        if let Some(owner) = &self.owner {
            for (name, held) in &mut task.held {
                held.attach_wake(name, Some(owner));
            }
        }
        for (name, held) in std::mem::take(&mut task.held) {
            if let Some(mut displaced) = self.held.insert(name, held) {
                displaced.detach_wake();
                let _ = displaced.host.send(Record::Close);
            }
        }
        self.sent += task.sent.max(1);
    }
}
