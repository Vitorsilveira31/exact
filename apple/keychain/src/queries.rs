//! The kept secrets of a Rust data source that answers live queries (LLP 1172.005 E20).
use crate::{KeptStore, SecOps};
use exact_engine_carrier::{Given, Need, Nothing, SourceHost};

/// Serves the secrets that `grants` names from `store`, or says why there is none.
pub struct KeptQueries<S> {
    grants: &'static str,
    store: Result<KeptStore<S>, String>,
}

impl<S: SecOps> KeptQueries<S> {
    pub fn new(grants: &'static str, store: Result<KeptStore<S>, String>) -> Self {
        Self { grants, store }
    }

    fn serve(&self, need: Need) -> Result<Given, String> {
        need.within(self.grants)?;
        let store = || self.store.as_ref().map_err(String::clone);
        Ok(match need {
            Need::Read(names) => {
                let store = store()?;
                let mut values = std::collections::BTreeMap::new();
                for name in names {
                    if let Some(value) = store.read(&name)? {
                        values.insert(name, value);
                    }
                }
                Given::Secrets(values)
            }
            Need::Keep(writes) => {
                let store = store()?;
                for (name, value) in writes {
                    store.write(&name, None, value.as_deref())?;
                }
                Given::Kept
            }
            Need::Storage(_) => Nothing.give(need),
        })
    }
}

#[cfg(target_vendor = "apple")]
impl KeptQueries<crate::Security> {
    /// The secrets that the Keychain holds for the bundle identifier `app`.
    pub fn of_app(grants: &'static str, app: Option<String>) -> Self {
        let app =
            app.ok_or_else(|| "the app has no bundle identifier to keep secrets for".to_owned());
        let store = app.and_then(|app| KeptStore::for_app(crate::Security, &app));
        Self::new(grants, store)
    }
}

impl<S: SecOps> SourceHost for KeptQueries<S> {
    fn give(&mut self, need: Need) -> Given {
        self.serve(need).unwrap_or_else(Given::Refused)
    }
}
