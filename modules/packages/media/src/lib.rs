//! `@exact/media`: Unified audio, video, and live camera capture session graph with
//! separate `audio`, `camera` and `video` capability slices
//! (LLP 1172.008.000 §3.5, `1172.008.000/closure-scoped-providers`).
//!
//! Audio-only capture links zero camera units and requires zero camera grants.
//! All durations are standardized to milliseconds, and embedded live viewfinder views
//! on Windows and Linux stay declared refusals gated on LLP 1185.003 E1.
#![forbid(unsafe_code)]

pub mod native;

#[cfg(test)]
mod tests;

use exact_module_doubles::{L1Reducer, ReducerEffect, ReducerInput, ReducerState, StepEnv};
use exact_module_schema::*;
use serde::{Deserialize, Serialize};
use serde_json::{json, Value as Json};

pub use exact_module_schema::local::media::{
    AUDIO, CAMERA, LEVEL, MUTE_VIDEO, PACKAGE_ID, PHOTO, PLAYBACK, PLAYBACK_LEVEL, START,
    START_VIDEO, STILL, STILL_PHOTO, STOP, STOP_VIDEO, VIDEO, VIEW,
};

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "kebab-case")]
pub enum AudioCodec {
    Rfc6716Voice,
    Aac,
    Pcm16,
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct RecordingOutput {
    pub container: String,
    pub duration_ms: u64,
    pub has_audio: bool,
    pub has_video: bool,
    pub fragmented_mp4: bool,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum MediaError {
    Destroyed,
    AlreadyRecording,
    NotRecording,
    InvalidConfig(String),
    Unavailable(String),
}

/// Session-scoped capture session supporting simultaneous audio+video, audio-only and
/// millisecond durations.
pub struct CaptureSession {
    destroyed: bool,
    recording: bool,
    has_audio: bool,
    has_video: bool,
    codec: AudioCodec,
    started_at_ms: u64,
}

impl CaptureSession {
    pub fn new() -> Self {
        Self {
            destroyed: false,
            recording: false,
            has_audio: false,
            has_video: false,
            codec: AudioCodec::Aac,
            started_at_ms: 0,
        }
    }

    pub fn start_recording(
        &mut self,
        has_audio: bool,
        has_video: bool,
        codec: AudioCodec,
        now_ms: u64,
    ) -> Result<(), MediaError> {
        if self.destroyed {
            return Err(MediaError::Destroyed);
        }
        if self.recording {
            return Err(MediaError::AlreadyRecording);
        }
        if !has_audio && !has_video {
            return Err(MediaError::InvalidConfig(
                "recording requires at least audio or video track".into(),
            ));
        }
        self.recording = true;
        self.has_audio = has_audio;
        self.has_video = has_video;
        self.codec = codec;
        self.started_at_ms = now_ms;
        Ok(())
    }

    pub fn stop_recording(&mut self, now_ms: u64) -> Result<RecordingOutput, MediaError> {
        if self.destroyed {
            return Err(MediaError::Destroyed);
        }
        if !self.recording {
            return Err(MediaError::NotRecording);
        }
        self.recording = false;
        Ok(RecordingOutput {
            container: "mp4".into(),
            duration_ms: now_ms.saturating_sub(self.started_at_ms),
            has_audio: self.has_audio,
            has_video: self.has_video,
            fragmented_mp4: true,
        })
    }

    pub fn destroy(&mut self) {
        self.destroyed = true;
        self.recording = false;
    }
}

fn option(name: &str, ty: TypeRef, doc: &str) -> FieldDecl {
    FieldDecl {
        name: name.into(),
        ty,
        optional: true,
        doc: doc.into(),
    }
}

/// The names of a camera track's constraints (W3C Media Capture and Streams), and the length.
fn video_options() -> Vec<FieldDecl> {
    let count = || TypeRef::Int {
        min: Some(1),
        max: None,
    };
    let facing = TypeRef::Named {
        name: "VideoFacingMode".into(),
    };
    let rate = TypeRef::Float {
        min: Some(1.0),
        max: None,
    };
    vec![
        option("facingMode", facing, "The camera, `user` by default."),
        option(
            "width",
            count(),
            "Pixels of the picture with the device on its side.",
        ),
        option(
            "height",
            count(),
            "Pixels of the picture with the device on its side.",
        ),
        option("frameRate", rate, "Frames per second."),
        option(
            "maxDuration",
            count(),
            "Milliseconds after which the recording ends, at most ten minutes.",
        ),
    ]
}

pub fn schema() -> ModuleSchema {
    let video_hint = format!(
        "Use {START_VIDEO} and {STOP_VIDEO} only in an iOS or Android app, and {MUTE_VIDEO} only in an iOS app."
    );
    let playback_hint = format!("Use {PLAYBACK_LEVEL} only in a web, iOS or Android app.");
    let still_hint =
        format!("Use {STILL_PHOTO} on Android or {PHOTO} for a preview frame on iOS or the web.");
    let no_capture = format!(
        "No camera or microphone capture on this host. Take photos on iOS, Android or the web. {playback_hint} {still_hint}"
    );
    let mut schema = ModuleSchema {
        package_id: PACKAGE_ID.into(),
        kind: ModuleKind::FirstParty,
        version: "0.1.0".into(),
        doc: "Unified audio, video, and live camera capture with separate audio, photo and movie link units."
            .into(),
        allowed_profiles: vec![],
        coordinators: vec![CoordinatorDecl {
            name: "audio-capture-session".into(),
            policy: CoordinatorPolicy::Share,
        }],
        shapes: vec![ShapeDecl {
            name: "RecordingOutput".into(),
            fields: vec![
                FieldDecl {
                    name: "durationMs".into(),
                    ty: TypeRef::Int {
                        min: Some(0),
                        max: None,
                    },
                    optional: false,
                    doc: "Total captured duration in milliseconds.".into(),
                },
                FieldDecl {
                    name: "fragmentedMp4".into(),
                    ty: TypeRef::Bool,
                    optional: false,
                    doc: "Whether crash-safe fragmented MP4 framing was written.".into(),
                },
                FieldDecl {
                    name: "path".into(),
                    ty: TypeRef::String {
                        max_bytes: Some(128),
                    },
                    optional: true,
                    doc: "Temporary app file until removal or session end.".into(),
                },
                option(
                    "width",
                    TypeRef::Int {
                        min: Some(1),
                        max: None,
                    },
                    "Width of the upright picture in pixels.",
                ),
                option(
                    "height",
                    TypeRef::Int {
                        min: Some(1),
                        max: None,
                    },
                    "Height of the upright picture in pixels.",
                ),
                option(
                    "frameRate",
                    TypeRef::Float {
                        min: Some(0.0),
                        max: None,
                    },
                    "Frames per second that the file holds.",
                ),
                option(
                    "size",
                    TypeRef::Int {
                        min: Some(1),
                        max: None,
                    },
                    "Bytes of the movie file.",
                ),
            ],
            doc: "Completed media recording.".into(),
        }],
        enums: vec![EnumDecl {
            name: "AudioCodec".into(),
            members: vec!["rfc6716-voice".into(), "aac".into(), "pcm16".into()],
            doc: "Audio recording codec.".into(),
        }, EnumDecl {
            name: "VideoFacingMode".into(),
            members: vec!["user".into(), "environment".into()],
            doc: "The direction that a camera faces.".into(),
        }, EnumDecl {
            name: "ViewfinderFit".into(),
            members: vec!["cover".into(), "contain".into()],
            doc: "Fill the view and crop the picture, or show all of it.".into(),
        }],
        slices: vec![
            SliceDecl {
                name: AUDIO.into(),
                link_unit: "exact_pkg_media_audio".into(),
                shared_rust_core: Some("exact-pkg-media".into()),
                host_services: vec![],
                grants: vec![GrantSpec::Capability {
                    name: "media.microphone".into(),
                }],
                contributions: vec![
                    BundleContribution::InfoPlist {
                        key: "NSMicrophoneUsageDescription".into(),
                        value: "Record audio.".into(),
                    },
                    BundleContribution::AndroidPermission {
                        name: "android.permission.RECORD_AUDIO".into(),
                    },
                ],
                required_config_keys: vec![],
                doc: "Audio recording (zero camera grants).".into(),
            },
            SliceDecl {
                name: CAMERA.into(),
                link_unit: "exact_pkg_media_camera".into(),
                shared_rust_core: Some("exact-pkg-media".into()),
                host_services: vec![],
                grants: vec![GrantSpec::Capability {
                    name: "media.camera".into(),
                }],
                contributions: vec![
                    BundleContribution::InfoPlist {
                        key: "NSCameraUsageDescription".into(),
                        value: "Capture photos and video.".into(),
                    },
                    BundleContribution::AndroidPermission {
                        name: "android.permission.CAMERA".into(),
                    },
                ],
                required_config_keys: vec![],
                doc: "Live camera viewfinder and still photos.".into(),
            },
            SliceDecl {
                name: PLAYBACK.into(),
                link_unit: "exact_pkg_media_playback".into(),
                shared_rust_core: None,
                host_services: vec![],
                grants: vec![],
                contributions: vec![],
                required_config_keys: vec![],
                doc: "The level of a playing `audio` (no microphone and no grant).".into(),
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
                    binding: Some("AVCaptureSession".into()),
                    predicates: vec![],
                    receipt_class: ReceiptClass::Attended,
                },
                TargetSupport {
                    target: Target::Macos,
                    supported: true,
                    min_os: None,
                    refusal_reason: None,
                    binding: Some("AVCaptureSession".into()),
                    predicates: vec![],
                    receipt_class: ReceiptClass::Attended,
                },
                TargetSupport {
                    target: Target::Android,
                    supported: true,
                    min_os: None,
                    refusal_reason: None,
                    binding: Some("CameraXRecorder".into()),
                    predicates: vec![],
                    receipt_class: ReceiptClass::Attended,
                },
                TargetSupport {
                    target: Target::Web,
                    supported: true,
                    min_os: None,
                    refusal_reason: None,
                    binding: Some("MediaRecorder".into()),
                    predicates: vec![],
                    receipt_class: ReceiptClass::Unattended,
                },
                TargetSupport {
                    target: Target::Windows,
                    supported: false,
                    min_os: None,
                    refusal_reason: Some(no_capture.clone()),
                    binding: None,
                    predicates: vec![],
                    receipt_class: ReceiptClass::Attended,
                },
                TargetSupport {
                    target: Target::Linux,
                    supported: false,
                    min_os: None,
                    refusal_reason: Some(no_capture.clone()),
                    binding: None,
                    predicates: vec![],
                    receipt_class: ReceiptClass::Attended,
                },
                TargetSupport {
                    target: Target::Tvos,
                    supported: false,
                    min_os: None,
                    refusal_reason: Some(no_capture),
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
                name: START.into(),
                slice: AUDIO.into(),
                affinity: ExecutionAffinity::Pool,
                sync_from_owner: false,
                args: vec![],
                result: TypeRef::Unit,
                errors: vec![
                    "AlreadyRecording".into(),
                    "PermissionDenied".into(),
                    "Unavailable".into(),
                ],
                resources: vec![ResourceKey::new(PACKAGE_ID, "microphone")],
                coordinators: vec!["audio-capture-session".into()],
                contention: ContentionPolicy::Busy,
                retain_lease_across_callbacks: false,
                callbacks: vec![],
                durable: None,
                grants: vec![GrantSpec::Capability {
                    name: "media.microphone".into(),
                }],
                read_only: false,
                requires_user_activation: false,
                requires_foreground: false,
                doc: "Start audio-only recording without touching camera slice.".into(),
            },
            OperationDecl {
                name: STOP.into(),
                slice: AUDIO.into(),
                affinity: ExecutionAffinity::Pool,
                sync_from_owner: false,
                args: vec![],
                result: TypeRef::Named {
                    name: "RecordingOutput".into(),
                },
                errors: vec![
                    "NotRecording".into(),
                    "DurationExceeded".into(),
                    "PayloadTooLarge".into(),
                    "RecordingFailed".into(),
                ],
                resources: vec![ResourceKey::new(PACKAGE_ID, "microphone")],
                coordinators: vec!["audio-capture-session".into()],
                contention: ContentionPolicy::Busy,
                retain_lease_across_callbacks: false,
                callbacks: vec![],
                durable: None,
                grants: vec![GrantSpec::Capability {
                    name: "media.microphone".into(),
                }],
                read_only: false,
                requires_user_activation: false,
                requires_foreground: false,
                doc: "Finish the recording and return its metadata and available app file.".into(),
            },
            OperationDecl {
                name: PHOTO.into(),
                slice: CAMERA.into(),
                affinity: ExecutionAffinity::Pool,
                sync_from_owner: false,
                args: vec![],
                result: TypeRef::String {
                    max_bytes: Some(1024),
                },
                errors: vec!["CameraUnavailable".into(), "PermissionDenied".into()],
                resources: vec![ResourceKey::new(PACKAGE_ID, "camera")],
                coordinators: vec![],
                contention: ContentionPolicy::Queue,
                retain_lease_across_callbacks: false,
                callbacks: vec![],
                durable: None,
                grants: vec![GrantSpec::Capability {
                    name: "media.camera".into(),
                }],
                read_only: false,
                requires_user_activation: false,
                requires_foreground: true,
                doc: "Capture a still photo from the live camera session.".into(),
            },
        ],
        published_values: vec![],
        streams: vec![
            StreamDecl {
                name: LEVEL.into(),
                slice: AUDIO.into(),
                args: vec![],
                item: TypeRef::Float {
                    min: Some(0.0),
                    max: Some(1.0),
                },
                contract: StreamContract::LatestValue { window_ms: 60 },
                grants: vec![GrantSpec::Capability {
                    name: "media.microphone".into(),
                }],
                doc: "Linear peak amplitude of the active recording, zero while idle.".into(),
            },
            StreamDecl {
                name: PLAYBACK_LEVEL.into(),
                slice: PLAYBACK.into(),
                args: vec![FieldDecl {
                    name: "id".into(),
                    ty: TypeRef::String {
                        max_bytes: Some(1024),
                    },
                    optional: false,
                    doc: "The `id` of an `audio`.".into(),
                }],
                item: TypeRef::Float {
                    min: Some(0.0),
                    max: Some(1.0),
                },
                contract: StreamContract::LatestValue { window_ms: 60 },
                grants: vec![],
                doc: "Linear peak amplitude of a playing `audio`, zero while it is silent.".into(),
            },
        ],
        views: vec![ViewDecl {
            name: VIEW.into(),
            slice: CAMERA.into(),
            props: vec![
                option("active", TypeRef::Bool, "Run the camera while visible."),
                option("facingMode", TypeRef::Named { name: "VideoFacingMode".into() }, "Use the back camera by default."),
                option("src", TypeRef::String { max_bytes: Some(1024) }, "Show the last photo. Clear it to discard the still."),
                option("object-fit", TypeRef::Named { name: "ViewfinderFit".into() }, "On the web, fill the view (cover) or show the whole picture (contain)."),
                option("zoom", TypeRef::Float { min: Some(1.0), max: Some(20.0) }, "On the web, magnify the preview and the photo. The default is 1."),
            ],
            commands: vec![],
            events: vec![ViewEventDecl {
                name: "unavailable".into(),
                payload: TypeRef::String { max_bytes: Some(32) },
                doc: "Why the view could not show a picture. The codes are denied, missing, busy, failed and expired.".into(),
            }],
            grants: vec![GrantSpec::Capability {
                name: "media.camera".into(),
            }],
            doc: "Live camera preview surface.".into(),
        }],
        activation_roots: vec![],
    };
    let mut video = schema.slice(AUDIO).unwrap().clone();
    video.name = VIDEO.into();
    video.link_unit = "exact_pkg_media_video".into();
    video.doc = "Camera and microphone recorded together on one capture clock.".into();
    let camera = schema.slice(CAMERA).unwrap();
    video.grants.extend(camera.grants.clone());
    video.contributions.extend(camera.contributions.clone());
    for (name, base, doc) in [
        (START_VIDEO, START, "Start a movie with microphone audio."),
        (
            STOP_VIDEO,
            STOP,
            "Finish both tracks and return the temporary MP4.",
        ),
        (
            MUTE_VIDEO,
            START,
            "Silence or restore microphone samples in the movie.",
        ),
    ] {
        let mut op = schema
            .operations
            .iter()
            .find(|o| o.name == base)
            .unwrap()
            .clone();
        op.name = name.into();
        op.slice = VIDEO.into();
        op.doc = doc.into();
        op.grants = video.grants.clone();
        op.resources
            .insert(0, ResourceKey::new(PACKAGE_ID, "camera"));
        op.requires_user_activation = name == START_VIDEO;
        op.requires_foreground = name == START_VIDEO;
        if name == START_VIDEO {
            op.args = video_options();
        }
        if name == MUTE_VIDEO {
            op.errors = vec!["NotRecording".into()];
            op.args.push(FieldDecl {
                name: "muted".into(),
                ty: TypeRef::Bool,
                optional: false,
                doc: "True for silence.".into(),
            });
        }
        schema.operations.push(op);
    }
    let mut still = schema.slice(CAMERA).unwrap().clone();
    still.name = STILL.into();
    still.link_unit = "exact_pkg_media_still".into();
    still.doc = "Android camera JPEG output.".into();
    still
        .contributions
        .retain(|c| matches!(c, BundleContribution::AndroidPermission { .. }));
    let mut capture = schema
        .operations
        .iter()
        .find(|op| op.name == PHOTO)
        .unwrap()
        .clone();
    capture.name = STILL_PHOTO.into();
    capture.slice = STILL.into();
    capture.doc = "Capture an oriented JPEG from the active Viewfinder. The app:/tmp path lasts until retake or dismissal.".into();
    schema.operations.push(capture);
    schema.slices.push(still);
    for target in &mut schema.providers[0].targets {
        if !target.supported || target.target == Target::Android {
            continue;
        }
        let mut served = vec![AUDIO.into()];
        let mut hint = still_hint.clone();
        if matches!(target.target, Target::Web | Target::Ios) {
            served.extend([CAMERA.into(), PLAYBACK.into()]);
            if target.target == Target::Ios {
                served.push(VIDEO.into());
            } else {
                hint = format!("{video_hint} {hint}");
            }
        } else {
            hint = format!(
                "{video_hint} {hint} {playback_hint} Use Viewfinder with takePhoto on iOS, Android or the web."
            );
        }
        target.predicates.push(SupportPredicate {
            field: SLICE_PREDICATE.into(),
            allowed_values: served,
        });
        target.refusal_reason = Some(hint);
    }
    schema.slices.push(video);
    schema
}

#[derive(Clone, Default)]
pub struct MediaReducer;

impl L1Reducer for MediaReducer {
    fn initial_state(&self) -> ReducerState {
        ReducerState {
            session: json!({
                "recording": false,
            }),
            durable: json!({}),
        }
    }

    fn step(
        &self,
        state: &ReducerState,
        input: &ReducerInput,
        env: &StepEnv,
    ) -> (ReducerState, Vec<ReducerEffect>) {
        let mut next = state.clone();
        match input {
            ReducerInput::Call {
                request_id,
                operation,
                ..
            } if operation == START || operation == START_VIDEO => {
                let result = if next.session["recording"] == json!(true) {
                    Err("AlreadyRecording".to_string())
                } else {
                    next.session["recording"] = json!(true);
                    next.session["video"] = json!(operation == START_VIDEO);
                    next.session["muted"] = json!(false);
                    next.session["startedAtMs"] = json!(env.now_ms);
                    next.session["recordedBoxes"] = Json::Null;
                    next.session[LEVEL] = json!(0.0);
                    Ok(Json::Null)
                };
                (
                    next,
                    vec![ReducerEffect::Reply {
                        request_id: *request_id,
                        result,
                    }],
                )
            }
            ReducerInput::Call {
                request_id,
                operation,
                ..
            } if operation == STOP || operation == STOP_VIDEO => {
                let result = if next.session["recording"] == true
                    && next.session["video"] == (operation == STOP_VIDEO)
                {
                    let started = next.session["startedAtMs"].as_u64().unwrap_or(env.now_ms);
                    let duration = env.now_ms.saturating_sub(started);
                    next.session["recording"] = json!(false);
                    // Fragmented framing is a `moof` box among the recorded file's top-level
                    // boxes, as every target's adapter reads them.
                    let fragmented = next.session["recordedBoxes"]
                        .as_array()
                        .is_some_and(|boxes| boxes.iter().any(|b| b == "moof"));
                    let limit = crate::native::MAX_RECORDING_DURATION_MS;
                    if (env.target == Target::Web || operation == STOP_VIDEO) && duration > limit {
                        Err("DurationExceeded".into())
                    } else {
                        let mut output = json!({
                            "durationMs": duration.min(limit),
                            "fragmentedMp4": fragmented,
                        });
                        if operation == STOP_VIDEO {
                            output["path"] = json!(format!("app:/tmp/{request_id}.mp4"));
                        } else if env.target == Target::Web {
                            output["path"] = json!(format!("app:/tmp/{request_id}"));
                        }
                        Ok(output)
                    }
                } else {
                    Err("NotRecording".to_string())
                };
                (
                    next,
                    vec![ReducerEffect::Reply {
                        request_id: *request_id,
                        result,
                    }],
                )
            }
            ReducerInput::Call {
                request_id,
                operation,
                args,
            } if operation == MUTE_VIDEO => {
                let result = if next.session["recording"] == true && next.session["video"] == true {
                    match args.get("muted").and_then(Json::as_bool) {
                        Some(muted) => {
                            next.session["muted"] = json!(muted);
                            Ok(Json::Null)
                        }
                        None => Err("InvalidArgument".into()),
                    }
                } else {
                    Err("NotRecording".into())
                };
                (
                    next,
                    vec![ReducerEffect::Reply {
                        request_id: *request_id,
                        result,
                    }],
                )
            }
            ReducerInput::Call {
                request_id,
                operation,
                ..
            } if matches!(operation.as_str(), PHOTO | STILL_PHOTO) => (
                next,
                vec![ReducerEffect::Reply {
                    request_id: *request_id,
                    result: Ok(json!(if operation == STILL_PHOTO {
                        "app:/tmp/photo.jpg"
                    } else {
                        "doc:/1/photo.jpg"
                    })),
                }],
            ),
            // The top-level box types of the file the platform recorder wrote, observed as the
            // recording stops.
            ReducerInput::Stimulus { kind, payload } if kind == "recordedBoxes" => {
                next.session["recordedBoxes"] = payload["boxes"].clone();
                (next, vec![])
            }
            ReducerInput::Stimulus { kind, payload } if kind == "audioPeak" => {
                // The level belongs to voice notes. A movie has its own capture session.
                if next.session["recording"] == true && next.session["video"] != true {
                    let peak = payload["peak_permille"].as_u64().unwrap_or(0);
                    next.session[LEVEL] = json!(peak.min(1000) as f64 / 1000.0);
                }
                (next, vec![])
            }
            ReducerInput::StreamTick { stream_name } if stream_name == LEVEL => {
                let item = if next.session["recording"] == true {
                    next.session[LEVEL].clone()
                } else {
                    json!(0.0)
                };
                (
                    next,
                    vec![ReducerEffect::EmitStream {
                        stream_name: LEVEL.into(),
                        item,
                    }],
                )
            }
            _ => (next, vec![]),
        }
    }
}
