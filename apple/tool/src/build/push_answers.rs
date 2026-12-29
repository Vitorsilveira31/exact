//! The buttons of a push, which native code answers with the app closed.
use super::*;

pub(super) fn link(
    manifest: &contract::Manifest,
    id: &str,
    registry: &mut String,
    sources: &mut Vec<PathBuf>,
) -> Result<()> {
    let_or_return!(Some(rows) = manifest.json.get("notification_actions") => Ok(()));
    let (origins, secrets) = manifest.push_answer_grants()?;
    let (rows, service) = (rows.to_string(), format!("{id}/exact.secrets"));
    *registry += &format!(
        "let exactPushAnswers = {rows:?}\nlet exactPushSender = \
         SealedRequest(origins: {origins:?}, secrets: {secrets:?}, service: {service:?})\n"
    );
    sources.push(root().join("modules/packages/notifications/swift/PushAnswer.swift"));
    sources.group("share", &["Send"]);
    Ok(())
}
