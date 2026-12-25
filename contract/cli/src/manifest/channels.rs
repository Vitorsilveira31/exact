//! The notification channels that `app.json` declares for Android.

use super::Manifest;
use serde_json::Value;
use std::collections::BTreeSet;
use std::path::Path;

/// A row of `host.android.notificationChannels`.
pub struct Channel<'a> {
    pub id: &'a str,
    pub name: &'a str,
    /// The value of Android's `NotificationManager.IMPORTANCE_*`.
    pub importance: u8,
    /// The extension and the bytes of the sound.
    pub sound: Option<(&'a str, Vec<u8>)>,
}

impl Manifest {
    fn channel_rows(&self) -> impl Iterator<Item = &Value> {
        let rows = &self.json["host"]["android"]["notificationChannels"];
        rows.as_array().into_iter().flatten()
    }

    pub(crate) fn channel_ids(&self) -> impl Iterator<Item = &str> {
        self.channel_rows().filter_map(|row| row["id"].as_str())
    }

    /// The declared channels with their sounds, read from the app's folder.
    pub fn notification_channels(&self, app_dir: &Path) -> Result<Vec<Channel<'_>>, String> {
        let mut ids = BTreeSet::new();
        let mut channels = Vec::new();
        for row in self.channel_rows() {
            let text = |key: &str| row[key].as_str();
            let id = text("id").unwrap_or_default();
            if !ids.insert(id) {
                return Err(format!(
                    "app.json: host.android.notificationChannels declares {id:?} twice"
                ));
            }
            let sound = match text("sound") {
                Some(path) => {
                    let bytes = Self::read_app_file(app_dir, path)
                        .map_err(|why| format!("app.json: the sound {path:?} {why}"))?;
                    Some((path.rsplit('.').next().unwrap_or_default(), bytes))
                }
                None => None,
            };
            channels.push(Channel {
                id,
                name: text("name").unwrap_or_default(),
                importance: match text("importance") {
                    Some("min") => 1,
                    Some("low") => 2,
                    Some("high") => 4,
                    _ => 3,
                },
                sound,
            });
        }
        Ok(channels)
    }
}
