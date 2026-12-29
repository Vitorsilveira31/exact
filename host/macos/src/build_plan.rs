//! What `exact build macos --plan` checks without building.
use super::*;

fn permits_helper(options: &MacosBuildOptions) -> bool {
    use exact_toolchain_api::DistributionProfile::Direct;
    !options.unsigned && matches!(options.profile, None | Some(Direct))
}

/// Check a distribution mode that cannot sign a nested executable.
pub fn require_no_helper(app_dir: &Path) -> Result<(), String> {
    if let Some(reason) = crate::resources::helper_blocker(app_dir, false, false, false)? {
        return Err(reason.into());
    }
    Ok(())
}

pub(super) fn admit_helpers(
    app: &Path,
    options: &MacosBuildOptions,
    use_pack: bool,
) -> Result<(), BuildError> {
    let signed_direct = permits_helper(options);
    if signed_direct && !use_pack {
        return Ok(());
    }
    let reason = crate::resources::helper_blocker(app, signed_direct, options.release, use_pack)
        .map_err(BuildError::Admission)?;
    if let Some(reason) = reason {
        return Err(BuildError::Admission(reason.into()));
    }
    Ok(())
}

pub(super) fn account_signing() -> String {
    format!("{ACCOUNT_SIGNING_REMEDY} Use --unsigned instead of --sign-identity, then embed the profile and sign the bundle.")
}

/// The settings of signed updates, if this kind of product can have them. A host pack is one Core
/// archive, so it also refuses the other apps that need more.
pub(super) fn admit_updates(
    app_dir: &Path,
    (header, sources): (&mut String, &mut Vec<PathBuf>),
    packages: &local::Packages,
    origin: bool,
    use_pack: bool,
) -> Result<Option<Vec<u8>>, String> {
    reject_if!(use_pack && packages.mac_widgets.is_some() =>
        "host.macos.widgetBundle needs a dedicated build. Omit the host pack options.".into());
    let updates = delivery::prepare(app_dir, header, sources, packages)
        .map_err(|e| format!("configure Mac updates: {e}"))?;
    reject_if!(updates.is_some() && origin =>
        "macOS signed updates require an ordinary plan. Remove delivery.json from this Origin build.".into());
    reject_if!(use_pack && (origin || updates.is_some() || app_has_worlds(app_dir)?) =>
        "macOS host packs need a single Core archive. Omit host-pack flags for Origin, delivery or Metal world builds.".into());
    Ok(updates)
}

/// Refuse what the build refuses in the source, and list what it needs to sign.
pub fn record_signing_plan(
    result: &mut serde_json::Value,
    app_dir: &Path,
    options: &MacosBuildOptions,
    use_pack: bool,
    blockers: &mut Vec<String>,
) -> Result<Option<&'static str>, BuildError> {
    let app_dir = &resolve(app_dir)?;
    let config = configured(app_dir, options)?;
    result["info_plist"] = serde_json::json!(config.info_keys);
    // Plans inspect destinations without opening any resource files.
    if let Some(reason) = crate::resources::helper_blocker(
        app_dir,
        permits_helper(options),
        options.release,
        use_pack,
    )
    .map_err(BuildError::Admission)?
    {
        blockers.push(reason.into());
    }
    let (plan, map, envelope, account) = compile_mapped_app(None, app_dir, None)?;
    let (whole, sites) = match map.unpruned() {
        Some((plan, map)) => (plan, map),
        None => (&plan, &map),
    };
    let origin = envelope.is_some();
    crate::admit::check_build_plan(
        whole,
        app_dir,
        sites,
        origin,
        account.is_some(),
        options.release,
    )
    .map_err(|refusals| presentation(whole.clone(), sites.clone(), refusals))?;
    let standalone = !use_pack && !origin;
    config
        .admit_document(&plan, standalone)
        .map_err(|r| presentation(plan.clone(), map.clone(), vec![r]))?;
    let (manifest, _) = admit_manifest(
        mapped_manifest(app_dir, Some(&map)).map_err(BuildError::Admission)?,
        &plan,
        standalone,
        !use_pack && account.is_some(),
        options.release,
    )
    .map_err(BuildError::Admission)?;
    if use_pack && crate::calls::live_queries(&plan, app_dir, &config) {
        return Err(BuildError::Admission(
            exact_apple_tool::build::queries::MAC_STANDALONE.into(),
        ));
    }
    if use_pack && config.store {
        crate::calls::store_package(app_dir, &config, use_pack).map_err(BuildError::Admission)?;
    }
    let packages = local::macos(&plan, app_dir).map_err(BuildError::Admission)?;
    let unused = (&mut String::new(), &mut Vec::new());
    admit_updates(app_dir, unused, &packages, origin, use_pack).map_err(BuildError::Admission)?;
    local::check_apple_client(&plan, &manifest.json, &config.bundle_id)
        .map_err(BuildError::Admission)?;
    let groups = app_groups(&manifest);
    if let Err(error) = check_signing(options, packages.needs_profile(), account.is_some())
        .and_then(|_| check_groups(&groups, options, packages.needs_profile()))
    {
        blockers.push(error.to_string());
    }
    if packages.needs_profile() || !groups.is_empty() {
        result["entitlements"] = crate::plist::module_entitlements(
            &packages,
            &config.bundle_id,
            !options.release,
            &groups,
        )
        .into();
    }
    if blockers.is_empty() && options.unsigned && (packages.needs_profile() || provisioned(&groups))
    {
        result["steps"] = serde_json::json!([EXTERNAL_PROFILE]);
        return Ok(Some(EXTERNAL_PROFILE));
    }
    Ok(None)
}

pub(super) fn check_signing(
    options: &MacosBuildOptions,
    profile: bool,
    account: bool,
) -> Result<(), BuildError> {
    let identity = options.signing_identity.is_some();
    if profile && (!options.unsigned || identity) {
        return Err(BuildError::ExternalSigning);
    }
    if account && identity {
        return Err(BuildError::Admission(account_signing()));
    }
    Ok(())
}

pub(super) fn app_groups(manifest: &contract::Manifest) -> Vec<&str> {
    manifest.json["host"]["macos"]["appGroups"]
        .as_array()
        .into_iter()
        .flatten()
        .filter_map(|id| id.as_str())
        .collect()
}

pub(super) fn provisioned(groups: &[&str]) -> bool {
    groups.iter().any(|id| id.starts_with("group."))
}

pub(super) fn check_groups(
    groups: &[&str],
    options: &MacosBuildOptions,
    needs_profile: bool,
) -> Result<(), BuildError> {
    let Some(first) = groups.first() else {
        return Ok(());
    };
    let mut teams = groups
        .iter()
        .filter(|id| !id.starts_with("group."))
        .filter_map(|id| id.split_once('.').map(|(team, _)| team));
    if let Some(team) = teams.next() {
        if teams.any(|other| other != team) {
            return Err(BuildError::Admission(
                "Use one signing team for all entries in host.macos.appGroups.".into(),
            ));
        }
    }
    let identity = package::identity(options.signing_identity.as_deref());
    if let Some(group) = groups.iter().find(|id| id.starts_with("group.")) {
        if !options.unsigned || identity.is_some() {
            return Err(BuildError::GroupProfile(format!("App Group {group} requires external signing. Run exact build macos --release --unsigned, embed a provisioning profile authorizing the app's entitlements and sign with the emitted plist.")));
        }
    } else if !needs_profile && (options.unsigned || matches!(identity, None | Some("-"))) {
        return Err(identity_required(first));
    }
    Ok(())
}

fn identity_required(group: &str) -> BuildError {
    BuildError::GroupIdentity(format!("App Group {group} requires its team's signature. Run exact build macos --release --sign-identity <identity> with that team's identity."))
}

pub(super) fn verify_team(group: &str, output: &str) -> Result<(), BuildError> {
    let team = group.split_once('.').unwrap().0;
    if output
        .lines()
        .find_map(|line| line.strip_prefix("TeamIdentifier="))
        == Some(team)
    {
        Ok(())
    } else {
        Err(identity_required(group))
    }
}
