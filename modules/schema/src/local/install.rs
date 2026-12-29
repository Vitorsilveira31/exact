//! Sources copied into the app by the module installer.
pub fn files(name: &str) -> Result<Vec<(String, String)>, String> {
    macro_rules! apple {
        ($name:literal) => {
            vec![
                (
                    "module.contract".into(),
                    include_str!(concat!("install/", $name, "/module.contract")).into(),
                ),
                (
                    "apple/Provider.swift".into(),
                    include_str!(concat!("install/", $name, "/Provider.swift")).into(),
                ),
            ]
        };
    }
    macro_rules! windows {
        ($name:literal) => {
            vec![
                (
                    "module.contract".into(),
                    include_str!(concat!("install/", $name, "/module.contract")).into(),
                ),
                (
                    "windows/lib.rs".into(),
                    include_str!(concat!("install/", $name, "/lib.rs")).into(),
                ),
            ]
        };
    }
    Ok(match name {
        "audio" => vec![
            ("module.contract".into(), include_str!("install/audio/module.contract").into()),
            ("apple/Provider.swift".into(), include_str!("install/audio/Provider.swift").into()),
            ("android/Audio.kt".into(), include_str!("install/audio/Audio.kt").into()),
            ("web/index.mjs".into(), include_str!("install/audio/index.mjs").into()),
        ],
        "gallery" => vec![
            ("module.contract".into(), include_str!("install/gallery/module.contract").into()),
            ("ios/Provider.swift".into(), include_str!("install/gallery/Provider.swift").into()),
            ("android/Gallery.kt".into(), include_str!("install/gallery/Gallery.kt").into()),
        ],
        "scenes" => vec![
            ("module.contract".into(), include_str!("install/scenes/module.contract").into()),
            ("ios/Provider.swift".into(), include_str!("install/scenes/Provider.swift").into()),
        ],
        "gamepad" => vec![
            ("module.contract".into(), include_str!("install/gamepad/module.contract").into()),
            ("apple/Provider.swift".into(), concat!(
                include_str!("../../../../apple/keyboard/PadInputs.swift"),
                include_str!("install/gamepad/Provider.swift")
            ).into()),
            ("web/index.mjs".into(), concat!(
                include_str!("../../../../web/src/pad-names.js"),
                include_str!("install/gamepad/index.mjs")
            ).into()),
        ],
        "live-text" => {
            let mut files = apple!("live-text");
            files.push((
                "apple/ExactAppFiles.swift".into(),
                include_str!("../../../../apple/image-pipeline/ExactAppFiles.swift").into(),
            ));
            files
        }
        "midi" => vec![
            ("module.contract".into(), include_str!("install/midi/module.contract").into()),
            ("ios/Provider.swift".into(), include_str!("install/midi/Provider.swift").into()),
            ("android/Midi.kt".into(), include_str!("install/midi/Midi.kt").into()),
            ("web/index.mjs".into(), include_str!("install/midi/index.mjs").into()),
        ],
        "microphone" => vec![
            ("module.contract".into(), include_str!("install/microphone/module.contract").into()),
            (
                "android/AndroidManifest.xml".into(),
                include_str!("install/microphone/AndroidManifest.xml").into(),
            ),
            ("apple/Provider.swift".into(), include_str!("install/microphone/Provider.swift").into()),
            ("android/Microphone.kt".into(), include_str!("install/microphone/Microphone.kt").into()),
            ("web/index.mjs".into(), include_str!("install/microphone/index.mjs").into()),
        ],
        "storage" => {
            let mut files = apple!("storage");
            files.push((
                "apple/Files.swift".into(),
                include_str!("install/storage/Files.swift").into(),
            ));
            files.push((
                "android/Storage.kt".into(),
                include_str!("install/storage/Storage.kt").into(),
            ));
            files
        }
        "window-resize" => apple!("window-resize"),
        "contacts" => apple!("contacts"),
        "desktop-accessibility" => vec![
            (
                "module.contract".into(),
                include_str!("install/desktop-accessibility/module.contract").into(),
            ),
            (
                "macos/Provider.swift".into(),
                include_str!("install/desktop-accessibility/Provider.swift").into(),
            ),
        ],
        "desktop-window" => vec![
            (
                "module.contract".into(),
                include_str!("install/desktop-window/module.contract").into(),
            ),
            (
                "macos/Provider.swift".into(),
                include_str!("install/desktop-window/Provider.swift").into(),
            ),
            (
                "windows/lib.rs".into(),
                include_str!("install/desktop-window/lib.rs").into(),
            ),
        ],
        "documents" => vec![
            (
                "module.contract".into(),
                include_str!("install/documents/module.contract").into(),
            ),
            (
                TEXT_DOCUMENTS.into(),
                include_str!("install/documents/TextDocuments.swift").into(),
            ),
            (
                "android/Documents.kt".into(),
                include_str!("install/documents/Documents.kt").into(),
            ),
        ],
        "global-shortcuts" => windows!("global-shortcuts"),
        "maps" => vec![
            (
                "module.contract".into(),
                include_str!("install/maps/module.contract").into(),
            ),
            (
                "package.json".into(),
                include_str!("install/maps/package.json").into(),
            ),
            (
                "web/index.mjs".into(),
                include_str!("install/maps/index.mjs").into(),
            ),
        ],
        "process" => vec![
            (
                "module.contract".into(),
                include_str!("install/process/module.contract").into(),
            ),
            (
                "rust/lib.rs".into(),
                include_str!("install/process/lib.rs").into(),
            ),
        ],
        "reading-editor" => vec![
            (
                "module.contract".into(),
                include_str!("install/reading-editor/module.contract").into(),
            ),
            (
                "ios/ReadingDocument.swift".into(),
                include_str!("install/reading-editor/ios/ReadingDocument.swift").into(),
            ),
            (
                "ios/ReadingEditor.swift".into(),
                include_str!("install/reading-editor/ios/ReadingEditor.swift").into(),
            ),
        ],
        "reading-text" => vec![
            (
                "apple/Reading.swift".into(),
                include_str!("install/reading-text/Reading.swift").into(),
            ),
            (
                "ios/ReadingView.swift".into(),
                include_str!("install/reading-text/ios/ReadingView.swift").into(),
            ),
            (
                "macos/ReadingView.swift".into(),
                include_str!("install/reading-text/macos/ReadingView.swift").into(),
            ),
            (
                "module.contract".into(),
                include_str!("install/reading-text/module.contract").into(),
            ),
            (
                "web/index.mjs".into(),
                include_str!("install/reading-text/index.mjs").into(),
            ),
        ],
        "reminders" => apple!("reminders"),
        "scanner" => apple!("scanner"),
        "screen-capture" => windows!("screen-capture"),
        "shortcut-holds" => vec![
            ("module.contract".into(), include_str!("install/shortcut-holds/module.contract").into()),
            ("macos/Provider.swift".into(), include_str!("install/shortcut-holds/Provider.swift").into()),
        ],
        "system-audio" => vec![
            ("module.contract".into(), include_str!("install/system-audio/module.contract").into()),
            ("macos/Provider.swift".into(), include_str!("install/system-audio/Provider.swift").into()),
        ],
        "speech" => apple!("speech"),
        "speech-synthesis" => {
            let mut files = apple!("speech-synthesis");
            files.extend([
                (
                    "android/Speech.kt".into(),
                    include_str!("install/speech-synthesis/Speech.kt").into(),
                ),
                (
                    "android/AndroidManifest.xml".into(),
                    include_str!("install/speech-synthesis/AndroidManifest.xml").into(),
                ),
                (
                    "web/index.mjs".into(),
                    include_str!("install/speech-synthesis/index.mjs").into(),
                ),
            ]);
            files
        }
        "camera" => {
            let mut files = apple!("camera");
            files.extend([
                ("apple/Preview.swift".into(), include_str!("install/camera/Preview.swift").into()),
                ("apple/Capture.swift".into(), include_str!("install/camera/Capture.swift").into()),
                ("android/Camera.kt".into(), include_str!("install/camera/Camera.kt").into()),
                ("android/Preview.kt".into(), include_str!("install/camera/Preview.kt").into()),
                ("android/Capture.kt".into(), include_str!("install/camera/Capture.kt").into()),
                ("android/AndroidManifest.xml".into(), include_str!("install/camera/AndroidManifest.xml").into()),
                ("web/index.mjs".into(), include_str!("install/camera/index.mjs").into()),
            ]);
            files
        }
        "window-capture" => vec![
            ("module.contract".into(), include_str!("install/window-capture/module.contract").into()),
            ("macos/Provider.swift".into(), include_str!("install/window-capture/Provider.swift").into()),
            ("macos/Frame.swift".into(), include_str!("install/window-capture/Frame.swift").into()),
            ("macos/Audio.swift.in".into(), include_str!("install/window-capture/Audio.swift").into()),
            ("macos/Encoder.swift.in".into(), include_str!("install/window-capture/Encoder.swift").into()),
            ("rust/Cargo.toml".into(), include_str!("install/window-capture/Cargo.toml.in").into()),
            ("rust/Cargo.lock".into(), include_str!("install/window-capture/Cargo.lock").into()),
            ("rust/lib.rs".into(), include_str!("install/window-capture/lib.rs").into()),
            ("rust/session.rs".into(), include_str!("install/window-capture/session.rs").into()),
            ("rust/picker.rs".into(), include_str!("install/window-capture/picker.rs").into()),
            ("rust/frame.rs".into(), include_str!("install/window-capture/frame.rs").into()),
            ("rust/audio.rs".into(), include_str!("install/window-capture/audio.rs").into()),
            ("rust/packet.rs".into(), include_str!("install/window-capture/packet.rs").into()),
            ("rust/encoder.rs".into(), include_str!("install/window-capture/encoder.rs").into()),
            ("rust/encoding.rs".into(), include_str!("install/window-capture/encoding.rs").into()),
            ("rust/nv12.rs".into(), include_str!("install/window-capture/nv12.rs").into()),
            ("rust/queue.rs".into(), include_str!("install/window-capture/queue.rs").into()),
            ("rust/source.rs".into(), include_str!("install/window-capture/source.rs").into()),
        ],
        _ => {
            return Err(
                "Choose audio, camera, contacts, desktop-accessibility, desktop-window, documents, gallery, gamepad, global-shortcuts, group-storage, live-text, login-item, maps, microphone, midi, process, reading-editor, reading-text, reminders, scanner, scenes, screen-capture, shortcut-holds, speech, speech-synthesis, storage, system-audio, window-capture or window-resize."
                    .into(),
            )
        }
    })
}

/// A new package has one working call on each target.
pub fn starter(name: &str) -> Vec<(String, String)> {
    let class = crate::codegen::pascal_slug(name);
    let swift = format!(
        r#"import ExactAppModules
import struct ExactModules.CallContext
import enum ExactModules.ModuleCallError

final class {class}Module: ExactModule {{
    func read(context: CallContext, args: Local{class}_ReadArgs) async throws -> String {{
        "ready"
    }}
}}
"#
    );
    let kotlin = format!(
        r#"package {}

import exact.android.ExactModule
import exact.android.ExactModuleContext

fun exactModule(context: ExactModuleContext): ExactModule = object : ExactModule(context) {{}}

suspend fun read(context: ExactModuleContext): String = "ready"
"#,
        super::kotlin_package(name)
    );
    vec![
        (
            "module.contract".to_string(),
            "module:\n  async read() -> string\n".into(),
        ),
        (
            "web/index.mjs".to_string(),
            "export async function read() { return \"ready\" }\n".into(),
        ),
        (format!("ios/{class}.swift"), swift.clone()),
        (format!("macos/{class}.swift"), swift),
        (format!("android/{class}.kt"), kotlin),
    ]
}

pub(super) fn group_id(grant: &str) -> Option<&str> {
    let id = grant.strip_prefix("group:")?.strip_suffix('/')?;
    let (prefix, suffix) = id.split_once('.')?;
    if prefix != "group"
        && !(prefix.len() == 10
            && prefix
                .bytes()
                .all(|b| b.is_ascii_uppercase() || b.is_ascii_digit()))
    {
        return None;
    }
    let mut parts = suffix.split('.');
    parts
        .all(|part| {
            !part.is_empty() && part.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'-')
        })
        .then_some(id)
}

pub fn group_files(manifest: &serde_json::Value) -> Result<Vec<(String, String)>, String> {
    let mut grants = super::grant_lines(manifest).filter(|s| s.starts_with("group:"));
    let Some(id) = grants
        .next()
        .and_then(group_id)
        .filter(|_| grants.next().is_none())
    else {
        return Err("Add one App Group root to app.json grants, for example \"group:group.org.example.shared/\".".into());
    };
    Ok([
        (
            "macos/Provider.swift",
            include_str!("install/group-storage/Provider.swift"),
        ),
        (
            "macos/Files.swift",
            include_str!("install/group-storage/Files.swift"),
        ),
        (
            "module.contract",
            include_str!("install/group-storage/module.contract"),
        ),
        (
            "ios/Provider.swift",
            include_str!("install/group-storage/Provider.swift"),
        ),
        (
            "ios/Files.swift",
            include_str!("install/group-storage/Files.swift"),
        ),
    ]
    .into_iter()
    .map(|(path, source)| (path.into(), source.replace("GROUP_ID", id)))
    .collect())
}

const TEXT_DOCUMENTS: &str = "apple/TextDocuments.swift";
const TEXT_CALLS: [&str; 3] = ["openDocuments", "readText", "writeText"];

/// Keeping apple/TextDocuments.swift selects the three text calls, even after local edits.
fn text_only(schema: &crate::ModuleSchema, target: crate::Target) -> bool {
    schema.package_id == "local/documents"
        && schema.slices[0]
            .adapter_sources(target)
            .is_some_and(|files| files.iter().any(|path| path == TEXT_DOCUMENTS))
}

/// The adapter and the release record must agree on which calls the provider implements.
pub(super) fn document_provider(schema: &mut crate::ModuleSchema, target: crate::Target) {
    if text_only(schema, target) {
        schema
            .operations
            .retain(|op| TEXT_CALLS.contains(&op.name.as_str()));
        schema.streams.clear();
    }
}

/// Keep the full interface for Contract so an app can use folders on Android.
pub(super) fn document_declaration(schema: &mut crate::ModuleSchema) {
    use crate::{SupportPredicate, Target, SLICE_PREDICATE};
    if schema.package_id != "local/documents" {
        return;
    }
    let mut restricted = false;
    for host in [Target::Ios, Target::Macos] {
        if !text_only(schema, host) {
            continue;
        }
        let row = schema.providers[0]
            .targets
            .iter_mut()
            .find(|t| t.target == host)
            .unwrap();
        row.predicates.push(SupportPredicate {
            field: SLICE_PREDICATE.into(),
            allowed_values: vec!["core".into()],
        });
        row.refusal_reason = Some(format!(
            "Use {} for text files. The other document calls require Android.",
            TEXT_CALLS.join(", ")
        ));
        restricted = true;
    }
    if restricted {
        let mut extra = schema.slices[0].clone();
        extra.name = "android".into();
        extra.link_unit.push_str("_android");
        extra.contributions.clear();
        for op in &mut schema.operations {
            if !TEXT_CALLS.contains(&op.name.as_str()) {
                op.slice.clone_from(&extra.name);
            }
        }
        for stream in &mut schema.streams {
            stream.slice.clone_from(&extra.name);
        }
        schema.slices.push(extra);
    }
}
