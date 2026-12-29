//! The buttons of a push that `notification_actions` declares.

use super::Manifest;
use serde_json::Value;
use std::collections::BTreeSet;
use std::path::Path;

impl Manifest {
    fn push_answers(&self) -> impl Iterator<Item = (&String, &Value)> {
        let rows = self.json["notification_actions"].as_object();
        rows.into_iter().flatten()
    }

    /// The origins that a pressed button may reach and the kept secrets that its headers name.
    pub fn push_answer_grants(&self) -> Result<(Vec<String>, Vec<&str>), String> {
        let (mut origins, mut secrets) = (Vec::new(), Vec::new());
        for (_, row) in self.push_answers() {
            let o = exact_grants::origin_of(row["url"].as_str().unwrap_or_default())?;
            origins.push(format!("{}://{}:{}", o.scheme, o.host, o.port));
            let headers = row["headers"].as_array().into_iter().flatten();
            secrets.extend(headers.flat_map(|header| {
                let value = header["value"].as_str().unwrap_or_default();
                let named = value.split("{secret:").skip(1);
                named.filter_map(|rest| Some(rest.split_once('}')?.0))
            }));
        }
        Ok((origins, secrets))
    }

    /// Refuse a declaration that no push could use.
    pub(crate) fn check_push_answers(&self, root: &Path, reaches: bool) -> Result<(), String> {
        let at = "app.json: notification_actions";
        if self.push_answers().next().is_none() {
            return Ok(());
        }
        if !reaches {
            return Err(format!(
                "{at} needs routes and a call of subscribePush() from @exact/notifications."
            ));
        }
        for (name, row) in self.push_answers() {
            let mut ids = BTreeSet::new();
            let mut buttons = row["buttons"].as_array().into_iter().flatten();
            if let Some(twice) = buttons.find(|b| !ids.insert(b["id"].as_str())) {
                return Err(format!(
                    "{at}.{name} declares the button {} twice.",
                    twice["id"]
                ));
            }
        }
        let (_, secrets) = self
            .push_answer_grants()
            .map_err(|e| format!("{at}: {e}."))?;
        match secrets.into_iter().find(|name| !keeps(root, name)) {
            Some(name) => Err(format!(
                "{at} sends the secret `{name}`, which app.ts does not keep. Add `secret.keep {name}` \
                 to its grants, without a presence policy, and write the login with `exact:secrets`."
            )),
            None => Ok(()),
        }
    }

    /// What `exact check` says for a host that shows a push without its buttons.
    pub(crate) fn push_answer_warning(&self, host: Option<&str>) -> Option<String> {
        let host = host.filter(|host| *host != "ios")?;
        self.push_answers().next()?;
        Some(format!(
            "The buttons of notification_actions show only on iOS yet. On {host} a notification \
             has none. Let people answer in the app too."
        ))
    }
}

/// Whether app.ts keeps `name` readable without a prompt. An `app.ibc` alone has no source to read.
fn keeps(root: &Path, name: &str) -> bool {
    let Ok(_source) = std::fs::read_to_string(root.join("app.ts")) else {
        return root.join("app.ibc").is_file();
    };
    #[cfg(feature = "ts-imports")]
    return exact_js_admit::check_app_grants(&_source).is_ok_and(|export| {
        let lines = export.map(|export| export.secrets).unwrap_or_default();
        let own = |line: &String| line.split_whitespace().eq(["secret.keep", name]);
        lines.iter().any(own)
    });
    #[cfg(not(feature = "ts-imports"))]
    true
}
