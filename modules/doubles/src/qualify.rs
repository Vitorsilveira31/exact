//! Which doubles may stand for a package's protocol in a receipt (LLP 1196 D4).
use crate::{compare_door_traces, L1Reducer, L1SessionHost, ProtocolAssumption};
use exact_module_door::lease::HostCoordinatorRegistry;
use exact_module_door::{Binding, CallOrigin, ModuleDoor};
use exact_module_schema::ModuleSchema;
use serde_json::Value as Json;
use std::collections::{BTreeMap, BTreeSet};

/// A call and the reply that the package's contract gives it, written down apart from the double.
#[derive(Clone, Debug)]
pub struct RecordedCall {
    pub operation: String,
    pub args: BTreeMap<String, Json>,
    pub reply: Result<Json, String>,
}

/// A double that answered a recorded fixture's calls as the fixture did. Only [`qualify_double`]
/// makes one, so scripted answers alone cannot count as coverage.
#[derive(Clone, Debug)]
pub struct QualifiedDouble {
    pub(crate) assumption: ProtocolAssumption,
    operations: BTreeSet<String>,
}

impl QualifiedDouble {
    pub fn package_id(&self) -> &str {
        &self.assumption.package_id
    }

    /// Whether the fixture showed this operation's success and its refusal.
    pub fn covers(&self, operation: &str) -> bool {
        self.operations.contains(operation)
    }
}

/// Runs the `fixture`'s calls through one session of `reducer` and one of the fixture, each
/// behind a door that `open` makes. Every reply and both door traces must agree. An operation
/// is covered once the fixture has its success and, if it declares errors, a refusal with one of
/// them; at least one must be.
pub fn qualify_double<R: L1Reducer>(
    schema: &ModuleSchema,
    provider: &str,
    reducer: R,
    fixture: &[RecordedCall],
    open: impl Fn(Binding) -> ModuleDoor,
) -> Result<QualifiedDouble, String> {
    let package = &schema.package_id;
    let gesture = (CallOrigin::UserGesture, true, true);
    let (owner, (origin, activation, foreground)) = (1, gesture);
    let mut double = L1SessionHost::new(package, provider, Binding::Double, reducer);
    let (mut double_door, mut fixture_door) = (open(Binding::Double), open(Binding::Fixture));
    let mut double_coords = HostCoordinatorRegistry::default();
    let mut fixture_coords = HostCoordinatorRegistry::default();
    let (mut succeeded, mut refused) = (BTreeSet::new(), BTreeSet::new());
    let declares = |operation: &str, code: &String| {
        (schema.operations.iter()).any(|op| op.name == operation && op.errors.contains(code))
    };
    for (index, call) in fixture.iter().enumerate() {
        let operation = &*call.operation;
        let failed = |why: String| format!("call {index}, `{operation}`: {why}");
        let (context, _) = double
            .call(
                &mut double_door,
                &mut double_coords,
                operation,
                call.args.clone(),
                owner,
                origin,
                activation,
                foreground,
                None,
            )
            .map_err(|error| failed(format!("the double refused it: {error:?}")))?;
        let (recorded, _) = fixture_door
            .admit_call(
                &mut fixture_coords,
                package,
                operation,
                &call.args,
                owner,
                origin,
                activation,
                foreground,
                false,
                None,
                None,
            )
            .map_err(|error| failed(format!("the fixture's door refused it: {error:?}")))?;
        fixture_door
            .deliver_reply(&mut fixture_coords, recorded.request_id, &call.reply)
            .map_err(|error| failed(format!("the recorded reply is refused: {error:?}")))?;
        let reply = double.completed_replies.get(&context.request_id);
        if reply != Some(&call.reply) {
            return Err(failed(format!(
                "the double answers {reply:?}, the fixture {:?}",
                call.reply
            )));
        }
        match &call.reply {
            Ok(_) => succeeded.insert(operation),
            Err(code) if declares(operation, code) => refused.insert(operation),
            Err(code) => {
                return Err(failed(format!(
                    "the package declares no error `{code}` for it"
                )))
            }
        };
    }
    compare_door_traces(double_door.trace(), fixture_door.trace())?;
    let operations: BTreeSet<String> = (schema.operations.iter())
        .filter(|op| succeeded.contains(&*op.name))
        .filter(|op| op.errors.is_empty() || refused.contains(&*op.name))
        .map(|op| op.name.clone())
        .collect();
    if operations.is_empty() {
        return Err(format!(
            "the fixture of `{package}` has no operation with both a success and a refusal"
        ));
    }
    Ok(QualifiedDouble {
        assumption: ProtocolAssumption {
            package_id: package.clone(),
            version: schema.version.clone(),
            binding: Binding::Double,
        },
        operations,
    })
}
