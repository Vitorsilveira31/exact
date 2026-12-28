//! `commitTextRange` on its way to the field's editor and back (LLP 1258.001 D3.2).
use super::*;

#[cfg(exact_native)]
const STATUSES: [&str; 6] = [
    "applied",
    "current",
    "stale",
    "composing",
    "readonly",
    "invalid",
];

/// A replacement that the host carries out only while the editor still holds the range's text.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct RangeCommit {
    pub ticket: u64,
    /// The node, its mounted editor and the count of edits, as the host named them.
    pub text: [u32; 3],
    pub offsets: [u32; 2],
    /// `None` only checks the range.
    pub replacement: Option<String>,
}

impl RangeCommit {
    /// An app cannot build a `TextRange`, so the host wrote every word of this one.
    fn new(ticket: u64, args: &[u8]) -> Option<Self> {
        let Ok(Value::List(args)) = Value::from_bytes(args) else {
            return None;
        };
        let [Value::Record(range), Value::Option(replacement), bounds @ ..] = args.as_slice()
        else {
            return None;
        };
        let [start, end, text] = range.as_slice() else {
            return None;
        };
        let saved = [start.as_number()? as u32, end.as_number()? as u32];
        let offsets = match bounds {
            [] => saved,
            [Value::Number(a), Value::Number(b)] => {
                let (start, end) = (*a as u32, *b as u32);
                if start as f64 == *a && end as f64 == *b && start <= saved[0] && end >= saved[1] {
                    [start, end]
                } else {
                    // A reversed range lets the editor check the text name before reporting invalid.
                    [1, 0]
                }
            }
            _ => return None,
        };
        // A press without an editor gives a range without a text, which every editor refuses.
        let mut words = text.as_str()?.split('.').map(|word| word.parse().ok());
        let mut word = || words.next().flatten().unwrap_or(0);
        Some(Self {
            ticket,
            text: [word(), word(), word()],
            offsets,
            replacement: (replacement.as_ref()).and_then(|text| text.as_str().map(Into::into)),
        })
    }
}

/// The `TextRange` an action receives.
#[cfg(exact_native)]
pub(super) fn range(offsets: [u32; 2], text: &str) -> Value {
    let [start, end] = offsets.map(|offset| Value::Number(offset.into()));
    Value::record(vec![start, end, Value::str(text)])
}

/// The host's `start end #text`.
#[cfg(exact_native)]
pub(super) fn parse(words: &str) -> Option<Value> {
    let mut words = words.split(' ');
    let mut offset = || words.next()?.parse().ok();
    let offsets = [offset()?, offset()?];
    Some(range(offsets, words.next()?.strip_prefix('#')?))
}

/// The host's `status` or `status start end #text` as a `RangeResult`.
#[cfg(exact_native)]
fn result(answer: &str) -> Option<Value> {
    let (status, range) = match answer.split_once(' ') {
        Some((status, range)) => (status, Value::some(parse(range)?)),
        None => (answer, Value::NONE),
    };
    STATUSES
        .contains(&status)
        .then(|| Value::record(vec![Value::str(status), range]))
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// Turn the commits into host commands before a carrier takes the other sends. A test of the
    /// app answers them itself.
    pub(super) fn collect_range_commits(&mut self) {
        if !DATA || self.authored_test() {
            return;
        }
        let Some(session) = &mut self.session else {
            return;
        };
        for issued in session.take_calls_to(exact_plan::COMMIT_TEXT_RANGE) {
            let capability = self.capability(issued.capability);
            if let Some(commit) = RangeCommit::new(capability.ticket(), &issued.call.args) {
                self.window
                    .command_calls
                    .push((exact_plan::COMMIT_TEXT_RANGE, capability));
                let command = HostCommand::CommitRange(Box::new(commit));
                self.window.pending_host_commands.push(command);
            }
        }
    }

    /// Settle the mutation whose commit the host has answered.
    #[cfg(exact_native)]
    pub(super) fn finish_range_commit(
        &mut self,
        ticket: u64,
        answer: &str,
        writes: &mut Vec<Write>,
    ) -> Verdict {
        let Some(result) = result(answer) else {
            return Verdict::AppRefused;
        };
        self.finish_command_call(
            exact_plan::COMMIT_TEXT_RANGE,
            ticket,
            Ok(result.to_bytes()),
            writes,
        )
    }
}

#[cfg(all(test, exact_native, any(exact_host_appkit, target_os = "ios")))]
#[path = "range_commits_tests.rs"]
mod tests;
