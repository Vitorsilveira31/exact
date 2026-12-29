//! `@exact/local-auth`: asks for biometry or the device passcode over an immutable
//! `CallContext` (LLP 1172.008.000 §3.3).
#![forbid(unsafe_code)]

pub mod native;

#[cfg(test)]
mod tests;

use exact_module_door::CallContext;
use exact_module_doubles::{L1Reducer, ReducerEffect, ReducerInput, ReducerState, StepEnv};
pub use exact_module_schema::local::local_auth::*;
use exact_module_schema::*;
use serde::{Deserialize, Serialize};
use serde_json::json;

pub const ANDROID_SOURCE: &str = include_str!("../android/LocalAuth.kt");
pub const KOTLIN_PACKAGE: &str = "exact.modules.exact_local_auth";

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "kebab-case")]
pub enum BiometricStrength {
    None,
    /// Android Class 2 / convenience biometry — cannot gate Keystore crypto keys.
    WeakClass2,
    /// Android Class 3 Strong / Apple Secure Enclave Face ID & Touch ID / Windows Hello.
    StrongClass3,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "kebab-case")]
pub enum EvaluationEnvironment {
    Device,
    Simulator,
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct LocalAuthCapabilities {
    pub biometry: BiometricStrength,
    pub device_passcode_set: bool,
    pub can_protect_secrets: bool,
    pub environment: EvaluationEnvironment,
}

impl LocalAuthCapabilities {
    /// Aligns `can_protect_secrets` strictly with Class-3 strong biometry or passcode-backed
    /// Secure Enclave / Keystore access (never advertising protection on Class-2-only hardware).
    pub fn evaluate(
        biometry: BiometricStrength,
        device_passcode_set: bool,
        environment: EvaluationEnvironment,
    ) -> Self {
        let can_protect_secrets = biometry == BiometricStrength::StrongClass3
            || (environment == EvaluationEnvironment::Device && device_passcode_set);
        Self {
            biometry,
            device_passcode_set,
            can_protect_secrets,
            environment,
        }
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum LocalAuthError {
    ForegroundRequired,
    UserActivationRequired,
    WeakBiometryRefused,
    UserCancelled,
    BiometryLockedOut,
    SecretUnavailable(String),
    Unavailable(String),
    NotFound,
}

/// Platform biometric prompt evaluator trait (real OS prompt or deterministic test evaluator).
pub trait AuthEvaluator {
    fn capabilities(&self) -> LocalAuthCapabilities;
    fn evaluate_prompt(
        &self,
        reason: &str,
        require_strong_for_secret: bool,
        ctx: &CallContext,
    ) -> Result<(), LocalAuthError>;
}

const SWIFT_SOURCES: [&str; 2] = [
    "swift/ExactLocalAuth.swift",
    "swift/LocalAuthProvider.swift",
];

fn adapter(target: Target, paths: &[&str]) -> BundleContribution {
    BundleContribution::AdapterSources {
        target,
        paths: paths.iter().map(|&path| path.into()).collect(),
    }
}

pub fn schema() -> ModuleSchema {
    let targets = vec![
        TargetSupport {
            target: Target::Ios,
            supported: true,
            min_os: None,
            refusal_reason: None,
            binding: Some("LocalAuthentication".into()),
            predicates: vec![],
            receipt_class: ReceiptClass::Attended,
        },
        TargetSupport {
            target: Target::Macos,
            supported: true,
            min_os: None,
            refusal_reason: None,
            binding: Some("LocalAuthentication".into()),
            predicates: vec![],
            receipt_class: ReceiptClass::Attended,
        },
        TargetSupport {
            target: Target::Android,
            supported: true,
            min_os: None,
            refusal_reason: None,
            binding: Some("BiometricPrompt".into()),
            predicates: vec![],
            receipt_class: ReceiptClass::Attended,
        },
        TargetSupport {
            target: Target::Windows,
            supported: false,
            min_os: None,
            refusal_reason: Some(
                "Leave the check out of the Windows entry, which has no provider.".into(),
            ),
            binding: None,
            predicates: vec![],
            receipt_class: ReceiptClass::Attended,
        },
        TargetSupport {
            target: Target::Web,
            supported: false,
            min_os: None,
            refusal_reason: Some("Use @exact/passkeys for browser user verification.".into()),
            binding: None,
            predicates: vec![],
            receipt_class: ReceiptClass::Attended,
        },
        TargetSupport {
            target: Target::Tvos,
            supported: false,
            min_os: None,
            refusal_reason: Some("tvOS has no local biometric authentication.".into()),
            binding: None,
            predicates: vec![],
            receipt_class: ReceiptClass::Attended,
        },
        TargetSupport {
            target: Target::Linux,
            supported: false,
            min_os: None,
            refusal_reason: Some("No uniform Linux biometric prompt API.".into()),
            binding: None,
            predicates: vec![],
            receipt_class: ReceiptClass::Attended,
        },
    ];
    let supported = |own: &[Target]| {
        let mut rows = targets.clone();
        for row in rows.iter_mut().filter(|row| row.supported) {
            if !own.contains(&row.target) {
                row.supported = false;
                row.binding = None;
                row.refusal_reason = Some("The package's other provider answers here.".into());
            }
        }
        rows
    };
    ModuleSchema {
        package_id: PACKAGE_ID.into(),
        kind: ModuleKind::FirstParty,
        version: "0.1.0".into(),
        doc: "Ask the person at the device for biometry or its passcode.".into(),
        allowed_profiles: vec![],
        coordinators: vec![],
        shapes: vec![
            ShapeDecl {
                name: "LocalAuthCapabilities".into(),
                fields: vec![
                    FieldDecl {
                        name: "available".into(),
                        ty: TypeRef::Bool,
                        optional: false,
                        doc: "Whether the device has a passcode, so `authenticate` can ask.".into(),
                    },
                    FieldDecl {
                        name: "biometry".into(),
                        ty: TypeRef::Named {
                            name: "BiometricStrength".into(),
                        },
                        optional: false,
                        doc: "Strongest enrolled biometry that this app can use.".into(),
                    },
                    FieldDecl {
                        name: "biometryType".into(),
                        ty: TypeRef::Named {
                            name: "BiometryType".into(),
                        },
                        optional: true,
                        doc: "The biometry that `authenticate` asks for, where the system says."
                            .into(),
                    },
                ],
                doc: "What `authenticate` can ask for.".into(),
            },
            ShapeDecl {
                name: "LocalAuthResult".into(),
                fields: vec![
                    FieldDecl {
                        name: "status".into(),
                        ty: TypeRef::Named {
                            name: "LocalAuthStatus".into(),
                        },
                        optional: false,
                        doc: "How the request ended.".into(),
                    },
                    FieldDecl {
                        name: "method".into(),
                        ty: TypeRef::Named {
                            name: "LocalAuthMethod".into(),
                        },
                        optional: true,
                        doc: "What the person used, where the system says.".into(),
                    },
                ],
                doc: "The answer to one request.".into(),
            },
        ],
        enums: vec![
            EnumDecl {
                name: "BiometricStrength".into(),
                members: vec!["none".into(), "weak-class2".into(), "strong-class3".into()],
                doc: "Biometric authentication strength tier.".into(),
            },
            EnumDecl {
                name: "BiometryType".into(),
                members: vec!["face".into(), "fingerprint".into(), "iris".into()],
                doc: "What the biometric sensor reads.".into(),
            },
            EnumDecl {
                name: "LocalAuthMethod".into(),
                members: vec!["biometry".into(), "passcode".into()],
                doc: "What the person used.".into(),
            },
            EnumDecl {
                name: "LocalAuthStatus".into(),
                members: vec![
                    "authenticated".into(),
                    "cancelled".into(),
                    "locked-out".into(),
                    "unavailable".into(),
                    "failed".into(),
                ],
                doc: "How a request ended.".into(),
            },
        ],
        slices: vec![SliceDecl {
            name: "core".into(),
            link_unit: "exact_pkg_local_auth_core".into(),
            shared_rust_core: Some("exact-pkg-local-auth".into()),
            host_services: vec![],
            grants: vec![GrantSpec::Capability {
                name: "local-auth".into(),
            }],
            contributions: vec![
                BundleContribution::AndroidPermission {
                    name: "android.permission.USE_BIOMETRIC".into(),
                },
                adapter(Target::Ios, &SWIFT_SOURCES),
                adapter(Target::Macos, &SWIFT_SOURCES),
                adapter(Target::Android, &["android/LocalAuth.kt"]),
            ],
            required_config_keys: vec![],
            doc: "Local biometric and passcode authentication.".into(),
        }],
        providers: vec![
            ProviderDecl {
                name: "default".into(),
                default_for_targets: vec![Target::Ios, Target::Android],
                targets: supported(&[Target::Ios, Target::Android]),
                contributions: vec![BundleContribution::InfoPlist {
                    key: "NSFaceIDUsageDescription".into(),
                    value: "Authenticate to protect sensitive data.".into(),
                }],
                required_config_keys: vec![],
            },
            // A Mac has no Face ID to explain.
            ProviderDecl {
                name: "macos".into(),
                default_for_targets: vec![Target::Macos],
                targets: supported(&[Target::Macos]),
                contributions: vec![],
                required_config_keys: vec![],
            },
        ],
        operations: vec![
            OperationDecl {
                name: "canAuthenticate".into(),
                slice: "core".into(),
                affinity: ExecutionAffinity::Pool,
                sync_from_owner: false,
                args: vec![],
                result: TypeRef::Named {
                    name: "LocalAuthCapabilities".into(),
                },
                errors: vec![],
                resources: vec![],
                coordinators: vec![],
                contention: ContentionPolicy::Queue,
                retain_lease_across_callbacks: false,
                callbacks: vec![],
                durable: None,
                grants: vec![],
                read_only: false,
                requires_user_activation: false,
                requires_foreground: false,
                doc: "Read what the device can ask for, without asking.".into(),
            },
            OperationDecl {
                name: "authenticate".into(),
                slice: "core".into(),
                affinity: ExecutionAffinity::Main,
                sync_from_owner: false,
                args: vec![
                    FieldDecl {
                        name: "reason".into(),
                        ty: TypeRef::String {
                            max_bytes: Some(256),
                        },
                        optional: false,
                        doc: "Localized prompt message explaining why authentication is requested."
                            .into(),
                    },
                    FieldDecl {
                        name: "secret".into(),
                        ty: TypeRef::String {
                            max_bytes: Some(64),
                        },
                        optional: true,
                        doc: "A `secret.keep` name with a presence policy. The prompt checks that \
                              name's policy, and on success the next `exact:secrets` operation on \
                              it, within 10 seconds, may use the unlock once (iOS only)."
                            .into(),
                    },
                ],
                result: TypeRef::Named {
                    name: "LocalAuthResult".into(),
                },
                errors: vec![],
                resources: vec![ResourceKey::new(PACKAGE_ID, "prompt")],
                coordinators: vec![],
                contention: ContentionPolicy::Busy,
                retain_lease_across_callbacks: false,
                callbacks: vec![],
                durable: None,
                grants: vec![GrantSpec::Capability {
                    name: "local-auth".into(),
                }],
                read_only: false,
                requires_user_activation: true,
                requires_foreground: true,
                doc: "Ask the person for biometry or the device passcode.".into(),
            },
        ],
        published_values: vec![],
        streams: vec![],
        views: vec![],
        activation_roots: vec![],
    }
}

#[derive(Clone, Default)]
pub struct LocalAuthReducer;

impl L1Reducer for LocalAuthReducer {
    fn initial_state(&self) -> ReducerState {
        ReducerState {
            session: json!({ "authenticatedCount": 0 }),
            durable: json!({ "biometry": "strong-class3" }),
        }
    }

    fn step(
        &self,
        state: &ReducerState,
        input: &ReducerInput,
        _env: &StepEnv,
    ) -> (ReducerState, Vec<ReducerEffect>) {
        let mut next = state.clone();
        match input {
            ReducerInput::Call {
                request_id,
                operation,
                ..
            } if operation == "canAuthenticate" => {
                let bio = state.durable["biometry"]
                    .as_str()
                    .unwrap_or("strong-class3")
                    .to_string();
                (
                    next,
                    vec![ReducerEffect::Reply {
                        request_id: *request_id,
                        result: Ok(json!({
                            "biometry": bio,
                            "available": true,
                        })),
                    }],
                )
            }
            ReducerInput::Call {
                request_id,
                operation,
                ..
            } if operation == "authenticate" => {
                let count = next.session["authenticatedCount"].as_u64().unwrap_or(0) + 1;
                next.session["authenticatedCount"] = json!(count);
                (
                    next,
                    vec![ReducerEffect::Reply {
                        request_id: *request_id,
                        result: Ok(json!({"status": "authenticated"})),
                    }],
                )
            }
            _ => (next, vec![]),
        }
    }
}
