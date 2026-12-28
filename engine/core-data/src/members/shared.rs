//! Two resources that call the same function with the same arguments ask the same question. The
//! second starts from the answer that the first one holds, and asks again as usual.
use super::*;

/// The answer of another resource, and the ticket of the request that brought it.
pub struct Taken {
    pub value: Value,
    pub(crate) by: u64,
}

impl Asked {
    /// The value answers `args`. A `with` value can name an account, so all of them count.
    fn answers(&self, args: &[Value], since: u64) -> bool {
        !self.closed && self.by >= since && self.answered.as_deref() == Some(args)
    }

    pub(crate) fn take(&mut self, by: u64) {
        self.answered = self.asked.clone();
        self.by = by;
    }
}

impl ResourceRows<'_> {
    /// Give a changed question the answer that another resource held before this turn.
    /// `value` reads a resource of one request, unless its last request failed.
    pub fn take_answers(
        &self,
        plan: &Plan,
        index: usize,
        question: &mut Question,
        value: &dyn Fn(usize) -> Option<Value>,
    ) {
        let row = &self.rows[index];
        if row
            .fetch
            .as_ref()
            .is_some_and(|(f, _)| plan.answers_picture(f))
        {
            return;
        }
        let find = |args: &[Value]| {
            plan.answer_peers(index).find_map(|peer| {
                let row = &self.rows[peer];
                if row.sample != SampleKind::None {
                    return None;
                }
                let Some(family) = row.family() else {
                    let held = &row.held;
                    let value = held.answers(args, self.since).then(|| value(peer))??;
                    return Some(Taken { value, by: held.by });
                };
                let mut members = family.live.by_id.iter().flatten();
                members
                    .find(|m| m.failure.is_none() && m.asked.answers(args, self.since))
                    .map(|m| Taken {
                        value: m.value.clone(),
                        by: m.asked.by,
                    })
            })
        };
        match question {
            Question::Ask { args, taken, .. } if !row.held.is_current(args, row.context) => {
                *taken = find(args);
            }
            Question::Family(change) => {
                let Some(edit) = change.payload.downcast_mut::<Edit>() else {
                    return;
                };
                for (id, _) in &edit.issue {
                    let member = edit.live.by_id[*id].as_mut().expect("asked member");
                    if member.asked.is_current_asked(row.context) {
                        continue;
                    }
                    let Some(taken) = member.asked.asked.as_deref().and_then(find) else {
                        continue;
                    };
                    let member = Rc::make_mut(member);
                    member.value = taken.value;
                    member.asked.take(taken.by);
                    edit.live.stale -= 1;
                    edit.live.aggregate.take();
                    change.changed = true;
                }
                change.current = edit.live.stale == 0;
            }
            _ => {}
        }
    }
}
