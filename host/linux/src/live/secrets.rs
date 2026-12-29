//! The kept secrets of an app's live Rust queries.
use exact_engine_carrier::{Given, Need, Nothing, SourceHost};
use exact_secrets::{CredentialLease, LeasedBackend, SecretError};

/// Serves the secrets that `grants` names from the store that `open` gives.
pub struct Kept<S> {
    grants: String,
    open: Box<dyn FnMut() -> Result<S, SecretError> + Send>,
    store: Option<S>,
}

impl<S: LeasedBackend> Kept<S> {
    /// The store opens for the first query. One that does not open is tried again for the next.
    pub fn new(
        grants: &str,
        open: impl FnMut() -> Result<S, SecretError> + Send + 'static,
    ) -> Self {
        Self {
            grants: grants.to_owned(),
            open: Box::new(open),
            store: None,
        }
    }

    fn opened(&mut self) -> Result<&mut S, SecretError> {
        Ok(match &mut self.store {
            Some(store) => store,
            none => none.insert((self.open)()?),
        })
    }

    fn serve(&mut self, need: Need) -> Result<Given, SecretError> {
        Ok(match need {
            Need::Read(names) => {
                let lease = self.opened()?.lease()?;
                let mut values = std::collections::BTreeMap::new();
                for name in names {
                    if let Some(value) = lease.read_credential(&name)? {
                        values.insert(name, value);
                    }
                }
                Given::Secrets(values)
            }
            Need::Keep(writes) => {
                let lease = self.opened()?.lease()?;
                for (name, value) in writes {
                    lease.write_credential(&name, value.as_deref())?;
                }
                Given::Kept
            }
            Need::Storage(_) => Nothing.give(need),
        })
    }
}

impl<S: LeasedBackend> SourceHost for Kept<S> {
    fn give(&mut self, need: Need) -> Given {
        if let Err(why) = need.within(&self.grants) {
            return Given::Refused(why);
        }
        self.serve(need).unwrap_or_else(|e| match e {
            SecretError::Unavailable(_) => Given::Refused(
                "the desktop keyring service does not answer; start it, then ask again".into(),
            ),
            SecretError::UnavailableBeforeFirstUnlock(_) => {
                Given::Refused("the desktop keyring is locked; unlock it, then ask again".into())
            }
            e => Given::Refused(e.to_string()),
        })
    }
}

#[cfg(test)]
mod tests;
