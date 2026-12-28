//! Declared streams beside a sign-in on Android (LLP 1016.000 D12).
use super::Manifest;
use exact_plan::{bytecode, bytecode::Instruction, Code, Opcode, Plan, ResourcesId, StrId};

/// Why the host cannot open a declared stream.
pub struct StreamRefusal {
    /// The diagnostic to show beside the resource or declaration.
    pub message: String,
    /// The stream at fault. None when the whole declaration is.
    pub resource: Option<ResourcesId>,
}

impl From<String> for StreamRefusal {
    fn from(message: String) -> Self {
        Self {
            message,
            resource: None,
        }
    }
}

impl From<StreamRefusal> for String {
    fn from(refusal: StreamRefusal) -> Self {
        refusal.message
    }
}

impl Manifest {
    /// [`Self::native_streams`] for an Android app, which can also have a sign-in. Its host keeps
    /// only the subject of the account, so each stream names the subject in its request and
    /// waits for a sign-in. A new account then replaces the connection (D7).
    pub fn android_streams(&self, plan: &Plan, standalone: bool) -> Result<String, StreamRefusal> {
        let streams = self.json["event_streams"].is_object();
        if streams && (!standalone || self.draws_in_rust()) {
            return Err(super::streams::NO_STREAMS.to_owned().into());
        }
        let rows = self.stream_rows(plan, false)?;
        if self.json.get("auth").is_none() {
            return Ok(rows);
        }
        for name in rows.lines().filter_map(|row| row.split(' ').next()) {
            let named = |row: &&exact_plan::ResourcesRow| plan.str(row.name) == name;
            let index = (plan.resources.iter().position(|row| named(&row)))
                .ok_or_else(|| "A stream has no resource".to_owned())?;
            let row = &plan.resources[index];
            // A new `with` value keeps the last event, so it cannot tell accounts apart.
            let request = row.args.len as usize - row.context as usize;
            let subjects: Vec<_> = (row.args.iter().take(request))
                .filter_map(|arg| {
                    let ops = ops(plan, plan.arg(arg).expr);
                    reads(plan, &ops, "subject").filter(|_| ends(&ops[2..]))
                })
                .collect();
            let states: Vec<_> = (row.gate.iter())
                .filter_map(|gate| signed_in(plan, plan.arg(gate).expr))
                .collect();
            // A gated account can keep the subject of the last one, and two can answer apart.
            let one = |at: &usize| states.contains(at) && plan.resources[*at].gate.len == 0;
            if subjects.iter().any(one) {
                continue;
            }
            let message = if subjects.is_empty() || states.is_empty() {
                format!("With `auth`, bind the stream `{name}` to the signed-in account on Android. Read `resource account = exactAccount()`, pass `account.subject` to the source of `{name}` and start its gate with `when account.state == \"signed-in\"`.")
            } else {
                format!("On Android, read the subject and the state for the stream `{name}` from one `exactAccount()` without `when`. A second one, or one with a gate, can still show the last account.")
            };
            return Err(StreamRefusal {
                message,
                resource: Some(ResourcesId(index as u32)),
            });
        }
        Ok(rows)
    }
}

fn ops(plan: &Plan, code: Code) -> Vec<Instruction> {
    bytecode::instructions(&plan.code_at(code))
        .map_while(Result::ok)
        .collect()
}

fn ends(ops: &[Instruction]) -> bool {
    matches!(ops, [end] if end.op == Opcode::Return)
}

/// The `exactAccount()` whose `field` `ops` starts by reading.
fn reads(plan: &Plan, ops: &[Instruction], field: &str) -> Option<usize> {
    let [account, read, ..] = ops else {
        return None;
    };
    if account.op != Opcode::LoadResource || read.op != Opcode::Field {
        return None;
    }
    let index = account.args[0] as usize;
    let row = &plan.resources[index];
    let fields = plan.type_(row.ty).fields;
    let name = fields.iter().nth(read.args[0] as usize);
    let found = plan.str(row.source) == "exactAccount"
        && name.is_some_and(|id| plan.str(plan.field(id).name) == field);
    found.then_some(index)
}

/// The `exactAccount()` that must be signed in for `code` to be true: it starts with that
/// comparison, or with a derive of it, and only `&&` follows.
fn signed_in(plan: &Plan, code: Code) -> Option<usize> {
    let ops = ops(plan, code);
    let (account, mut rest) = match &ops[..] {
        [_, _, state, same, rest @ ..]
            if state.op == Opcode::Str
                && plan.str(StrId(state.args[0] as u32)) == "signed-in"
                && same.op == Opcode::Eq =>
        {
            (reads(plan, &ops, "state")?, rest)
        }
        // A derive reads only what is above it, so this ends.
        [derive, rest @ ..] if derive.op == Opcode::LoadDerive => {
            let body = plan.derives[derive.args[0] as usize].body;
            (signed_in(plan, body)?, rest)
        }
        _ => return None,
    };
    // Follow what a false comparison does. A false side of `&&` jumps to where it is loaded again.
    while let [bind, load, jump, after @ ..] = rest {
        if [bind.op, load.op, jump.op]
            != [Opcode::BindLocal, Opcode::LoadLocal, Opcode::JumpIfFalse]
        {
            return None;
        }
        let target = after.iter().position(|op| op.pc as u64 == jump.args[0]);
        rest = match target.map(|at| &after[at..]) {
            Some([load, drop, end @ ..])
                if [load.op, drop.op] == [Opcode::LoadLocal, Opcode::DropLocal] =>
            {
                end
            }
            _ => return None,
        };
    }
    ends(rest).then_some(account)
}
