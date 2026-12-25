//! Passkeys for accounts on the app's own server, in WebAuthn's JSON (LLP 1133.011).
#![forbid(unsafe_code)]

pub use exact_module_schema::local::passkeys::*;
use exact_module_schema::*;

const TEXT_BYTES: u32 = 64 * 1024;

fn text(max_bytes: u32) -> TypeRef {
    TypeRef::String {
        max_bytes: Some(max_bytes),
    }
}

fn named(name: &str) -> TypeRef {
    TypeRef::Named { name: name.into() }
}

fn field(name: &str, ty: TypeRef, optional: bool, doc: &str) -> FieldDecl {
    FieldDecl {
        name: name.into(),
        ty,
        optional,
        doc: doc.into(),
    }
}

fn operation(name: &str, result: TypeRef, options: Option<&str>, doc: &str) -> OperationDecl {
    let ceremony = options.is_some();
    OperationDecl {
        name: name.into(),
        slice: CORE.into(),
        affinity: ExecutionAffinity::Main,
        sync_from_owner: false,
        read_only: false,
        args: options
            .map(|doc| field("options", text(TEXT_BYTES), false, doc))
            .into_iter()
            .collect(),
        result,
        errors: if ceremony {
            vec!["invalidArgument".into(), "busy".into()]
        } else {
            vec![]
        },
        resources: if ceremony {
            vec![ResourceKey::new(PACKAGE_ID, "sheet")]
        } else {
            vec![]
        },
        coordinators: vec![],
        contention: if ceremony {
            ContentionPolicy::Busy
        } else {
            ContentionPolicy::Queue
        },
        retain_lease_across_callbacks: false,
        callbacks: vec![],
        durable: None,
        grants: vec![],
        requires_user_activation: ceremony,
        requires_foreground: ceremony,
        doc: doc.into(),
    }
}

pub fn schema() -> ModuleSchema {
    let mut supported = Vec::new();
    let mut contributions = Vec::new();
    let targets = Target::ALL
        .into_iter()
        .map(|target| {
            let adapter = match target {
                Target::Ios | Target::Macos => Some((
                    "ASAuthorizationController",
                    ["swift/Passkeys.swift", "swift/PasskeyOptions.swift"],
                )),
                Target::Web | Target::Android | Target::Linux | Target::Windows | Target::Tvos => {
                    None
                }
            };
            if let Some((_, path)) = adapter {
                supported.push(target);
                contributions.push(BundleContribution::AdapterSources {
                    target,
                    paths: path.map(Into::into).to_vec(),
                });
            }
            TargetSupport {
                target,
                supported: adapter.is_some(),
                min_os: None,
                refusal_reason: adapter.is_none().then(|| {
                    "Passkeys run on iOS and macOS. Offer another way to sign in here.".into()
                }),
                binding: adapter.map(|(binding, _)| binding.into()),
                predicates: vec![],
                receipt_class: ReceiptClass::Attended,
            }
        })
        .collect();
    ModuleSchema {
        package_id: PACKAGE_ID.into(),
        kind: ModuleKind::FirstParty,
        version: env!("CARGO_PKG_VERSION").into(),
        doc: "Register and sign in with a passkey.".into(),
        allowed_profiles: vec![],
        coordinators: vec![],
        shapes: vec![
            ShapeDecl {
                name: "PasskeyResult".into(),
                fields: vec![
                    field(
                        "status",
                        named("PasskeyStatus"),
                        false,
                        "How the request ended.",
                    ),
                    field(
                        "credential",
                        text(TEXT_BYTES),
                        true,
                        "WebAuthn's response JSON for the server when `status` is `completed`.",
                    ),
                    field(
                        "prf",
                        named("PasskeyPrf"),
                        true,
                        "The answer to `extensions.prf`. Keep it on the device.",
                    ),
                    field(
                        "message",
                        text(4096),
                        true,
                        "The system's reason when `status` is `refused`.",
                    ),
                ],
                doc: "The answer to one request.".into(),
            },
            ShapeDecl {
                name: "PasskeyPrf".into(),
                fields: vec![
                    field(
                        "enabled",
                        TypeRef::Bool,
                        false,
                        "Whether this passkey can derive values.",
                    ),
                    field(
                        "first",
                        text(64),
                        true,
                        "Secret value for the first input, in base64url.",
                    ),
                    field(
                        "second",
                        text(64),
                        true,
                        "Secret value for the second input, in base64url.",
                    ),
                ],
                doc: "Values only this passkey can derive.".into(),
            },
        ],
        enums: vec![EnumDecl {
            name: "PasskeyStatus".into(),
            members: [
                "completed",
                "cancelled",
                "missing",
                "exists",
                "unsupported",
                "refused",
            ]
            .map(Into::into)
            .to_vec(),
            doc: "How a request ended.".into(),
        }],
        slices: vec![SliceDecl {
            name: CORE.into(),
            link_unit: "exact_pkg_passkeys_core".into(),
            shared_rust_core: None,
            host_services: vec![],
            grants: vec![GrantSpec::Capability { name: GRANT.into() }],
            contributions,
            required_config_keys: vec![RP_ID.into()],
            doc: "Register and sign in with the system's sheet.".into(),
        }],
        providers: vec![ProviderDecl {
            name: "default".into(),
            default_for_targets: supported,
            targets,
            contributions: vec![],
            required_config_keys: vec![],
        }],
        operations: vec![
            operation(
                CREATE,
                named("PasskeyResult"),
                Some("The server's PublicKeyCredentialCreationOptionsJSON."),
                "Register a passkey for an account.",
            ),
            operation(
                GET,
                named("PasskeyResult"),
                Some("The server's PublicKeyCredentialRequestOptionsJSON."),
                "Sign the server's challenge with a passkey.",
            ),
            operation(
                SUPPORTED,
                TypeRef::Bool,
                None,
                "Whether this app and system can use passkeys. Asks the person nothing.",
            ),
        ],
        published_values: vec![],
        streams: vec![],
        views: vec![],
        activation_roots: vec![],
    }
}

#[cfg(test)]
mod tests;
