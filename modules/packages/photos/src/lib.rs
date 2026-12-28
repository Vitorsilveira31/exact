//! `@exact/photos`: Permissionless system Photo Pickers (`PHPickerViewController` /
//! Android Photo Picker), system camera-sheet intents, and photo library queries by capture
//! time with strict Android `MediaStore` URI validation (LLP 1172.008.000 §3.5).
#![forbid(unsafe_code)]

pub mod native;
#[cfg(test)]
mod tests;

use exact_module_doubles::{L1Reducer, ReducerEffect, ReducerInput, ReducerState, StepEnv};
pub use exact_module_schema::local::photos::*;
use exact_module_schema::*;
use serde::{Deserialize, Serialize};
use serde_json::json;
use std::collections::BTreeSet;

pub const KOTLIN_PACKAGE: &str = "exact.modules.exact_photos";
pub const ANDROID_PICKER: &str = include_str!("../android/Picker.kt");
pub const PICKER_QUERIES: &str = r#"<queries>
        <intent><action android:name="android.provider.action.PICK_IMAGES" /></intent>
        <intent>
            <action android:name="android.intent.action.PICK" />
            <data android:mimeType="*/*" />
        </intent>
    </queries>"#;
pub const ANDROID_SELECTION: &str = include_str!("../android/PhotoSelection.kt");
pub const ANDROID_FILES: &str = include_str!("../android/PhotoFiles.kt");
pub const ANDROID_LIBRARY: &str = include_str!("../android/Library.kt");
/// The permission that an app explains to read the library.
pub const READ_IMAGES: &str = "android.permission.READ_MEDIA_IMAGES";
/// Before Android 13, one permission covered every shared file.
pub const READ_STORAGE: &str = "android.permission.READ_EXTERNAL_STORAGE";
/// Lets an app see that a person on Android 14 or later shared only some photos.
pub const READ_SELECTED: &str = "android.permission.READ_MEDIA_VISUAL_USER_SELECTED";

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "kebab-case")]
pub enum MediaKind {
    Image,
    Video,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum PhotosError {
    Destroyed,
    UnsafeMediaUri(String),
    UnsupportedMime(String),
    FileTooLarge { bytes: u64, limit: u64 },
    SelectionLimitExceeded { count: usize, limit: usize },
    InvalidAssetId(String),
    Io(String),
    Cancelled,
}

/// Strictly validates Android `MediaStore` and Photo Picker URIs, closing exact2's
/// arbitrary `content://` read bug (LLP 1172.008.000 §3.5).
pub fn validate_android_media_uri(uri: &str) -> Result<MediaKind, PhotosError> {
    if uri.contains("..")
        || uri.contains('?')
        || uri.contains('#')
        || uri.contains('\\')
        || uri.contains('%')
        || uri
            .bytes()
            .any(|b| b < 0x20 || b == 0x7f || b.is_ascii_whitespace())
    {
        return Err(PhotosError::UnsafeMediaUri(uri.into()));
    }
    if let Some(id) = uri.strip_prefix("content://media/external/images/media/") {
        if !id.is_empty() && id.bytes().all(|b| b.is_ascii_digit()) {
            return Ok(MediaKind::Image);
        }
    }
    if let Some(id) = uri.strip_prefix("content://media/external/video/media/") {
        if !id.is_empty() && id.bytes().all(|b| b.is_ascii_digit()) {
            return Ok(MediaKind::Video);
        }
    }
    if let Some(rest) = uri
        .strip_prefix("content://media/picker/")
        .or_else(|| uri.strip_prefix("content://media/picker_get_content/"))
    {
        let segs: Vec<&str> = rest.split('/').collect();
        if segs.len() == 4
            && !segs[0].is_empty()
            && segs[0].bytes().all(|b| b.is_ascii_digit())
            && !segs[1].is_empty()
            && segs[2] == "media"
            && !segs[3].is_empty()
        {
            return Ok(MediaKind::Image);
        }
    }
    Err(PhotosError::UnsafeMediaUri(uri.into()))
}

/// Session-scoped photo request tracker managing cancellable image requests (`PHImageRequestID`)
/// and deterministic `destroy()` teardown.
#[derive(Default)]
pub struct PhotosSession {
    destroyed: bool,
    in_flight_requests: BTreeSet<u64>,
}

impl PhotosSession {
    pub fn begin_load(
        &mut self,
        request_id: u64,
        android_uri: Option<&str>,
    ) -> Result<(), PhotosError> {
        if self.destroyed {
            return Err(PhotosError::Destroyed);
        }
        if let Some(uri) = android_uri {
            validate_android_media_uri(uri)?;
        }
        self.in_flight_requests.insert(request_id);
        Ok(())
    }

    pub fn cancel_load(&mut self, request_id: u64) -> bool {
        self.in_flight_requests.remove(&request_id)
    }

    pub fn in_flight_count(&self) -> usize {
        self.in_flight_requests.len()
    }

    pub fn destroy(&mut self) {
        self.destroyed = true;
        self.in_flight_requests.clear();
    }
}

fn field(name: &str, ty: TypeRef, optional: bool, doc: &str) -> FieldDecl {
    FieldDecl {
        name: name.into(),
        ty,
        optional,
        doc: doc.into(),
    }
}

fn sources(targets: &[Target], paths: &[&str]) -> Vec<BundleContribution> {
    let source = |&target| BundleContribution::AdapterSources {
        target,
        paths: paths.iter().map(|&path| path.into()).collect(),
    };
    targets.iter().map(source).collect()
}

fn library_operation(name: &str, args: Vec<FieldDecl>, result: &str, doc: &str) -> OperationDecl {
    OperationDecl {
        read_only: false,
        contention: ContentionPolicy::Queue,
        grants: vec![GrantSpec::Capability {
            name: "photos.library".into(),
        }],
        doc: doc.into(),
        ..OperationDecl::reading(
            name,
            LIBRARY,
            args,
            TypeRef::Named {
                name: result.into(),
            },
        )
    }
}

pub fn schema() -> ModuleSchema {
    let milliseconds = || TypeRef::Float {
        min: None,
        max: None,
    };
    let identifier = || TypeRef::String {
        max_bytes: Some(256),
    };
    let picker_only = |target, binding: &str, reason: &str, receipt_class| TargetSupport {
        target,
        supported: true,
        min_os: None,
        refusal_reason: Some(reason.into()),
        binding: Some(binding.into()),
        predicates: vec![SupportPredicate {
            field: SLICE_PREDICATE.into(),
            allowed_values: vec![PICKER.into()],
        }],
        receipt_class,
    };
    ModuleSchema {
        package_id: PACKAGE_ID.into(),
        kind: ModuleKind::FirstParty,
        version: "0.1.0".into(),
        doc: "Permissionless Photo Picker, system camera sheet, and photo library queries."
            .into(),
        allowed_profiles: vec![],
        coordinators: vec![],
        shapes: vec![
            ShapeDecl {
            name: "PhotoAsset".into(),
            fields: vec![
                FieldDecl {
                    name: "id".into(),
                    ty: TypeRef::String {
                        max_bytes: Some(256),
                    },
                    optional: false,
                    doc: "Stable asset identifier.".into(),
                },
                FieldDecl {
                    name: "kind".into(),
                    ty: TypeRef::Named {
                        name: "MediaKind".into(),
                    },
                    optional: false,
                    doc: "Image or video asset kind.".into(),
                },
                FieldDecl {
                    name: "path".into(),
                    ty: TypeRef::String { max_bytes: Some(256) },
                    optional: true,
                    doc: "Session copy for an Apple provider.".into(),
                },
            ],
            doc: "A picked or opened file.".into(),
        },
            ShapeDecl {
                name: "LibraryPhoto".into(),
                fields: vec![
                    field("id", identifier(), false, "Names the photo to `openPhoto`."),
                    field(
                        "takenAt",
                        milliseconds(),
                        true,
                        "Capture time in epoch milliseconds, if the library has one.",
                    ),
                ],
                doc: "A photo in the library. Its file is not read.".into(),
            },
            ShapeDecl {
                name: "PhotoLibrary".into(),
                fields: vec![
                    field(
                        "status",
                        TypeRef::Named {
                            name: "PhotoLibraryStatus".into(),
                        },
                        false,
                        "What the person lets the app read.",
                    ),
                    field(
                        "photos",
                        TypeRef::List {
                            item: Box::new(TypeRef::Named {
                                name: "LibraryPhoto".into(),
                            }),
                            max_len: Some(500),
                        },
                        false,
                        "The matching photos, newest first.",
                    ),
                ],
                doc: "The answer to one query.".into(),
            },
        ],
        enums: vec![
            EnumDecl {
                name: "MediaKind".into(),
                members: vec!["image".into(), "video".into()],
                doc: "Photo library media kind.".into(),
            },
            EnumDecl {
                name: "PhotoLibraryStatus".into(),
                members: ["granted", "limited", "denied", "prompt"].map(String::from).into(),
                doc: "The Permissions API's states, and `limited` for access to chosen photos."
                    .into(),
            },
        ],
        slices: vec![
            SliceDecl {
                name: PICKER.into(),
                link_unit: "exact_pkg_photos_picker".into(),
                shared_rust_core: Some("exact-pkg-photos".into()),
                host_services: vec!["image-handle".into()],
                grants: vec![],
                contributions: sources(
                    &[Target::Ios, Target::Macos],
                    &[
                        "swift/ExactPhotos.swift",
                        "swift/Module.swift",
                        "swift/PickerProvider.swift",
                    ],
                ),
                required_config_keys: vec![],
                doc: "Permissionless system Photo Picker and camera sheet.".into(),
            },
            SliceDecl {
                name: LIBRARY.into(),
                link_unit: "exact_pkg_photos_library".into(),
                shared_rust_core: Some("exact-pkg-photos".into()),
                host_services: vec!["image-handle".into()],
                grants: vec![GrantSpec::Capability {
                    name: "photos.library".into(),
                }],
                contributions: [
                    BundleContribution::InfoPlist {
                        key: "NSPhotoLibraryUsageDescription".into(),
                        value: "Find photos in your library.".into(),
                    },
                    BundleContribution::AndroidPermission {
                        name: READ_IMAGES.into(),
                    },
                ]
                .into_iter()
                .chain(sources(
                    &[Target::Ios],
                    &["swift/Library.swift", "swift/Module.swift"],
                ))
                .chain(sources(
                    &[Target::Android],
                    &[
                        "android/Library.kt",
                        "android/PhotoFiles.kt",
                        "android/PhotoSelection.kt",
                    ],
                ))
                .collect(),
                required_config_keys: vec![],
                doc: "Find photos in the library by capture time and open one.".into(),
            },
        ],
        providers: vec![ProviderDecl {
            name: "default".into(),
            default_for_targets: vec![Target::Ios, Target::Macos, Target::Android, Target::Web],
            targets: vec![
                TargetSupport {
                    target: Target::Ios,
                    supported: true,
                    min_os: None,
                    refusal_reason: None,
                    binding: Some("PHPickerAndPhotoKit".into()),
                    predicates: vec![],
                    receipt_class: ReceiptClass::Attended,
                },
                picker_only(
                    Target::Macos,
                    "PHPicker",
                    "macOS cannot run `queryLibrary` or `openPhoto`. Use `pickMedia` to open the photo picker.",
                    ReceiptClass::Attended,
                ),
                TargetSupport {
                    target: Target::Android,
                    supported: true,
                    min_os: None,
                    refusal_reason: None,
                    binding: Some("AndroidPhotoPickerAndMediaStore".into()),
                    predicates: vec![],
                    receipt_class: ReceiptClass::Attended,
                },
                picker_only(
                    Target::Web,
                    "WebFileInputPicker",
                    "The web cannot run `queryLibrary` or `openPhoto`. Use `pickMedia` to let the user choose photos or videos.",
                    ReceiptClass::Unattended,
                ),
                TargetSupport {
                    target: Target::Tvos,
                    supported: false,
                    min_os: None,
                    refusal_reason: Some("No local photo library on tvOS.".into()),
                    binding: None,
                    predicates: vec![],
                    receipt_class: ReceiptClass::Attended,
                },
                TargetSupport {
                    target: Target::Linux,
                    supported: false,
                    min_os: None,
                    refusal_reason: Some("Use documents file picker on Linux.".into()),
                    binding: None,
                    predicates: vec![],
                    receipt_class: ReceiptClass::Attended,
                },
                TargetSupport {
                    target: Target::Windows,
                    supported: false,
                    min_os: None,
                    refusal_reason: Some("Use documents file picker on Windows.".into()),
                    binding: None,
                    predicates: vec![],
                    receipt_class: ReceiptClass::Attended,
                },
            ],
            contributions: vec![],
            required_config_keys: vec![],
        }],
        operations: vec![
            OperationDecl {
                name: PICK_MEDIA.into(),
                slice: PICKER.into(),
                affinity: ExecutionAffinity::Main,
                sync_from_owner: false,
                args: vec![],
                result: TypeRef::List {
                    item: Box::new(TypeRef::Named {
                        name: "PhotoAsset".into(),
                    }),
                    max_len: Some(64),
                },
                errors: vec!["Cancelled".into()],
                resources: vec![ResourceKey::new(PACKAGE_ID, "picker-sheet")],
                coordinators: vec![],
                contention: ContentionPolicy::Busy,
                retain_lease_across_callbacks: false,
                callbacks: vec![],
                durable: None,
                grants: vec![],
                read_only: false,
                requires_user_activation: true,
                requires_foreground: true,
                doc: "Present permissionless OS photo and video picker.".into(),
            },
            library_operation(
                QUERY_LIBRARY,
                vec![
                    field("takenAfter", milliseconds(), true, "Earliest capture time, included."),
                    field("takenBefore", milliseconds(), true, "Latest capture time, excluded."),
                    field(
                        "limit",
                        TypeRef::Int {
                            min: Some(1),
                            max: Some(500),
                        },
                        true,
                        "Most photos to return. 50 without it.",
                    ),
                ],
                "PhotoLibrary",
                "Ask for access if needed, then list the newest matching photos.",
            ),
            library_operation(
                OPEN_PHOTO,
                vec![field("id", identifier(), false, "The `id` of a `LibraryPhoto`.")],
                "PhotoAsset",
                "Copy one photo of the library for this session.",
            ),
        ],
        published_values: vec![],
        streams: vec![],
        views: vec![],
        activation_roots: vec![],
    }
}

#[derive(Clone, Default)]
pub struct PhotosReducer;

impl L1Reducer for PhotosReducer {
    fn initial_state(&self) -> ReducerState {
        ReducerState {
            session: json!({}),
            durable: json!({ "assets": [{ "id": "asset-1", "kind": "image" }] }),
        }
    }

    fn step(
        &self,
        state: &ReducerState,
        input: &ReducerInput,
        _env: &StepEnv,
    ) -> (ReducerState, Vec<ReducerEffect>) {
        let next = state.clone();
        match input {
            ReducerInput::Call {
                request_id,
                operation,
                ..
            } => {
                let assets = &state.durable["assets"];
                let result = match operation.as_str() {
                    PICK_MEDIA => assets.clone(),
                    QUERY_LIBRARY => json!({
                        "status": "granted",
                        "photos": [{ "id": assets[0]["id"], "takenAt": null }],
                    }),
                    OPEN_PHOTO => assets[0].clone(),
                    _ => return (next, vec![]),
                };
                let reply = ReducerEffect::Reply {
                    request_id: *request_id,
                    result: Ok(result),
                };
                (next, vec![reply])
            }
            _ => (next, vec![]),
        }
    }
}
