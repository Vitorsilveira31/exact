//! The recorders and the playback level of `@exact/media`. An app gets the sources of what it calls.

use super::{bindings, slice_of, write, Result, INVOKE, RUNTIME};
use exact_module_schema::local::media::{
    AUDIO, CAMERA, PHOTO, PLAYBACK, PLAYBACK_LEVEL, START, START_VIDEO, STILL, STILL_PHOTO, VIDEO,
};
use exact_module_schema::{codegen::generate_kotlin_package, ModuleSchema};
use std::path::Path;

const KOTLIN_PACKAGE: &str = "exact.modules.exact_media";

macro_rules! source {
    ($name:literal) => {
        (
            $name,
            include_str!(concat!(
                "../../../../modules/packages/media/android/",
                $name
            )),
        )
    };
}

/// What the generated entry holds for this package.
#[derive(Default)]
pub(super) struct Staged {
    pub calls: String,
    pub presentations: String,
    pub held: String,
    pub closes: Vec<&'static str>,
    pub camera: bool,
    pub sources: usize,
}

pub(super) fn stage(
    id: &str,
    schema: &ModuleSchema,
    permissions: &[String],
    dir: &Path,
) -> Result<Staged> {
    let mut staged = Staged::default();
    let mut add = |name: &str, text: &str| {
        staged.sources += 1;
        write(dir, name, text)
    };
    let mut targets = Vec::new();
    let (mut open, mut close) = (String::new(), "");
    if schema.slice(CAMERA).is_some() {
        staged.camera = true;
        let mut photo = slice_of(schema, CAMERA);
        photo.shapes.clear();
        let mut condition = format!("operation == \"{PHOTO}\"");
        let preview = if schema.slice(STILL).is_some() {
            let (name, text) = source!("StillPhoto.kt");
            add(name, text)?;
            photo.operations.extend(slice_of(schema, STILL).operations);
            condition.push_str(&format!(" || operation == \"{STILL_PHOTO}\""));
            "StillPreview"
        } else {
            "Preview"
        };
        let (name, text) = source!("Viewfinder.kt");
        add(name, text)?;
        let package = "exact.modules.exact_media.photo";
        let mut binding = bindings(&photo, package, None)?.ok_or("Missing photo operation")?;
        if schema.slice(VIDEO).is_some() {
            let (name, text) = source!("MoviePreview.kt");
            add(name, text)?;
        } else {
            binding.push_str("\ninternal typealias Shutter = CameraShutter\n");
        }
        binding.push_str(&format!("\ninternal typealias LivePreview = {preview}\n"));
        add("PhotoBindings.kt", &binding)?;
        targets.push((condition, package));
    }
    if schema.slice(PLAYBACK).is_some() {
        let mut level = slice_of(schema, PLAYBACK);
        level.shapes.clear();
        let (name, text) = source!("PlaybackLevel.kt");
        add(name, text)?;
        let bindings = bindings(&level, KOTLIN_PACKAGE, None)?.ok_or("Missing playback stream")?;
        add("PlaybackBindings.kt", &bindings)?;
        targets.push((format!("operation == \"{PLAYBACK_LEVEL}\""), KOTLIN_PACKAGE));
    }
    let recorders: Vec<_> = [VIDEO, AUDIO]
        .into_iter()
        .filter(|name| schema.slice(name).is_some())
        .collect();
    if !recorders.is_empty() {
        for file in generate_kotlin_package(schema, &recorders)? {
            let (_, name) = file
                .relative_path
                .rsplit_once('/')
                .ok_or("missing Kotlin file name")?;
            add(name, &file.content)?;
        }
        add("ModuleRuntime.kt", RUNTIME)?;
    }
    if recorders.len() == 2 {
        // Each start runs on the main thread, so the other cannot begin in between.
        (open, close) = (format!("{{ check(!(if (operation == \"{START}\") camera.busy else operation == \"{START_VIDEO}\" && recorder.busy)) {{ \"AlreadyRecording: stop the current recording first\" }}; "), " }");
    }
    for slice in recorders {
        let part = slice_of(schema, slice);
        let (field, class, start, sources) = if slice == VIDEO {
            staged.camera = true;
            let sources = vec![source!("VideoProvider.kt"), source!("MovieTake.kt")];
            ("camera", "VideoProvider", START_VIDEO, sources)
        } else {
            let mut sources = vec![source!("ExactMedia.kt"), source!("RecordingProvider.kt")];
            let mut class = "RecordingProvider";
            if !part.streams.is_empty() {
                sources.push(source!("RecordingLevel.kt"));
                class = "MeteredRecordingProvider";
            }
            ("recorder", class, START, sources)
        };
        for (name, text) in sources {
            add(name, text)?;
        }
        let bindings = bindings(&part, "exact.android.app", Some((KOTLIN_PACKAGE, class)))?
            .ok_or("Missing recording operations")?;
        add(&format!("{class}Bindings.kt"), &bindings)?;
        let preview = if slice == VIDEO && schema.slice(CAMERA).is_some() {
            "{ context, lost -> exact.modules.exact_media.photo.borrowCamera(context, lost) }"
        } else {
            ""
        };
        staged.held.push_str(&format!(
            "    private val {field} = {KOTLIN_PACKAGE}.{class}({preview})\n"
        ));
        staged.closes.push(if slice == VIDEO {
            "camera.close()"
        } else {
            "recorder.close()"
        });
        let asked = super::kotlin_literals(
            permissions
                .iter()
                .filter(|name| slice == VIDEO || !name.ends_with(".CAMERA")),
        )?;
        staged
            .presentations
            .push_str(&format!("        \"{id}/{start}\" -> setOf({asked})\n"));
        targets.push(("operation.endsWith(\"VideoRecording\")".into(), field));
    }
    let (_, last) = targets.pop().ok_or("Missing media operations")?;
    let mut call = format!("        \"{id}\" -> {open}");
    for (chosen, target) in targets {
        call.push_str(&format!("if ({chosen}) {target}.{INVOKE} else "));
    }
    staged.calls = format!("{call}{last}.{INVOKE}{close}\n");
    Ok(staged)
}
