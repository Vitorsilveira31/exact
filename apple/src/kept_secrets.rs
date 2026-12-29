//! The Keychain store behind `exact:secrets` (LLP 1172.009.000 D4, D5). Only an app whose
//! bytecode keeps a secret links it (P9), and it names no sign-in code. Items are readable after
//! first unlock on this device only. A name with a presence policy takes the unlock that
//! `authenticate` left for it with its worker.
use crate::app_bundle::bundle_identifier;
use exact_apple_keychain::{KeptStore, Security, Unlocks};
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

    fn protect(&self, name: &str, words: &str) -> bool {
        self.0.protect(name, words).is_ok() && self.0.protection(name).is_some()
    }
}

/// Back `carrier`'s `exact:secrets` with the app's Keychain.
pub fn install(carrier: IbexAppCarrier) -> Result<IbexAppCarrier, String> {
    install_with(carrier, Unlocks::default())
}

pub(crate) fn install_with(
    carrier: IbexAppCarrier,
    unlocks: Unlocks,
) -> Result<IbexAppCarrier, String> {
    let app = bundle_identifier().ok_or("the app has no bundle identifier to keep secrets for")?;
    let store = KeptStore::for_app(Security, &app)?.with_unlocks(unlocks);
    carrier.with_secret_store(Arc::new(KeptSecrets(store)))
}
