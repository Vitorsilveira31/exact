//! Compare one proposed update to one recovery snapshot (LLP 1209.002.000 D3).
use crate::directory::Directory;
use crate::host::{SignedUpdateMetadata, BUNDLE_JSON_LIMIT, METADATA_JSON_LIMIT};
use crate::{
    check_beta_ota_evolution, check_envelope, encode_hex, record, transfer_blob, validated_blobs,
    verify_blob, verify_head, Blob, BundleManifest, DeliveryBootstrap, Error, EvolutionManifest,
    ReleaseId, Result, Schema,
};
use exact_trust::{sha256_bytes, verify_update, RingEd25519Verifier, TrustError, TrustState};
use std::fs::{self, File};
use std::io::{self, Read};
use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

mod macos;
pub use macos::{mac_build, mac_manifest, publish_mac, MAC_TARGET};

#[cfg(unix)]
mod sets;
#[cfg(unix)]
pub use sets::{release_set, SetReceipt};

pub struct Comparison {
    pub target: String,
    pub recovery: ReleaseId,
    pub release: Option<ReleaseId>,
    pub bootstrap_sha256: String,
    pub manifest_sha256: String,
    pub manifest_bytes: u64,
    pub comparison: String,
    pub files: Vec<(PathBuf, Blob)>,
}

/// The record digest binds the operator's approval to the build whose
/// evaluator accepts the verified candidate bytes.
pub trait PlanCheck {
    fn record_sha256(&self) -> [u8; 32];
    fn verify(
        &self,
        bootstrap_sha256: &str,
        prior: &[u8],
        plan: &[u8],
    ) -> std::result::Result<(), String>;
}

/// Check the manifest against the recovery plan, the candidate plan and the candidate's
/// optional app.ibc. Read each asset by its signed digest before passing it to the checker.
pub type PlanNeeds =
    fn(&BundleManifest, &[u8], &[u8], Option<&[u8]>) -> std::result::Result<(), String>;

fn check_plan_needs(
    app: &DeliveryBootstrap,
    prior: (&Directory, &BundleManifest),
    next: (&Directory, &BundleManifest),
    needs: PlanNeeds,
    build: Option<(&dyn PlanCheck, &str)>,
) -> Result<()> {
    if app.target != "ios-arm64" {
        return Ok(());
    }
    // An app with an origin collection launches from the envelope around its plan.
    let plan = |(dir, manifest): (&Directory, &BundleManifest)| {
        let mut names = ["hello.plan", "origin.plan"].into_iter();
        let name = names.find(|name| manifest.assets.contains_key(*name));
        name.map(|name| asset(dir, manifest, name)).transpose()
    };
    let (prior, plan) = (plan(prior)?, plan(next)?);
    let ibc = next
        .1
        .assets
        .contains_key("app.ibc")
        .then(|| asset(next.0, next.1, "app.ibc"))
        .transpose()?;
    let prior = prior.unwrap_or_default();
    if let Some((build, base)) = build {
        let candidate = plan
            .as_deref()
            .filter(|_| next.1.assets.contains_key("hello.plan"))
            .ok_or_else(|| Error::MissingAsset("hello.plan".into()))?;
        build.verify(base, &prior, candidate).map_err(invalid)?;
    }
    if plan.is_none() && ibc.is_none() {
        return Ok(());
    }
    needs(next.1, &prior, &plan.unwrap_or_default(), ibc.as_deref()).map_err(invalid)
}

fn invalid(message: impl Into<String>) -> Error {
    Error::Io(io::Error::new(io::ErrorKind::InvalidData, message.into()))
}

pub fn open_input(path: &Path) -> Result<File> {
    record::open(path)?.ok_or_else(|| Error::MissingAsset(path.display().to_string()))
}

fn bounded(file: File, limit: usize) -> Result<Vec<u8>> {
    let mut bytes = Vec::new();
    file.take(limit as u64 + 1).read_to_end(&mut bytes)?;
    match bytes.len() {
        n if n <= limit => Ok(bytes),
        _ if limit == BUNDLE_JSON_LIMIT => Err(invalid("release document exceeds 64 MiB")),
        bytes => Err(Error::OversizedMetadata { bytes, limit }),
    }
}

fn input(path: &Path) -> Result<Vec<u8>> {
    bounded(open_input(path)?, METADATA_JSON_LIMIT)
}

fn blobs(path: &Path) -> Result<Directory> {
    Directory::open(path.parent().unwrap_or(Path::new(".")))?
        .child("blobs")?
        .ok_or_else(|| Error::MissingAsset("blobs".into()))
}

fn open(dir: &Directory, name: &str) -> Result<File> {
    dir.open_file(name, false)?
        .ok_or_else(|| Error::MissingAsset(name.into()))
}

fn evolution(dir: &Directory, m: &BundleManifest) -> Result<EvolutionManifest> {
    Ok(serde_json::from_slice(&asset(dir, m, "evolution.json")?)?)
}

fn configuration(app: &DeliveryBootstrap) -> crate::host::HostConfig {
    let v = app.schema_version;
    let schema = Schema {
        min_read: v,
        max_read: v,
        writes: v,
    };
    app.into_host_config(PathBuf::new(), PathBuf::new(), schema, Default::default())
}

fn authenticate(
    state: &TrustState,
    metadata: &SignedUpdateMetadata,
    at: u64,
) -> Result<exact_trust::VerifiedOutcome> {
    let roots: Vec<_> = metadata.root_chain.iter().map(String::as_bytes).collect();
    verify_update(
        state,
        Some(at),
        &roots,
        metadata.timestamp.as_deref().map(str::as_bytes),
        metadata.targets.as_bytes(),
        &RingEd25519Verifier,
        Default::default(),
    )
    .map_err(|e| Error::Trust(e.error))
}

// A recovery snapshot can outlive its short-lived timestamp. Authenticate it only
// as historical evidence. A candidate always has to pass with the current clock.
fn historical(
    state: &TrustState,
    meta: &SignedUpdateMetadata,
    now: u64,
) -> Result<exact_trust::VerifiedOutcome> {
    let issued = match &meta.timestamp {
        Some(ts) => exact_trust::parse_timestamp(ts.as_bytes()).map(|(_, t)| t.issued_at),
        None => exact_trust::parse_targets(meta.targets.as_bytes()).map(|(_, t)| t.issued_at),
    }
    .map_err(Error::Trust)?;
    if issued > now {
        return Err(Error::Schema("recovery snapshot is dated in the future"));
    }
    authenticate(state, meta, issued)
}

fn content(
    dir: &Directory,
    manifest: &BundleManifest,
    dest: Option<&Path>,
) -> Result<Vec<(PathBuf, Blob)>> {
    let mut files = Vec::new();
    for &blob in validated_blobs(&manifest.assets)? {
        let name = encode_hex(blob.sha256);
        let reader = open(dir, &name)?;
        if let Some(root) = dest {
            let path = PathBuf::from("blobs").join(&name);
            let mut file = File::create_new(root.join(&path))?;
            transfer_blob(reader, blob, &mut file)?;
            file.sync_all()?;
            files.push((path, blob));
        } else {
            verify_blob(reader, blob)?;
        }
    }
    Ok(files)
}

fn check_advance(
    id: ReleaseId,
    prior: &SignedUpdateMetadata,
    verified: &exact_trust::VerifiedOutcome,
    release: ReleaseId,
    metadata: &SignedUpdateMetadata,
    now: u64,
) -> Result<()> {
    if release.sequence <= id.sequence {
        return Err(Error::Schema("candidate must follow the recovery sequence"));
    }
    if !metadata.root_chain.starts_with(&prior.root_chain) {
        return Err(Error::Envelope(
            "candidate root history differs from recovery".into(),
        ));
    }
    let mut next = metadata.clone();
    next.root_chain.drain(..prior.root_chain.len());
    authenticate(&verified.next_state, &next, now)?;
    Ok(())
}

fn check_data(
    v: u32,
    old: &BundleManifest,
    new: &BundleManifest,
    old_state: &EvolutionManifest,
    new_state: &EvolutionManifest,
) -> Result<()> {
    if !new.schema.reads(v)
        || !old.schema.reads(v)
        || !old.schema.reads(new.schema.writes)
        || !new.schema.reads(old.schema.writes)
    {
        return Err(Error::Schema(
            "candidate and recovery must read each other's writes and the embedded schema",
        ));
    }
    check_beta_ota_evolution(old_state, new_state)
        .and_then(|_| check_beta_ota_evolution(new_state, old_state))
        .map_err(|e| Error::Envelope(format!("incompatible persisted state: {e:?}")))?;
    Ok(())
}

fn clock() -> Result<u64> {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|t| t.as_secs())
        .map_err(|_| Error::Trust(TrustError::ClockUnavailable))
}

fn asset(dir: &Directory, m: &BundleManifest, name: &str) -> Result<Vec<u8>> {
    let blob = *m
        .assets
        .get(name)
        .ok_or_else(|| Error::MissingAsset(name.into()))?;
    if name == "app.exact" && blob.bytes > BUNDLE_JSON_LIMIT as u64 {
        return Err(Error::Envelope("oversized Linux package".into()));
    }
    let file = open(dir, &encode_hex(blob.sha256))?;
    if name == "evolution.json" {
        let bytes = bounded(file, METADATA_JSON_LIMIT)?;
        verify_blob(&bytes[..], blob)?;
        return Ok(bytes);
    }
    // Binary assets stream to the manifest length. Do not reserve an unverified size.
    let mut bytes = Vec::new();
    transfer_blob(file, blob, &mut bytes)?;
    Ok(bytes)
}

/// With no destination, the candidate is an unsigned bundle manifest. Staging
/// accepts a signed head and the digest of the earlier comparison.
pub fn compare(
    bootstrap: &Path,
    recovery: &Path,
    candidate: &Path,
    stage: Option<(&str, PathBuf)>,
) -> Result<Comparison> {
    let linux = "Use a publisher with Linux support.";
    let needs: PlanNeeds = |_, _, _, _| Ok(());
    compare_with(
        bootstrap,
        recovery,
        candidate,
        stage,
        None,
        needs,
        |_, _, _| Err(linux.into()),
    )
}

/// Keep plan checks in the toolchain that supplies each host.
pub fn compare_with(
    bootstrap: &Path,
    recovery: &Path,
    candidate: &Path,
    stage: Option<(&str, PathBuf)>,
    ios: Option<&dyn PlanCheck>,
    needs: PlanNeeds,
    validate: impl FnOnce(
        &DeliveryBootstrap,
        (&BundleManifest, &[u8]),
        (&BundleManifest, &[u8]),
    ) -> std::result::Result<(), String>,
) -> Result<Comparison> {
    let now = clock()?;
    let raw = input(bootstrap)?;
    let (app, _) = DeliveryBootstrap::parse_for_launch(&raw)?;
    let linux = app.target.starts_with("linux-x86_64/");
    if !linux
        && !matches!(
            app.target.as_str(),
            "ios-arm64" | "android-arm64" | MAC_TARGET
        )
    {
        return Err(Error::Envelope(format!(
            "unsupported update target {}",
            app.target
        )));
    }
    let config = configuration(&app);
    let state = config.bootstrap.into_trust_state();
    let prior: SignedUpdateMetadata = serde_json::from_slice(&input(recovery)?)?;
    let verified = historical(&state, &prior, now)?;
    let (id, old) = verify_head(&verified, prior.manifest.as_bytes(), &config.envelope)?;
    let source = blobs(recovery)?;
    content(&source, &old, None)?;

    let bytes = input(candidate)?;
    let signed = stage
        .as_ref()
        .map(|_| serde_json::from_slice::<SignedUpdateMetadata>(&bytes))
        .transpose()?;
    let manifest_bytes = signed
        .as_ref()
        .map_or(&bytes[..], |m| m.manifest.as_bytes());
    let (release, new) = if let Some(metadata) = &signed {
        let current = authenticate(&state, metadata, now)?;
        let (release, manifest) = verify_head(&current, manifest_bytes, &config.envelope)?;
        check_advance(id, &prior, &verified, release, metadata, now)?;
        (Some(release), manifest)
    } else {
        let m: BundleManifest = serde_json::from_slice(manifest_bytes)?;
        check_envelope(&m, &config.envelope)?;
        (None, m)
    };
    let src = blobs(candidate)?;
    let base = sha256_bytes(&raw);
    let bootstrap_sha256 = encode_hex(base);
    if ios.is_some() && app.target != "ios-arm64" {
        return Err(invalid("select an iOS bootstrap for --ios-build"));
    }
    if linux {
        if std::iter::once(id)
            .chain(release)
            .any(|r| !(1..(1u64 << 53)).contains(&r.sequence))
        {
            return Err(Error::Schema(
                "Linux sequences must be positive and below 2^53",
            ));
        }
        validate(
            &app,
            (&old, &asset(&source, &old, "app.exact")?),
            (&new, &asset(&src, &new, "app.exact")?),
        )
        .map_err(Error::Envelope)?;
    } else if app.target == MAC_TARGET {
        for manifest in [&old, &new] {
            macos::check_files(&app, manifest)?;
            if manifest.schema.writes != app.schema_version
                || !manifest.schema.reads(app.schema_version)
            {
                return Err(Error::Schema("keep the shipped Mac data schema"));
            }
        }
    } else {
        check_data(
            app.schema_version,
            &old,
            &new,
            &evolution(&source, &old)?,
            &evolution(&src, &new)?,
        )?;
        check_plan_needs(
            &app,
            (&source, &old),
            (&src, &new),
            needs,
            ios.map(|build| (build, bootstrap_sha256.as_str())),
        )?;
    }

    let digest = sha256_bytes(manifest_bytes);
    let mut comp = base.to_vec();
    comp.extend(id.sequence.to_be_bytes());
    comp.extend(id.manifest_sha256);
    comp.extend(digest);
    if let Some(build) = ios {
        comp.extend(build.record_sha256());
    }
    let comparison = encode_hex(sha256_bytes(&comp));
    let mut files = vec![];
    if let Some((expected, out)) = stage {
        if expected != comparison {
            return Err(Error::CompatibilityReceipt);
        }
        let parent = out
            .parent()
            .ok_or_else(|| io::Error::other("use a new staging directory"))?;
        let temp = tempfile::tempdir_in(parent)?;
        fs::create_dir(temp.path().join("blobs"))?;
        files = content(&src, &new, Some(temp.path()))?;
        record::sync_dir(&temp.path().join("blobs"))?;
        record::write_bytes(&temp.path().join("candidate.json"), &bytes)?;
        authenticate(&state, signed.as_ref().unwrap(), clock()?)?;
        // create_dir reserves this exact destination even against a second writer.
        fs::create_dir(&out)?;
        if let Err(e) = fs::rename(temp.path().join("blobs"), out.join("blobs")) {
            let _ = fs::remove_dir(&out);
            return Err(e.into());
        }
        if let Err(e) = fs::rename(
            temp.path().join("candidate.json"),
            out.join("candidate.json"),
        ) {
            let _ = fs::rename(out.join("blobs"), temp.path().join("blobs"));
            let _ = fs::remove_dir(&out);
            return Err(e.into());
        }
        files.push((
            PathBuf::from("candidate.json"),
            Blob {
                sha256: sha256_bytes(&bytes),
                bytes: bytes.len() as u64,
            },
        ));
        for (path, _) in &mut files {
            *path = out.join(&*path);
        }
    } else {
        content(&src, &new, None)?;
    }
    Ok(Comparison {
        target: app.target,
        recovery: id,
        release,
        bootstrap_sha256,
        manifest_sha256: encode_hex(digest),
        manifest_bytes: manifest_bytes.len() as u64,
        comparison,
        files,
    })
}
