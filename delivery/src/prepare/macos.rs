//! The Mac build supplies the exact plan, drawings and optional bytecode it would install.
use super::*;
use crate::{FEATURE_HOSTS, MAC_HOST, VECTORS};

pub const MAC_TARGET: &str = "macos-arm64";

pub fn mac_build(path: &Path) -> Result<DeliveryBootstrap> {
    let (app, _) = DeliveryBootstrap::parse_and_validate_at(&input(path)?, clock()?)?;
    if app.target != MAC_TARGET || !app.linked_capabilities.contains(MAC_HOST) {
        return Err(invalid("use a built macos-arm64 delivery.json with linked_capabilities from Contents/Resources"));
    }
    Ok(app)
}

pub(super) fn check_files(app: &DeliveryBootstrap, manifest: &BundleManifest) -> Result<()> {
    let [host, _] = &FEATURE_HOSTS;
    let assets = &manifest.assets;
    let files = manifest
        .linked_capabilities
        .iter()
        .filter(|name| name.starts_with(host.plan));
    if !app.linked_capabilities.contains(MAC_HOST)
        || !manifest.linked_capabilities.contains(MAC_HOST)
        || !assets.contains_key(host.asset)
        || !assets.contains_key(VECTORS)
        || !files.eq(&host.plan_files(assets))
    {
        return Err(invalid(
            "use linked_capabilities, plan.bin and vectors.bin from the same Mac build",
        ));
    }
    if app
        .linked_capabilities
        .contains("host.macos.v1.core.ibex_carrier")
        && !assets.contains_key("app.ibc")
    {
        return Err(invalid("the installed Mac app requires app.ibc"));
    }
    Ok(())
}

pub fn mac_manifest(installed: &DeliveryBootstrap, resources: &Path) -> Result<BundleManifest> {
    // Only grants and linked features can differ. The envelope checks both as subsets.
    let mut build = mac_build(&resources.join("delivery.json"))?;
    let v = build.schema_version;
    let manifest = BundleManifest {
        target: build.target.clone(),
        runtime_abi: build.runtime_abi,
        plan_format: build.plan_format,
        grants: std::mem::replace(&mut build.grants, installed.grants.clone()),
        linked_capabilities: std::mem::replace(
            &mut build.linked_capabilities,
            installed.linked_capabilities.clone(),
        ),
        schema: Schema {
            min_read: v,
            max_read: v,
            writes: v,
        },
        assets: serde_json::from_slice(&input(&resources.join("delivery-assets.json"))?)?,
        plan_requirements: None,
    };
    if let Err(error) = check_envelope(&manifest, &configuration(installed).envelope) {
        if !matches!(&error, Error::Envelope(reason) if reason.starts_with("capability ")) {
            return Err(error);
        }
        // One change can require several features, such as native hints and tooltips.
        let missing = manifest
            .linked_capabilities
            .difference(&installed.linked_capabilities)
            .filter(|name| !name.starts_with(crate::MAC_PLAN))
            .map(|name| {
                let Some(feature) = name.strip_prefix(MAC_HOST) else {
                    return name.as_str();
                };
                if feature.starts_with(".expression#") || feature.starts_with(".expressions#") {
                    "the expression code required by this update"
                } else {
                    feature.strip_prefix(".kind.").unwrap_or(name)
                }
            })
            .collect::<std::collections::BTreeSet<_>>();
        if !missing.is_empty() {
            return Err(invalid(format!(
                "the installed Mac app lacks {}",
                missing.into_iter().collect::<Vec<_>>().join(", ")
            )));
        }
        return Err(error);
    }
    if &build != installed {
        return Err(invalid(
            "use the same delivery.json as the shipped Mac build",
        ));
    }
    check_files(installed, &manifest)?;
    for (name, blob) in &manifest.assets {
        if !matches!(name.as_str(), "plan.bin" | VECTORS | "app.ibc") {
            return Err(invalid(format!("unexpected Mac update asset {name}")));
        }
        verify_blob(open_input(&resources.join(name))?, *blob)?;
    }
    Ok(manifest)
}

/// Serialize writers across sequence reservation and replacement of the head.
pub fn publish_mac(
    origin: &Path,
    resources: &Path,
    installed: &DeliveryBootstrap,
    sequence: u64,
    manifest: &BundleManifest,
    sign: impl FnOnce() -> Result<Vec<u8>>,
) -> Result<()> {
    let _lock = record::transaction(origin)?;
    let blobs = Directory::open(origin)?.ensure("blobs")?;
    let head = origin.join("update.json");
    if let Some(file) = record::open(&head)? {
        let current: SignedUpdateMetadata =
            serde_json::from_slice(&bounded(file, METADATA_JSON_LIMIT)?)?;
        let config = configuration(installed);
        let verified = historical(&config.bootstrap.into_trust_state(), &current, clock()?)?;
        let (id, _) = verify_head(&verified, current.manifest.as_bytes(), &config.envelope)?;
        if id.sequence >= sequence {
            return Err(invalid("choose a sequence above the published Mac release"));
        }
    }
    let signed = sign()?;
    for (name, blob) in &manifest.assets {
        let hash = encode_hex(blob.sha256);
        if let Some(existing) = blobs.open_file(&hash, false)? {
            verify_blob(existing, *blob)?;
        } else {
            let mut file = tempfile::NamedTempFile::new_in(origin.join("blobs"))?;
            transfer_blob(open_input(&resources.join(name))?, *blob, &mut file)?;
            file.as_file().sync_all()?;
            file.persist_noclobber(origin.join("blobs").join(hash))
                .map_err(|e| e.error)?;
        }
    }
    blobs.sync()?;
    record::write_bytes(&head, &signed)
}
