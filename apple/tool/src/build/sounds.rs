//! Link the player of an app's declared sounds (LLP 1096 D8).

use super::core_product::Selected;
use exact_plan::Plan;
use std::{
    fmt::Write,
    path::{Path, PathBuf},
};

/// The player's sources, which both Apple hosts compile.
pub const SOURCES: [&str; 2] = [
    "apple/sound/SoundPlayer.swift",
    "apple/sound/SoundCommands.swift",
];

impl Selected {
    pub(super) fn link_sounds(
        &self,
        prefix: &str,
        plan: &Plan,
        manifest: &serde_json::Value,
        header: &mut String,
        registry: &mut String,
        sources: &mut Vec<PathBuf>,
    ) {
        let playback = self.config.playback;
        let player = playback.audio || playback.now_playing();
        return_if!(!self.config.sounds && !player);
        if self.config.sounds {
            register(prefix, &files(plan), header, registry);
            sources.extend(SOURCES.map(|file| crate::root().join(file)));
        }
        if !player && plan.sounds.is_empty() {
            registry.push_str(BUNDLED_SESSION);
        } else {
            registry.push_str(&session(manifest["audio_session"].as_str()));
        }
        registry.push_str(include_str!("../../../sound/AudioSession.swift"));
    }
}

/// A short sound defaults to ambient. An audio element leaves the session alone without a key.
pub fn session(choice: Option<&str>) -> String {
    format!(
        "let configureAudioSession = {}\nlet soundSession = (playback: {}, mixes: {})\n",
        choice.is_some(),
        matches!(choice, Some("playback" | "playback-mix")),
        choice == Some("playback-mix")
    )
}

/// The shared host reads the choice of the app that it opens.
const BUNDLED_SESSION: &str = r#"let soundSession: (playback: Bool, mixes: Bool) = {
  let name = Bundle.main.url(forResource: "audio_session", withExtension: nil)
    .flatMap { try? String(contentsOf: $0, encoding: .utf8) } ?? ""
  return (name.hasPrefix("playback"), name == "playback-mix")
}()
"#;

/// What the shared host's player reads beside the plan.
pub(super) fn stage(bundle: &Path, plan: &Plan, manifest: &serde_json::Value) -> crate::Result<()> {
    return_if!(plan.sounds.is_empty() => Ok(()));
    let session = manifest["audio_session"].as_str().unwrap_or("ambient");
    std::fs::write(bundle.join("audio_session"), session)?;
    std::fs::write(
        bundle.join("sounds.json"),
        serde_json::to_vec(&files(plan))?,
    )?;
    Ok(())
}

/// The declared files, which the player decodes after the first frame.
pub fn files(plan: &Plan) -> Vec<String> {
    let sounds = plan.sounds.iter();
    sounds.map(|s| plan.str(s.src).to_owned()).collect()
}

pub fn register(prefix: &str, files: &[String], header: &mut String, registry: &mut String) {
    header.push_str(
        "typedef struct { uint64_t id; double at, gain, rate, pan, ramp; const uint8_t *text; size_t text_len; uint32_t kind; } ExactSoundRecord;\n",
    );
    writeln!(
        header,
        "void {prefix}take_sounds(void *, void *, void (*)(void *, const ExactSoundRecord *));"
    )
    .unwrap();
    writeln!(registry, "let takeSounds = {prefix}take_sounds").unwrap();
    // A shared development host reads the names beside the plan that it opens.
    let bundled = r#"Bundle.main.url(forResource: "sounds", withExtension: "json")
  .flatMap { try? JSONDecoder().decode([String].self, from: Data(contentsOf: $0)) } ?? []"#;
    let files = match files {
        [] => bundled.into(),
        files => format!("{files:?}"),
    };
    writeln!(registry, "let soundFiles: [String] = {files}").unwrap();
}

#[cfg(test)]
#[path = "sounds_tests.rs"]
mod tests;
