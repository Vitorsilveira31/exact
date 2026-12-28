//! What a sound adds to a hybrid APK, and that no other APK has any of it (LLP 1096 D9).

use super::{check_host_library, HashMap, HybridTools, Result};
use exact_plan::Plan;

pub(crate) const LIB: &str = "lib/arm64-v8a/libexact_sound.so";
pub(crate) const CLASS: &str = "SoundOutput";
pub(crate) const METHODS: [&str; 8] = [
    "busy", "close", "dropped", "failed", "open", "send", "start", "stop",
];

pub(crate) fn check(
    plan: &Plan,
    entries: &HashMap<&str, &[u8]>,
    tools: &dyn HybridTools,
) -> Result<()> {
    let library = entries.get(LIB);
    if !exact_core_plan::sounds_required(plan) {
        reject_if!(library.is_some() => "APK without a sound has {LIB} (violates P9)");
        return Ok(());
    }
    let library = library.ok_or_else(|| format!("sounds need {LIB}; rebuild the APK"))?;
    check_host_library(LIB, &[(CLASS, &METHODS)], library, tools)?;
    for row in plan.sounds.iter() {
        let src = plan.str(row.src);
        let entry = format!(
            "assets/app_assets/{}",
            src.strip_prefix("assets/").unwrap_or(src)
        );
        reject_if!(!entries.contains_key(&*entry) => "sound {src} is not in the APK");
    }
    Ok(())
}
