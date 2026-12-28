//! Resolve app source ownership before compiling a desktop TypeScript module.
use super::*;
pub use exact_js_admit::secrets::Reservations;
use native::Publication;

/// Include transitive imports and probes for package resolution in development.
pub fn watch_inputs(dir: &Path) -> BTreeSet<PathBuf> {
    if !dir.join("app.ts").is_file() {
        return BTreeSet::new();
    }
    watch_hoisted_inputs(dir, "app.ts")
}

/// Whether `app.ts` reaches `exact:secrets`, which only a host linked with a secret store
/// loads. An entry that does not stage answers false and is reported by the build.
pub fn imports_secrets(dir: &Path) -> bool {
    dir.join("app.ts").is_file()
        && snapshot::stage(dir, "app.ts", None, Some(&mut Default::default()), None)
            .is_ok_and(|staged| staged.work.keeps)
}

/// Remove each native source once. An omitted or repeated owner would
/// leave the host and the generated declarations with different routes.
pub fn partition(mut sources: Vec<String>, native: &[String]) -> Result<Vec<String>, String> {
    for name in native {
        let Some(index) = sources.iter().position(|s| s == name) else {
            return Err(format!("contains an unknown or repeated source: {name}"));
        };
        sources.remove(index);
    }
    if !native.is_empty() && sources.is_empty() {
        return Err(
            "must leave at least one source for app.ts. Omit the list for a store-only app.".into(),
        );
    }
    Ok(sources)
}

fn build_mode(release: bool) -> BuildMode {
    if release {
        BuildMode::Release
    } else {
        BuildMode::Development {
            skip_typecheck: false,
        }
    }
}

/// Linux uses the portable product.
pub fn compile(
    dir: &Path,
    declarations: &str,
    sources: &[String],
    release: bool,
    env: &PublicEnv,
) -> Result<Vec<u8>, String> {
    app_bytecode_with_env(
        dir,
        declarations,
        sources,
        build_mode(release),
        env,
        Publication::Shared,
        None,
    )
    .map(|(bytes, _)| bytes)
    .map_err(String::from)
}

/// For a session without a host. Exact's own Ibex carrier runs the calls there, and it
/// enforces stateless confinement (LLP 1192.001 D2). With `kept`, the session has a store for
/// `exact:secrets`, and the bytecode carries the `secret.keep` names that `kept` leaves free.
/// The module of a session actor cannot keep secrets, here or on a device.
pub fn compile_hostless(
    dir: &Path,
    declarations: &str,
    sources: &[String],
    env: &PublicEnv,
    kept: Option<&Reservations>,
    actor: &[String],
) -> Result<Vec<u8>, String> {
    let publication = publication(sources, actor)?;
    app_bytecode_with_env(
        dir,
        declarations,
        sources,
        build_mode(false),
        env,
        publication,
        kept.filter(|_| actor.is_empty()),
    )
    .map(|(bytes, _)| bytes)
    .map_err(String::from)
}

/// As [`compile`]. The window has nothing that answers a module call from the interpreter.
pub fn compile_windows(
    dir: &Path,
    declarations: &str,
    sources: &[String],
    release: bool,
    env: &PublicEnv,
) -> Result<Vec<u8>, String> {
    let (bytes, manifest) = app_bytecode_with_env(
        dir,
        declarations,
        sources,
        build_mode(release),
        env,
        Publication::Shared,
        None,
    )?;
    let manifest: BundleManifest = serde_json::from_str(&manifest).map_err(|e| e.to_string())?;
    if manifest.exports.iter().any(|name| name == local::PUMP) {
        return Err("Windows cannot call a native module from app.ts yet. Call it from an action in app.contract.".into());
    }
    Ok(bytes)
}

fn publication(sources: &[String], actor: &[String]) -> Result<Publication, String> {
    if let Some(name) = actor.iter().find(|name| !sources.contains(name)) {
        return Err(format!("dataActor requires app.ts to own `{name}`. Remove the native provider for this source."));
    }
    Ok(if actor.is_empty() {
        Publication::Stateless
    } else {
        Publication::Actor
    })
}

/// The iOS and macOS carriers can enforce stateless confinement.
pub fn compile_app(
    dir: &Path,
    declarations: &str,
    sources: &[String],
    release: bool,
    env: &PublicEnv,
    actor: &[String],
) -> Result<Vec<u8>, BuildError> {
    compile_app_with(dir, declarations, sources, release, env, actor, None)
}

/// As [`compile_app`], for an iOS host with a secret store: the bytecode carries the
/// `secret.keep` lines that no name in `reserved` takes.
pub fn compile_app_keeping_secrets(
    dir: &Path,
    declarations: &str,
    sources: &[String],
    release: bool,
    env: &PublicEnv,
    actor: &[String],
    reserved: &exact_js_admit::secrets::Reservations,
) -> Result<Vec<u8>, BuildError> {
    compile_app_with(
        dir,
        declarations,
        sources,
        release,
        env,
        actor,
        Some(reserved),
    )
}

fn compile_app_with(
    dir: &Path,
    declarations: &str,
    sources: &[String],
    release: bool,
    env: &PublicEnv,
    actor: &[String],
    kept: Option<&exact_js_admit::secrets::Reservations>,
) -> Result<Vec<u8>, BuildError> {
    let publication = publication(sources, actor)
        .map_err(|message| BuildError::new("contract-ts-exports", message))?;
    app_bytecode_with_env(
        dir,
        declarations,
        sources,
        build_mode(release),
        env,
        publication,
        kept,
    )
    .map(|(bytes, _)| bytes)
}
