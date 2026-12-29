//! Build a disposable direct release and publish only its update files.
use super::*;
use crate::ops::signing::signer;
use exact_delivery::prepare::{mac_build, mac_manifest, publish_mac, MAC_TARGET};
use std::fs;
use std::time::{SystemTime, UNIX_EPOCH};

pub(super) fn run(request: &Request) -> signer::Result<Outcome> {
    let mut against = request
        .string("against")
        .map(|path| request.cwd.join(path))
        .ok_or("name the shipped release with --against App.app or its bundled delivery.json")?;
    if request.host.is_none()
        && !contract::Manifest::read(&request.cwd)?.json["host"]["macos"].is_object()
    {
        return Err("name macos after push or configure host.macos in app.json".into());
    }
    if request.flag("stage")
        || request
            .string("profile")
            .is_some_and(|profile| profile != "direct")
        || [
            "bootstrap",
            "recovery",
            "candidate",
            "set",
            "fleet-sha256",
            "ios-build",
        ]
        .iter()
        .any(|name| request.arg(name).is_some())
    {
        return Err(
            "use --against separately from prepared updates and only with the direct profile"
                .into(),
        );
    }
    let publish = match (
        request.flag("check"),
        request.string("keys"),
        request.integer("sequence"),
        request.string("commit"),
        request.string("out"),
    ) {
        (true, None, None, None, None) if !request.flag("publish") => None,
        (false, Some(keys), Some(seq), Some(commit), Some(out)) if !out.trim().is_empty() => {
            Some((keys, seq as u64, commit, request.cwd.join(out)))
        }
        _ => {
            return Err(
                "use --check alone or supply --keys, --sequence, --commit and --out to publish"
                    .into(),
            )
        }
    };
    if against.is_dir() {
        against = against.join("Contents/Resources/delivery.json");
    }
    let installed = mac_build(&against).map_err(|e| format!("{}: {e}", against.display()))?;
    if !request.cwd.join("delivery.json").is_file()
        || std::env::var_os("EXACT_TOOLCHAIN_ROOT").is_some()
    {
        return Err("build the Mac update from a source checkout with the original delivery.json in the app".into());
    }
    let (_temp, resources) =
        exact_macos::build::update_candidate(&request.cwd).map_err(|e| e.to_string())?;
    let manifest = mac_manifest(&installed, &resources)
        .map_err(|e| format!("{e}. Remove the change or ship a new executable."))?;
    let json = serde_json::to_string(&manifest)?;
    let length = json.len();
    let digest = exact_trust::sha256_hex(json.as_bytes());
    if request.string("expect").is_some_and(|hash| hash != digest) {
        return Err("the manifest changed since --check. Review the new manifest digest".into());
    }
    let sequence = if let Some((keys, seq, revision, out)) = publish {
        fs::create_dir_all(&out)?;
        let origin = out.canonicalize()?;
        let keys = request.cwd.join(keys).canonicalize()?;
        if origin.starts_with(&keys) || keys.starts_with(&origin) {
            return Err("keep the release keys separate from the published directory".into());
        }
        let bytes = serde_json::to_vec(&installed)?;
        let now = SystemTime::now().duration_since(UNIX_EPOCH)?.as_secs();
        publish_mac(&origin, &resources, &installed, seq, &manifest, || {
            signer::sign_manifest(&keys, &bytes, json, seq, revision, now)
                .map_err(|e| std::io::Error::other(e.to_string()).into())
        })?;
        Some(seq)
    } else {
        None
    };
    let state = if sequence.is_some() {
        "published"
    } else {
        "checked"
    };
    Ok(Outcome::new(
        json!({
            "state":state, "target":MAC_TARGET, "sequence":sequence, "manifest_sha256":digest,
            "manifest_bytes":length, "bootstrap_provenance":"unverified", "plan_decoding":"pending"
        }),
        format!("{state} Mac update {digest}. Plan decoding pending."),
    ))
}
