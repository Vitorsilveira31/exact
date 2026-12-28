//! Which apps keep secrets in the Keychain.
use std::{fs, path::Path};

/// Only an app whose bytecode keeps a secret links the Keychain store (LLP 1172.009.000 P9).
pub fn app_secrets(ibc: Option<&[u8]>) -> bool {
    ibc.is_some_and(|bytes| exact_js_ibex::secret_grants(bytes).is_ok_and(|l| !l.is_empty()))
}

/// Whether the app in `dir` keeps secrets, in `app.ts` or in the `app.ibc` that stands for it.
pub fn keeps_secrets(dir: &Path) -> bool {
    if dir.join("app.ts").is_file() {
        return exact_js_ts_build::calls::imports_secrets(dir);
    }
    app_secrets(fs::read(dir.join("app.ibc")).ok().as_deref())
}

/// The Keychain keeps a secret under the app's identifier, and a build makes up the same one for
/// every app that names none. Such an app would read the secrets of another.
pub fn check_secret_owner(manifest: &contract::Manifest) -> std::result::Result<(), String> {
    match exact_apple_stamp::plist::declared_bundle_id(manifest) {
        Some(_) => Ok(()),
        None => Err("exact:secrets needs an app identity, because iOS keeps each secret under it. Put `{ \"app\": { \"id\": \"com.example.app\", \"name\": \"Example\" } }` in app.json beside app.contract, with an id and a name of your own.".into()),
    }
}
