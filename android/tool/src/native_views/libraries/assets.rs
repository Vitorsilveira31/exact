//! Files under `assets/` in the selected Android archives (LLP 1172.008.003 D3).

use super::Runtime;
use crate::hybrid_verify::assets::is_host_asset;
use crate::Result;
use serde::Deserialize;
use std::collections::btree_map::{BTreeMap, Entry};
use std::path::Path;

#[derive(Deserialize)]
pub(super) struct Asset {
    source: String,
    /// Its path in the archive and in the app, with `assets/`.
    entry: String,
    digest: String,
}

/// By the path in lowercase, because a build on macOS cannot hold two that differ only in case.
#[derive(Default)]
pub(super) struct Assets(BTreeMap<String, Asset>);

impl Assets {
    /// `work` holds the content of each asset by its digest.
    pub(super) fn add(
        &mut self,
        id: &str,
        asset: Asset,
        work: &Path,
        stage: Option<&Path>,
    ) -> Result<()> {
        let source = format!("{id} -> {}", asset.source);
        let entry = &asset.entry;
        if entry.contains(|c: char| c.is_control() || matches!(c, '\\' | ':'))
            || entry.split('/').any(|part| matches!(part, "" | "." | ".."))
        {
            bail!("{source:?}: unsupported asset path. Use a library with other asset names.");
        }
        if is_host_asset(entry) {
            bail!("{source}: Exact has a file of its own at {entry}. Use a library without it.");
        }
        let key = entry.to_lowercase();
        let inside = |path: &str, folder: &str| {
            path.strip_prefix(folder)
                .is_some_and(|rest| rest.starts_with('/'))
        };
        if let Some((_, first)) =
            (self.0.iter()).find(|(other, _)| inside(other, &key) || inside(&key, other))
        {
            bail!("{source}: this path is a file here and a folder in {}, or the other way round. Select one of the libraries.", first.source);
        }
        match self.0.entry(key) {
            Entry::Occupied(first) => {
                let first = first.get();
                if first.digest != asset.digest || first.entry != *entry {
                    bail!("{source}: this file differs from {}. Select libraries that agree on {entry}.", first.source);
                }
            }
            Entry::Vacant(slot) => {
                if let Some(dir) = stage {
                    let target = dir.join(entry);
                    let content = work.join(format!("asset-{}", asset.digest));
                    std::fs::create_dir_all(target.parent().unwrap())
                        .and_then(|()| std::fs::copy(content, target))
                        .map_err(|e| format!("{source}: {e}"))?;
                }
                slot.insert(Asset { source, ..asset });
            }
        }
        Ok(())
    }

    /// The digest of each file, for the receipt.
    pub(super) fn publish(&mut self, runtime: &mut Runtime) {
        let assets = std::mem::take(&mut self.0).into_values();
        runtime.files.extend(assets.map(|a| (a.entry, a.digest)));
    }
}

#[cfg(test)]
mod tests;
