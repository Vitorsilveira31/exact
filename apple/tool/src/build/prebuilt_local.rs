use crate::tool_command;
use exact_session_host::lease::{process_identity, PROCESS_START_ENV};
use std::time::Duration;

const CHECKSUM: &str = "executable.sha256";

impl Recipe {
    fn ordinary_swift_selection(&self) -> String {
        let flags: Vec<_> = self
            .ordinary_swift_flags()
            .chain(strings(SWIFT_OBSERVATION))
            .chain(frameworks(!self.kind.draws(), true))
            .collect();
        swift_flag_selection(&flags)
    }

    fn cargo_args(&self, directory: &str) -> Vec<String> {
        let target = catalogue::target(true);
        let mut args = rust_archive_in(target, directory, "exact-apple-development");
        args.extend(strings(&[
            "--config",
            &format!("build.rustflags={}", self.rust_flags(true, None)),
        ]));
        if let Some(features) = self.rust_features() {
            args.extend(strings(&["--features", features]));
        }
        push_quick(&mut args, self.quick);
        args
    }
}

fn cache() -> Result<PathBuf> {
    Ok(PathBuf::from(
        std::env::var_os("HOME").ok_or("HOME is absent; supply the machine cache directory")?,
    )
    .join(".cache/exact3/ios-development"))
}

const HOST_BUILD_MARKER: &str = "building-v1";
const BUILDER_HOLDER: &str = "holder.json";

#[derive(serde::Serialize, serde::Deserialize)]
struct BuilderIdentity {
    pid: u32,
    process: String,
}

impl BuilderIdentity {
    fn still_running(&self) -> Result<bool> {
        // An unreaped process still has a start time but can no longer own a lock.
        let output = tool_command("ps")
            .args(["-p", &self.pid.to_string(), "-o", "stat=", "-o", "lstart="])
            .envs(PROCESS_START_ENV)
            .output()
            .map_err(|e| format!("cannot inspect the host builder: {e}; restore ps"))?;
        return_if!(output.status.code() == Some(1) => Ok(false));
        let unreadable = "cannot inspect the host builder; check ps";
        reject_if!(!output.status.success() => unreadable.into());
        let record = std::str::from_utf8(&output.stdout).map_err(|_| unreadable)?;
        let (state, start) = record
            .trim()
            .split_once(char::is_whitespace)
            .ok_or(unreadable)?;
        Ok(!state.starts_with('Z') && start.trim() == self.process)
    }

    fn work_path(&self, tree: &Path, key: &str) -> PathBuf {
        let start = digest(self.process.as_bytes());
        tree.join(format!("target/skelios/host-{key}-{}-{start}", self.pid))
    }
}

struct HostBuild {
    pending: PathBuf,
    owner: BuilderIdentity,
    _lock: BuilderLock,
}

impl Drop for HostBuild {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.pending);
    }
}

struct BuilderLock(fs::File);

impl Drop for BuilderLock {
    fn drop(&mut self) {
        // A child can still hold an inherited descriptor until it has exec'd.
        let _ = self.0.unlock();
    }
}

impl HostBuild {
    fn publish(self, host: &Path) -> Result<()> {
        let pending = &self.pending;
        fs::remove_file(pending.join(BUILDER_HOLDER))
            .and_then(|()| fs::rename(pending, host))
            .map_err(|e| {
                format!(
                    "publish prebuilt host {}: {e}; check the host cache and retry",
                    host.display()
                )
                .into()
            })
    }
}

fn claim_host_build(host: &Path, key: &str) -> Result<Option<HostBuild>> {
    claim_host_build_with(
        host,
        key,
        open_builder_lock,
        HOST_BUILD_WAIT,
        builder_wait_notice,
    )
}

const HOST_BUILD_WAIT: Duration = Duration::from_secs(30 * 60);

fn builder_wait_notice(key: &str) {
    eprintln!("prebuilt host {key} is being built by another process. Waiting.");
}

fn open_builder_lock(path: &Path) -> std::io::Result<fs::File> {
    fs::OpenOptions::new()
        .create(true)
        .truncate(false)
        .write(true)
        .open(path)
}

fn claim_host_build_with(
    host: &Path,
    key: &str,
    open_lock: impl FnOnce(&Path) -> std::io::Result<fs::File>,
    wait: Duration,
    notice: impl FnOnce(&str),
) -> Result<Option<HostBuild>> {
    let pending = host.with_extension(HOST_BUILD_MARKER);
    let unavailable = |e| {
        format!(
            "prebuilt host {key} rebuild unavailable: {e}; check the host cache directory and retry"
        )
    };
    let lock_path = host.with_extension("lock");
    let waiting = || {
        format!(
            "prebuilt host {key} rebuild unavailable; wait for its builder (lock: {})",
            lock_path.display()
        )
    };
    let lock = open_lock(&lock_path).map_err(unavailable)?;
    let deadline = Instant::now() + wait;
    let mut notice = Some(notice);
    loop {
        match lock.try_lock() {
            Ok(()) => break,
            Err(fs::TryLockError::Error(e)) => return Err(unavailable(e).into()),
            Err(fs::TryLockError::WouldBlock) => {}
        }
        if let Some(notice) = notice.take() {
            notice(key);
        }
        let remaining = deadline.saturating_duration_since(Instant::now());
        reject_if!(remaining.is_zero() => waiting().into());
        std::thread::sleep(remaining.min(Duration::from_millis(100)));
    }
    let lock = BuilderLock(lock);
    return_if!(host.exists() => Ok(None));
    let holder = pending.join(BUILDER_HOLDER);
    match fs::read(&holder) {
        Ok(record) => {
            let owner: BuilderIdentity = serde_json::from_slice(&record).map_err(|e| {
                format!("prebuilt host {key} has an unreadable builder identity: {e}; check its .{HOST_BUILD_MARKER} entry")
            })?;
            reject_if!(owner.still_running()? => waiting().into());
        }
        // A builder can exit before publishing its holder record.
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => {}
        Err(e) => return Err(unavailable(e).into()),
    }
    let pid = std::process::id();
    let process = process_identity(pid)?.ok_or("cannot identify the host builder; check ps")?;
    let owner = BuilderIdentity { pid, process };
    let record = serde_json::to_vec(&owner)?;
    match fs::remove_dir_all(&pending) {
        Ok(()) => {}
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => {}
        Err(e) => return Err(unavailable(e).into()),
    }
    fs::create_dir(&pending).map_err(unavailable)?;
    let temporary = pending.join("holder.tmp");
    let build = HostBuild {
        pending,
        owner,
        _lock: lock,
    };
    fs::write(&temporary, record)
        .and_then(|()| fs::rename(temporary, holder))
        .map_err(unavailable)?;
    Ok(Some(build))
}

/// Keep one directory per checkout below the machine's host cache, and build it when `key`
/// changes or `verify` refuses it. A key that changes during the build leaves nothing.
pub(super) fn keep(
    kind: &str,
    key: impl Fn() -> Result<String>,
    verify: impl Fn(&Path) -> Result<()>,
    build: impl FnOnce(&Path) -> Result<()>,
) -> Result<PathBuf> {
    let kind = cache()?.join(kind);
    let checkout = root();
    let dir = kind.join(digest(checkout.as_os_str().as_encoded_bytes()));
    let kept = keep_in(&dir, key, verify, build)?;
    fs::write(dir.join(CHECKOUT), checkout.to_str().unwrap_or_default())?;
    forget_removed_checkouts(&kind)?;
    Ok(kept)
}

/// The file that names the checkout of a kept directory.
const CHECKOUT: &str = "checkout.path";

fn forget_removed_checkouts(kind: &Path) -> Result<()> {
    for entry in fs::read_dir(kind)?.flatten() {
        let checkout = fs::read_to_string(entry.path().join(CHECKOUT));
        if checkout.is_ok_and(|path| !path.is_empty() && !Path::new(&path).exists()) {
            let _ = fs::remove_dir_all(entry.path());
        }
    }
    Ok(())
}

fn keep_in(
    dir: &Path,
    current: impl Fn() -> Result<String>,
    verify: impl Fn(&Path) -> Result<()>,
    build: impl FnOnce(&Path) -> Result<()>,
) -> Result<PathBuf> {
    fs::create_dir_all(dir)?;
    let key = &current()?;
    let kept = dir.join(key);
    if kept.exists() {
        return_if!(verify(&kept).is_ok() => Ok(kept));
        // Another run can find the damaged one too, so it goes in one step.
        let damaged = tempfile::tempdir_in(dir)?;
        match fs::rename(&kept, damaged.path().join(key)) {
            Err(e) if e.kind() != std::io::ErrorKind::NotFound => return Err(e.into()),
            _ => {}
        }
    }
    let Some(building) = claim_host_build(&kept, key)? else {
        verify(&kept)?;
        return Ok(kept);
    };
    build(&building.pending)?;
    reject_if!(current()? != *key =>
        "a file of the Exact checkout changed while its module SDK was built. Start again.");
    verify(&building.pending)?;
    building.publish(&kept)?;
    for entry in fs::read_dir(dir)?.flatten() {
        let older = entry.path();
        if older != kept && older.is_dir() && older.extension().is_none() {
            let _ = fs::remove_dir_all(older);
        }
    }
    Ok(kept)
}

fn workspace(work: &Path) -> Result<()> {
    let parent = work
        .parent()
        .ok_or("host workspace needs a parent directory")?;
    fs::create_dir_all(parent)
        .and_then(|()| fs::create_dir(work))
        .map_err(|e| format!("cannot create host workspace {}: {e}; repair its parent directory or remove an abandoned workspace", work.display()).into())
}

pub(super) fn prepare_for(
    recipe: Recipe,
    mut stage: impl FnMut(&str) -> Result<()>,
) -> Result<Prepared> {
    let workspace_root = root();
    let kind = recipe.kind;
    let env: BTreeMap<_, _> = std::env::vars_os().collect();
    let read =
        catalogue::ReadFiles::with_cargo_home(&workspace_root, cargo_home(&workspace_root, &env));
    let wrapper_source = workspace_root.join(catalogue::REMAP_WRAPPER);
    read.watch(&wrapper_source).map_err(|e| e.to_string())?;
    let wrapper_bytes = catalogue::DeviceWrapper::read(&workspace_root)?;
    let Identity { key, sdk } = recipe.key(|file| {
        if file == wrapper_source {
            Ok(wrapper_bytes.clone())
        } else {
            read.read(file)
        }
    })?;
    let selection = recipe.selection(sdk, recipe.ordinary_swift_selection());
    let cache = cache()?;
    fs::create_dir_all(&cache)?;
    let host = cache.join(&key);
    let building = if host.exists() {
        None
    } else {
        reject_if!(kind == ResidentKind::Core && !recipe.live && super::catalogue::declared("cache:apple-resident") =>
            Failure::environment(format!("resident simulator host {key} was not published; rerun the resident_host publisher")));
        claim_host_build(&host, &key)?
    };
    let Some(building) = building else {
        let validate_started = Instant::now();
        validate(&host, &key)?;
        let reason = format!("restored from catalogue cache {key}");
        let steps = [(ARCHIVE, Instant::now()), (LINK, validate_started)]
            .map(|(name, started)| step(name, BuildStatus::Reused, &reason, started));
        return Ok(Prepared {
            host,
            key,
            selection,
            steps,
        });
    };
    crate::first_build();
    let pending = &building.pending;
    let work = building.owner.work_path(&workspace_root, &key);
    workspace(&work)?;
    let _work = Building(work.clone());
    stage("compile")?;
    let directory = format!("target/skelios/{}", recipe.archive());
    let wrapper = catalogue::DeviceWrapper::publish(
        &workspace_root,
        &workspace_root.join(&directory),
        &wrapper_bytes,
    )?;
    let rust_args = recipe.cargo_args(&directory);
    let archive_started = Instant::now();
    let frozen_home = read.freeze_cargo_home(&work)?;
    let (archive, fresh, inputs) = catalogue::compile_resident_in(
        &workspace_root,
        rust_args,
        &wrapper,
        &key,
        &work,
        frozen_home.as_deref(),
    )?;
    let (status, reason) = if fresh {
        (
            BuildStatus::Reused,
            "Cargo reported the selected archive fresh",
        )
    } else {
        (
            BuildStatus::Rebuilt,
            "Cargo reported the selected archive out of date or absent",
        )
    };
    let archive_step = step(ARCHIVE, status, reason, archive_started);
    let link_started = Instant::now();
    let mut swift = String::new();
    let product = app_product_at(
        Options::development(true),
        ("host", &root().join("apple/development/app.contract")),
        recipe.live,
        false,
        Some(("host", &work, &recipe)),
        BuildAction::RecordSwift {
            selection: &mut swift,
            archive: Some(&archive),
        },
        None,
    )?;
    reject_if!(selection["swift flag selection"] != swift =>
        "resident Swift arguments differ from its build record: compiled {swift:?}, recorded {:?}",
        selection["swift flag selection"]);
    let reason = format!("no prebuilt host at catalogue key {key}");
    let link = step(LINK, BuildStatus::Rebuilt, reason, link_started);
    for file in ["hello.plan", "hello.sites", "hello.selections"] {
        fs::remove_file(product.bundle.join(file))?;
    }
    resident::copy(&product.bundle, &pending.join("Hello.app"))?;
    fs::copy(work.join("link.map"), pending.join("link.map"))?;
    fs::write(
        pending.join(CHECKSUM),
        digest(&fs::read(&product.executable)?),
    )?;
    commit_inputs(inputs, &key, &read, || {
        Ok(recipe.key(|file| fs::read(file))?.key)
    })?;
    building.publish(&host)?;

    Ok(Prepared {
        host,
        key,
        selection,
        steps: [archive_step, link],
    })
}

/// A source edit during construction can neither publish an executable under an earlier key
/// nor leave intermediates that a retry under that key would reuse, even an edit undone
/// before this check.
fn commit_inputs(
    inputs: catalogue::ResidentInputs,
    key: &str,
    read: &catalogue::ReadFiles,
    current: impl FnOnce() -> Result<String>,
) -> Result<()> {
    read.unchanged()?;
    read.configured(&inputs.configuration)?;
    reject_if!(current()? != key =>
        "development host inputs changed during rebuild; retry open ios");
    inputs.verify()
}

fn validate(host: &Path, key: &str) -> Result<()> {
    let expected = fs::read_to_string(host.join(CHECKSUM))
        .map_err(|e| format!("prebuilt host {key}: {e}; remove this cache entry and rebuild"))?;
    let actual = digest(&fs::read(host.join("Hello.app/Hello"))?);
    reject_if!(expected != actual =>
        "prebuilt host {key} is corrupt; remove this cache entry and rebuild");
    Ok(())
}
