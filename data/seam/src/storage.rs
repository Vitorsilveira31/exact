//! Storage requests for a source's [`Answer::Later`](crate::Answer), and what comes back to its
//! [`parse`](crate::DataSource::parse).
use crate::{DataError, Outcome, Request};
use serde_json::{json, Map, Value};

/// In a failed reply, says that the file or folder does not exist.
pub const MISSING: &str = "missing";

/// Ask for one storage operation, such as `fs.readFile` with `[("path", "app:/data/notes.txt")]`.
/// The host checks the app's grants before it does anything.
pub fn request(op: &str, args: &[(&str, &str)]) -> Request {
    let args: Map<_, _> = args
        .iter()
        .map(|(name, value)| (name.to_string(), json!(value)))
        .collect();
    let body = json!({ "op": op, "args": args });
    Request::storage(body.to_string().into_bytes())
}

/// The result of the operation, or why the host refused it or it failed.
pub fn response(outcome: Outcome) -> Result<Value, DataError> {
    succeeded(replied(outcome)?)
}

fn succeeded(value: Value) -> Result<Value, DataError> {
    match value.get("error").and_then(Value::as_str) {
        Some(why) => Err(DataError::Unavailable(why.into())),
        None => Ok(value),
    }
}

/// The bytes that `fs.readFile` read, or nothing if there is no such file.
pub fn file(outcome: Outcome) -> Result<Option<Vec<u8>>, DataError> {
    let value = replied(outcome)?;
    if value.get(MISSING).is_some() {
        return Ok(None);
    }
    let value = succeeded(value)?;
    let bytes = value["base64"].as_str().and_then(crate::encoding::unbase64);
    bytes
        .map(Some)
        .ok_or_else(|| DataError::Unavailable("the reply holds no file".into()))
}

fn replied(outcome: Outcome) -> Result<Value, DataError> {
    match outcome {
        Outcome::Storage(bytes) => {
            serde_json::from_slice(&bytes).map_err(|e| DataError::Unavailable(e.to_string()))
        }
        Outcome::Failed { message, .. } => Err(DataError::Unavailable(message)),
        _ => Err(DataError::Unavailable("expected a storage reply".into())),
    }
}
