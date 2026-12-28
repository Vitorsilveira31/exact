//! One mounted session's serial Contract clipboard writes (LLP 1172.008 E2).
use crate::{schema, MAX_CLIPBOARD_BYTES, PACKAGE_ID};
use exact_module_door::lease::{Admission, HostCoordinatorRegistry};
use exact_module_door::{Binding, CallOrigin, ModuleDoor, PermissionState, SessionGrants};
pub use exact_module_schema::Target;
use serde_json::Value;

pub struct ClipboardWriter {
    door: ModuleDoor,
    coordinators: HostCoordinatorRegistry,
    owner: u64,
}

impl ClipboardWriter {
    pub fn open(session: u64, generation: u64, target: Target, granted: bool) -> Option<Self> {
        let mut grants = SessionGrants::default();
        if granted {
            grants.allow_capability("clipboard.write");
        }
        let mut door =
            ModuleDoor::new(session, generation, target, vec![schema()], grants, false).ok()?;
        door.bind_package(
            PACKAGE_ID,
            "default",
            Binding::Real,
            ["core".into()].into(),
            true,
            PermissionState::Granted,
        )
        .ok()?;
        Some(Self {
            door,
            coordinators: Default::default(),
            owner: session,
        })
    }

    pub fn begin(&mut self, text: &str, foreground: bool) -> Option<u64> {
        if text.len() > MAX_CLIPBOARD_BYTES {
            return None;
        }
        let args = [("text".to_owned(), Value::String(text.into()))].into();
        self.admit(crate::WRITE_TEXT, &args, &[], foreground)
    }

    pub(crate) fn begin_png(&mut self, png: &[u8], foreground: bool) -> Option<u64> {
        self.admit("writePng", &Default::default(), &[("png", png)], foreground)
    }

    fn admit(
        &mut self,
        operation: &str,
        args: &std::collections::BTreeMap<String, Value>,
        bytes: &[(&str, &[u8])],
        foreground: bool,
    ) -> Option<u64> {
        if self.door.pending_call_count() != 0 {
            return None;
        }
        let (ctx, Admission::Acquired(_)) = self
            .door
            .admit_call_with_bytes(
                &mut self.coordinators,
                PACKAGE_ID,
                operation,
                args,
                bytes,
                self.owner,
                CallOrigin::App,
                false,
                foreground,
            )
            .ok()?
        else {
            return None;
        };
        Some(ctx.request_id)
    }

    pub fn finish(&mut self, request: u64, succeeded: bool) -> bool {
        self.finish_with(
            request,
            succeeded.then_some(()).ok_or("PASTEBOARD_WRITE_FAILED"),
        )
    }

    pub fn finish_with(&mut self, request: u64, result: Result<(), &str>) -> bool {
        let reply = result.map(|()| Value::Null).map_err(str::to_owned);
        self.door
            .deliver_reply(&mut self.coordinators, request, &reply)
            .is_ok()
    }
}

impl Drop for ClipboardWriter {
    fn drop(&mut self) {
        self.door.destroy(&mut self.coordinators);
    }
}
