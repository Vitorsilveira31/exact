//! `writeImage` names a picture by its address, so its bytes never pass through the app's state.
use super::*;

pub(super) fn write() -> OperationDecl {
    OperationDecl {
        name: WRITE_IMAGE.into(),
        slice: IMAGE.into(),
        affinity: ExecutionAffinity::Pool,
        sync_from_owner: false,
        args: vec![FieldDecl {
            name: "source".into(),
            ty: TypeRef::String { max_bytes: None },
            optional: false,
            doc: "The address of a picture of the app.".into(),
        }],
        result: TypeRef::Unit,
        errors: vec![
            "UNREADABLE_SOURCE".into(),
            "INVALID_IMAGE".into(),
            "PAYLOAD_TOO_LARGE".into(),
        ],
        resources: vec![ResourceKey::new(PACKAGE_ID, "pasteboard")],
        coordinators: vec![],
        contention: ContentionPolicy::Queue,
        retain_lease_across_callbacks: false,
        callbacks: vec![],
        durable: None,
        grants: vec![GrantSpec::Capability {
            name: "clipboard.write".into(),
        }],
        read_only: false,
        requires_user_activation: false,
        requires_foreground: true,
        doc: "Copy a picture as a PNG without its metadata.".into(),
    }
}
