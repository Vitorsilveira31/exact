//! The package that an app is installed as.

use crate::Result;

/// Normalize a Contract `app.id` into an Android package name (matching `android/hybrid/build.sh`).
pub(crate) fn normalize_package(raw: &str) -> Result<String> {
    let folded = raw.trim().replace('-', "_");
    let allowed = |b: u8| b.is_ascii_alphanumeric() || matches!(b, b'.' | b'_');
    reject_if!(!folded.contains('.') || !folded.bytes().all(allowed) =>
        "invalid Android package identifier {raw:?}");
    Ok(folded)
}

pub(crate) fn hybrid_package(value: &serde_json::Value) -> Result<String> {
    if let Some(id) = value["host"]["android"]["applicationId"].as_str() {
        Ok(id.to_owned())
    } else if let Some(id) = value["app"]["id"].as_str().or(value["id"].as_str()) {
        normalize_package(id)
    } else {
        Ok("org.exact.app".to_owned())
    }
}

pub const SECRET_OWNER: &str = "exact:secrets needs an app identity, because Android keeps each secret under the app's package. Put `{ \"app\": { \"id\": \"com.example.app\", \"name\": \"Example\" } }` in app.json beside app.contract, with an id and a name of your own.";

/// The default package would let a second app replace the first and its secrets.
pub fn check_secret_owner(json: Option<&serde_json::Value>) -> Result<()> {
    let id = json.and_then(|value| {
        value
            .pointer("/host/android/applicationId")
            .or_else(|| value.pointer("/app/id"))
            .or_else(|| value.get("id"))
            .and_then(serde_json::Value::as_str)
    });
    if id.is_some_and(|id| !id.trim().is_empty()) {
        Ok(())
    } else {
        Err(SECRET_OWNER.into())
    }
}
