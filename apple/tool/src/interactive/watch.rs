//! The watch app beside the iPhone app of `exact dev ios` (LLP 1126.002 D10).
use super::{parse_launch_pid, HumanSimulator};
use crate::{build::watch, Result};
use serde::Deserialize;
use sha2::{Digest, Sha256};
use std::{cmp::Reverse, collections::BTreeMap, path::Path};

#[derive(Deserialize)]
struct Pairs {
    pairs: BTreeMap<String, Pair>,
}

#[derive(Deserialize)]
struct Pair {
    watch: Device,
    phone: Device,
    /// Such as `(active, connected)` or `(unavailable)`.
    #[serde(default)]
    state: String,
}

#[derive(Clone, Debug, Deserialize, PartialEq)]
struct Device {
    name: String,
    udid: String,
    state: String,
}

impl Device {
    fn is_booted(&self) -> bool {
        self.state == "Booted"
    }
}

/// The booted watch that `simctl list pairs -j` pairs with a phone, or what a person can do.
fn paired(json: &str, phone: &HumanSimulator) -> Result<std::result::Result<Device, String>> {
    let pairs: Pairs = serde_json::from_str(json)
        .map_err(|e| format!("simctl lists the device pairs in another format: {e}"))?;
    // A phone can have several watches. One of its pairs is active.
    let best = pairs
        .pairs
        .into_values()
        .filter(|pair| pair.phone.udid == phone.udid && !pair.state.contains("unavailable"))
        .max_by_key(|pair| {
            let active = pair.state.starts_with("(active");
            (
                pair.watch.is_booted(),
                active,
                Reverse(pair.watch.udid.clone()),
            )
        });
    let (name, udid) = (&phone.name, &phone.udid);
    Ok(match best.map(|pair| pair.watch) {
        Some(watch) if watch.is_booted() => Ok(watch),
        Some(watch) => Err(format!(
            "The watch app needs {}, the watch simulator that is paired with {name}. Run `xcrun simctl boot {}` and save a file.",
            watch.name, watch.udid
        )),
        None => Err(format!(
            "The watch app needs a watch simulator that is paired with {name}. Run `xcrun simctl pair <watch udid> {udid}`, boot the watch and save a file."
        )),
    })
}

/// What a watch runs. Another value needs an installation.
#[derive(PartialEq)]
struct Installed {
    watch: String,
    plan: Vec<u8>,
    info: serde_json::Value,
    sync: Vec<String>,
    watch_state: Vec<String>,
    carried: bool,
    provider: Option<(String, String)>,
    digest: Option<[u8; 32]>,
}

/// The watch app of one session.
#[derive(Default)]
pub struct WatchApp {
    /// The last line about a missing watch.
    missing: Option<String>,
    installed: Option<Installed>,
    pid: Option<u32>,
}

impl WatchApp {
    /// Bring the app's watch app to the watch that is paired with `sim`, which runs the iPhone app
    /// in `phone`. Answers what to tell a person. It boots and pairs nothing. An app on a simulator
    /// is a process of the Mac, which `alive` looks up.
    pub fn follow(
        &mut self,
        app: &Path,
        sim: &HumanSimulator,
        phone: &Path,
        out: &Path,
        alive: fn(u32) -> bool,
    ) -> Option<String> {
        let ran = self.run(app, sim, phone, out, alive, &crate::simulator::simctl);
        ran.unwrap_or_else(|error| {
            *self = Self::default();
            Some(format!("The watch app did not start. {error}"))
        })
    }

    fn run(
        &mut self,
        app: &Path,
        sim: &HumanSimulator,
        phone: &Path,
        out: &Path,
        alive: fn(u32) -> bool,
        simctl: &dyn Fn(&[&str]) -> Result<String>,
    ) -> Result<Option<String>> {
        let manifest = contract::Manifest::read(app)?;
        let_or_return!(Some(entry) = manifest.watch()? => Ok(None));
        let carried = Some(phone.join(watch::path(phone))).filter(|bundle| bundle.is_dir());
        let toolchain = std::env::var_os("EXACT_TOOLCHAIN_ROOT").is_some();
        let found = if carried.is_none() && toolchain {
            Err("The watch app needs the CLI of an Exact checkout.".into())
        } else {
            paired(&simctl(&["list", "pairs", "-j"])?, sim)?
        };
        let watch = match found {
            Ok(watch) => watch,
            Err(missing) => {
                self.installed = None;
                let news = self.missing.as_ref() != Some(&missing);
                self.missing = Some(missing.clone());
                return Ok(news.then_some(missing));
            }
        };
        self.missing = None;
        let plan = watch::plan(app, &entry)?;
        let given = watch::given(phone)?;
        let archive = if carried.is_none() {
            plan.query_archive(true, &out.join("work"))?
        } else {
            None
        };
        let binary = carried
            .as_ref()
            .map(|bundle| bundle.join(&given.executable_name));
        let mut digest = None;
        for file in binary
            .iter()
            .chain(archive.iter())
            .chain(plan.provider_inputs())
        {
            let hash = digest.get_or_insert_with(Sha256::new);
            hash.update(file.as_os_str().as_encoded_bytes());
            let mut source = std::fs::File::open(file)?;
            hash.update(source.metadata()?.len().to_le_bytes());
            std::io::copy(&mut source, hash)?;
        }
        let digest = digest.map(|hash| hash.finalize().into());
        let wanted = Installed {
            digest,
            provider: plan.queries.as_ref().map(|q| {
                (
                    crate::build::queries::package(app, &manifest)
                        .unwrap_or_default()
                        .to_owned(),
                    q.package.clone(),
                )
            }),
            watch: watch.udid.clone(),
            plan: plan.plan.encode(),
            info: plan.simulator_info(&given),
            sync: entry.sync.clone(),
            watch_state: entry.watch_state.clone(),
            carried: carried.is_some(),
        };
        if self.installed.as_ref() != Some(&wanted) {
            self.installed = None;
            let bundle = match carried {
                Some(bundle) => bundle,
                None => {
                    eprintln!(
                        "exact dev (iOS): building the watch app for {}...",
                        watch.name
                    );
                    watch::for_host(&entry, &plan, &given, out, archive)?
                }
            };
            simctl(&["bootstatus", &watch.udid])?;
            simctl(&["install", &watch.udid, &bundle.display().to_string()])?;
        } else if self.pid.is_none_or(alive) {
            return Ok(None);
        }
        let id = format!("{}.watchkitapp", given.bundle_id);
        let launch = ["launch", "--terminate-running-process", &watch.udid, &id];
        self.pid = parse_launch_pid(&simctl(&launch)?);
        let pid = self
            .pid
            .map_or_else(String::new, |pid| format!(" [pid {pid}]"));
        let mut line = format!("running {id} on {}{pid}", watch.name);
        if !wanted.carried && entry.syncs() {
            line += ", without the states of `watch.sync`, which this iPhone host does not send";
        }
        self.installed = Some(wanted);
        Ok(Some(line))
    }
}

#[cfg(test)]
#[path = "watch_tests.rs"]
mod tests;
