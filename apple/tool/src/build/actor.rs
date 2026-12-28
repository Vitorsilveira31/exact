//! Standalone products link the selected source into a private archive.
use super::{app_bytecode, BuildAction, Failure, Options, Product};
use exact_apple_stamp::SdkTarget;
use exact_op::{Outcome, Request};
use serde_json::json;
use std::path::Path;

pub fn check(plan: &exact_plan::Plan, map: &contract::SourceMap) -> Result<(), String> {
    check_module(plan, map, false)
}

pub fn check_module(
    plan: &exact_plan::Plan,
    map: &contract::SourceMap,
    release: bool,
) -> Result<(), String> {
    app_bytecode::resolve(map.compiled_app_root(), plan, map, !release, false).map(drop)
}

/// Link the app of `exact dev ios` that no prebuilt host runs. The next build in `out` keeps the
/// executable while nothing that the link reads changes.
pub fn link_interactive(app: &Path, out: &Path) -> super::Result<Product> {
    if !out.exists() {
        crate::first_build();
    }
    let action = BuildAction::LinkPath {
        core: true,
        out: Some(out),
    };
    Options::development(true).link_standalone("actor", &app.join("app.contract"), action)
}

pub fn link(request: &Request) -> super::Result<Outcome> {
    let (sdk, mut outcome) =
        exact_apple_stamp::classify::standalone_plan(request).map_err(Failure::check)?;
    return_if!(request.flag("plan") => Ok(outcome));
    let simulator = sdk == SdkTarget::Simulator;
    let out = request
        .string("out")
        .map(|p| request.cwd.join(p))
        .unwrap_or_else(|| request.cwd.join(".exact/build/ios").join(sdk.as_str()));
    let options = if request.flag("release") {
        Options::release(simulator)
    } else {
        Options::development(simulator)
    };
    let product = options.link_standalone(
        "actor",
        &request.cwd.join("app.contract"),
        BuildAction::LinkPath {
            core: true,
            out: Some(&out),
        },
    )?;
    if !simulator {
        super::publication::signing_artifacts(&mut outcome, &product)?;
    }
    outcome.result["bundle"] = json!(product.bundle);
    outcome.result["signed"] = json!(simulator);
    outcome.text = format!("Linked {}", product.bundle.display());
    Ok(outcome)
}
