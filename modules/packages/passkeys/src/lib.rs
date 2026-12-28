//! Passkeys for accounts on the app's own server, in WebAuthn's JSON (LLP 1133.011).
#![forbid(unsafe_code)]

pub use exact_module_schema::local::passkeys::*;
use exact_module_schema::*;

pub const ANDROID_IMMEDIATE: &str = include_str!("../android/Immediate.kt");
pub const ANDROID_STANDARD: &str = include_str!("../android/Standard.kt");
pub const ANDROID_IMMEDIATE_MANIFEST: &str =
    include_str!("../android/immediate/AndroidManifest.xml");
pub const ANDROID_DETAILS: &str = include_str!("../android/Details.kt");
pub const ANDROID_MANIFEST: &str = include_str!("../android/signal/AndroidManifest.xml");
pub const ANDROID_PROJECT: [(&str, &str); 4] = [
    (
        "build.gradle",
        include_str!("../android/signal/build.gradle"),
    ),
    (
        "settings.gradle",
        include_str!("../android/signal/settings.gradle"),
    ),
    (
        "gradle.lockfile",
        include_str!("../android/signal/gradle.lockfile"),
    ),
    (
        "gradle/verification-metadata.xml",
        include_str!("../android/signal/gradle/verification-metadata.xml"),
    ),
];
pub const ANDROID_IMMEDIATE_PROJECT: [(&str, &str); 4] = [
    ANDROID_PROJECT[0],
    (
        "settings.gradle",
        include_str!("../android/immediate/settings.gradle"),
    ),
    (
        "gradle.lockfile",
        include_str!("../android/immediate/gradle.lockfile"),
    ),
    ANDROID_PROJECT[3],
];
pub const ANDROID_SUPPORT: &str = include_str!("../android/Support.kt");
pub const ANDROID_SOURCE: &str = include_str!("../android/Passkeys.kt");
pub const ANDROID_CAPABILITIES: &str = include_str!("../android/Capabilities.kt");
pub const ANDROID_REQUEST: &str = include_str!("../android/Request.kt");
pub const KOTLIN_PACKAGE: &str = "exact.modules.exact_passkeys";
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
    let mut get = operation(
        GET,
        named("PasskeyResult"),
        Some("The server's PublicKeyCredentialRequestOptionsJSON."),
        "Sign the server's challenge with a passkey.",
    );
    get.args.push(field(
        IMMEDIATE,
        TypeRef::Bool,
        true,
        "Prefer credentials available on this device without remote discovery.",
    ));
    let mut probe = operation(
        PROBE,
        named("PasskeyCapabilities"),
        None,
        "Check device authentication without opening a sheet.",
    );
    probe.slice = CAPABILITIES.into();
    probe.args.push(field(
        "options",
        text(TEXT_BYTES),
        true,
        "The server's request options for silent preparation on Android.",
    ));
    let mut signal = operation(
        SIGNAL,
        named("PasskeyUpdate"),
        None,
        "Tell credential managers the current name of a signed-in account.",
    );
    signal.slice = DETAILS.into();
    signal.args = vec![
        field(
            "displayName",
            text(1024),
            true,
            "Display name on Android and the web. Omit on Apple systems.",
        ),
        field("name", text(1024), false, "Current login name."),
        field("rpId", text(253), false, "Relying party domain."),
        field(
            "userId",
            text(86),
            false,
            "The registered user handle in unpadded base64url.",
        ),
    ];
    let mut supported = operation(
        SUPPORTED,
        TypeRef::Bool,
        None,
        "Whether this app and system can use passkeys. Asks the person nothing.",
    );
    supported.slice = SUPPORT.into();
    let targets: Vec<_> = Target::ALL.into_iter().map(|target| {
        let binding = match target {
            Target::Ios | Target::Macos => Some("ASAuthorizationController"),
            Target::Web => Some("navigator.credentials"),
            Target::Android => Some("CredentialManager"),
            Target::Linux | Target::Windows | Target::Tvos => None,
        };
        TargetSupport {
            target,
            supported: binding.is_some(),
            min_os: None,
            refusal_reason: binding.is_none().then(|| {
                "Passkeys run on iOS, macOS, Android and the web. Offer another way to sign in here.".into()
            }),
            binding: binding.map(Into::into),
            predicates: vec![],
            receipt_class: ReceiptClass::Attended,
        }
    }).collect();
    let slice = |name: &str, apple: &[&str], android: &[&str], doc: &str| {
        let sources = |target, paths: &[&str]| BundleContribution::AdapterSources {
            target,
            paths: paths.iter().map(|path| (*path).into()).collect(),
        };
        SliceDecl {
            name: name.into(),
            link_unit: format!("exact_pkg_passkeys_{name}"),
            shared_rust_core: None,
            host_services: vec![],
            grants: vec![GrantSpec::Capability { name: GRANT.into() }],
            contributions: vec![
                sources(Target::Ios, apple),
                sources(Target::Macos, apple),
                sources(Target::Android, android),
                sources(Target::Web, &["web/passkeys.mjs"]),
            ],
            required_config_keys: vec![],
            doc: doc.into(),
        }
    };
    // Only an Apple app names its domain. A page has one, and the domain names an Android app.
    let provider = |name: &str, served: &[Target], settings| ProviderDecl {
        name: name.into(),
        default_for_targets: served.to_vec(),
        targets: targets.clone(),
        contributions: vec![],
        required_config_keys: settings,
    };
    ModuleSchema {
        package_id: PACKAGE_ID.into(),
        kind: ModuleKind::FirstParty,
        version: env!("CARGO_PKG_VERSION").into(),
        doc: "Register and sign in with a passkey.".into(),
        allowed_profiles: vec![],
        coordinators: vec![],
        shapes: vec![
            ShapeDecl {
                name: "PasskeyUpdate".into(),
                fields: vec![field(
                    "status",
                    named("PasskeyUpdateStatus"),
                    false,
                    "Whether the system accepted the signal.",
                )],
                doc: "A submitted signal does not confirm a change at any provider.".into(),
            },
            ShapeDecl {
                name: "PasskeyCapabilities".into(),
                fields: vec![
                    field(
                        "deviceSecure",
                        TypeRef::Bool,
                        true,
                        "The device can authenticate its owner.",
                    ),
                    field(
                        "preparationError",
                        text(128),
                        true,
                        "A known error type from preparing the request.",
                    ),
                    field(
                        "providerConfigured",
                        TypeRef::Bool,
                        true,
                        "Whether a provider is configured, when explicitly reported.",
                    ),
                    field(
                        "userVerifyingPlatformAuthenticator",
                        TypeRef::Bool,
                        true,
                        "A platform authenticator can verify the user.",
                    ),
                ],
                doc: "An absent fact is unknown.".into(),
            },
            ShapeDecl {
                name: "PasskeyFailure".into(),
                fields: vec![field(
                    "code",
                    text(160),
                    false,
                    "The platform's exception type, decimal code or error name.",
                )],
                doc: "A platform code without account or credential data.".into(),
            },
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
                        "Reserved for compatibility. Platform messages can contain account details.",
                    ),
                    field("failure", named("PasskeyFailure",), true, "The platform code when it is safe to report.",),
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
        enums: vec![
            EnumDecl {
                name: "PasskeyUpdateStatus".into(),
                members: ["submitted", "unknown", "refused"].map(Into::into).to_vec(),
                doc: "Submitted to the system, unavailable or refused.".into(),
            },
            EnumDecl {
                name: "PasskeyStatus".into(),
                members: [
                    "completed",
                    "cancelled",
                    "missing",
                    "interrupted",
                    "unknown",
                    "exists",
                    "unsupported",
                    "refused",
                ]
                .map(Into::into)
                .to_vec(),
                doc: "How a request ended.".into(),
            },
        ],
        slices: vec![
            slice(
                DETAILS,
                &["swift/Module.swift", "swift/Base64URL.swift", "swift/Details.swift"],
                &["android/Details.kt"],
                "Report the current account names.",
            ),
            slice(
                CAPABILITIES,
                &["swift/Module.swift", "swift/Capabilities.swift"],
                &["android/Request.kt", "android/Capabilities.kt"],
                "Check capabilities without a sheet.",
            ),
            slice(
                SUPPORT,
                &["swift/Module.swift", "swift/Association.swift", "swift/Support.swift"],
                &["android/Request.kt", "android/Support.kt"],
                "Check support without opening a sheet.",
            ),
            slice(
                CORE,
                &[
                    "swift/Module.swift",
                    "swift/Association.swift",
                    "swift/Base64URL.swift",
                    "swift/Passkeys.swift",
                    "swift/PasskeyOptions.swift",
                    "swift/Immediate.swift",
                ],
                &["android/Request.kt", "android/Passkeys.kt", "android/Immediate.kt"],
                "Register and sign in with the system's sheet.",
            ),
        ],
        providers: vec![
            provider("default", &[Target::Ios, Target::Macos], vec![RP_ID.into()]),
            provider("browser", &[Target::Web], vec![]),
            provider("android", &[Target::Android], vec![]),
        ],
        operations: vec![
            operation(
                CREATE,
                named("PasskeyResult"),
                Some("The server's PublicKeyCredentialCreationOptionsJSON."),
                "Register a passkey for an account.",
            ),
            get,
            supported,
            probe,
            signal,
        ],
        published_values: vec![],
        streams: vec![],
        views: vec![],
        activation_roots: vec![],
    }
}

#[cfg(test)]
mod tests;
