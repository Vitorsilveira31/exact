//! Test deliveries to every resource that reads a module call.
use super::*;
use exact_core_plan::WorkFailure;
use exact_engine_api::Ticket;
use exact_plan::{ActionsId, Value};

/// What a stream event wrote, and the callback that it refused.
type Streamed = Result<(Vec<SlotsId>, Option<ActionError>), ActionError>;

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    pub(crate) fn sample_readers(&mut self, cap: &Capability, value: &Value) -> Streamed {
        let shared = self.calls.streams.answered_by(cap);
        let readers = self.readers(shared, cap);
        let sampled = self.sample(&readers, value, false);
        if let Some(at) = shared.filter(|_| sampled.is_ok()) {
            let stream = &mut self.calls.streams.shared[at];
            stream.latest = Some(value.clone());
            stream.joined.clear();
        }
        sampled
    }

    /// `None` when no reader waits for a value.
    pub(crate) fn sample_joined(&mut self, cap: &Capability) -> Option<Streamed> {
        let at = self.calls.streams.answered_by(cap)?;
        let stream = &mut self.calls.streams.shared[at];
        let (joined, value) = (core::mem::take(&mut stream.joined), stream.latest.clone()?);
        (!joined.is_empty()).then(|| self.sample(&joined, &value, true))
    }

    pub(crate) fn end_readers(
        &mut self,
        cap: &Capability,
        failure: Option<WorkFailure>,
        action: Option<ActionsId>,
    ) -> Streamed {
        let shared = self.calls.streams.answered_by(cap);
        let readers = self.readers(shared, cap);
        if let Some(at) = shared {
            self.calls.streams.shared.remove(at);
        }
        self.end(&readers, failure, action)
    }

    fn readers(&self, shared: Option<usize>, cap: &Capability) -> Vec<Capability> {
        let readers = shared.map(|at| &self.calls.streams.shared[at].readers);
        readers.map_or_else(
            || vec![cap.clone()],
            |readers| readers.iter().map(|(_, reader)| reader.clone()).collect(),
        )
    }

    /// A reader that cannot take the value fails alone. When none can, the call fails, unless
    /// these readers have only `joined` it.
    fn sample(&mut self, readers: &[Capability], value: &Value, joined: bool) -> Streamed {
        let mut changed = Vec::new();
        let (verdict, mut refused) = self.take_sample(readers, value, None, &mut changed);
        if verdict != Verdict::Accepted && !joined {
            return Err(refused
                .pop()
                .map_or(ActionError::MissingRouter, |(_, error)| error));
        }
        for (reader, _) in refused {
            let failure = WorkFailure::new("error", "the value was refused", "");
            let reader = core::slice::from_ref(reader);
            changed.extend(self.end(reader, Some(failure), None)?.0);
        }
        Ok((changed, None))
    }

    fn end(
        &mut self,
        readers: &[Capability],
        failure: Option<WorkFailure>,
        action: Option<ActionsId>,
    ) -> Streamed {
        let (mut changed, mut refused) = (Vec::new(), None);
        for reader in readers {
            // The turn of one reader can close the next.
            if self.admit(reader, None).is_ok() {
                let session = self.session.as_mut().expect("admitted stream");
                let (writes, error) = session.end_stream(reader.record, failure.clone(), action)?;
                changed.extend(writes);
                refused = refused.or(error);
            }
        }
        Ok((changed, refused))
    }

    /// The names of the resources that read the call `ticket`, if resources can share it.
    pub fn stream_readers(&self, ticket: Ticket) -> Vec<&str> {
        let mut shared = self.calls.streams.shared.iter();
        let readers = shared
            .find(|stream| stream.call.ticket() == ticket)
            .map_or(&[][..], |stream| &stream.readers);
        let live = readers.iter().filter(|(_, r)| self.admit(r, None).is_ok());
        live.map(|(index, _)| self.plan.str(self.plan.resources[*index].name))
            .collect()
    }

    /// A call whose latest value waits for `StreamTurn::Join`.
    pub fn joined_stream(&self) -> Option<Ticket> {
        let mut shared = self.calls.streams.shared.iter();
        let stream = shared.find(|stream| {
            let mut joined = stream.joined.iter();
            joined.any(|reader| self.admit(reader, None).is_ok())
        });
        Some(stream?.call.ticket())
    }
}
