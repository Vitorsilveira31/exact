//! The Keychain store behind `exact:secrets` (LLP 1172.009.000 D5). Only an app whose bytecode
//! keeps a secret links it (P9), and it names no sign-in code. Items are readable after first
//! unlock on this device only.
use core_foundation::{base::TCFType, string::CFString};
use core_foundation_sys::bundle::{CFBundleGetIdentifier, CFBundleGetMainBundle};
use exact_apple_keychain::{KeptStore, Security};
use exact_js_ibex::capsec_secrets::SecretStore;
use exact_js_ibex::IbexAppCarrier;
use std::sync::Arc;

struct KeptSecrets(KeptStore<Security>);

impl SecretStore for KeptSecrets {
    fn read(&self, name: &str) -> Result<Option<String>, String> {
        self.0.read(name)
    }

    fn write(
        &self,
        name: &str,
        seen: Option<Option<&str>>,
        value: Option<&str>,
    ) -> Result<bool, String> {
        self.0.write(name, seen, value)
    }
}

/// Back `carrier`'s `exact:secrets` with the app's Keychain.
pub fn install(carrier: IbexAppCarrier) -> Result<IbexAppCarrier, String> {
    let app = bundle_identifier().ok_or("the app has no bundle identifier to keep secrets for")?;
    let store = KeptStore::for_app(Security, &app)?;
    carrier.with_secret_store(Arc::new(KeptSecrets(store)))
}

fn bundle_identifier() -> Option<String> {
    // SAFETY: Both calls return borrowed references, retained only for the conversion.
    unsafe {
        let main = CFBundleGetMainBundle();
        if main.is_null() {
            return None;
        }
        let id = CFBundleGetIdentifier(main);
        (!id.is_null()).then(|| CFString::wrap_under_get_rule(id).to_string())
    }
}
