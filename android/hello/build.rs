use exact_core_plan::vocab::NodeType;
use exact_plan::{Plan, PlanError};
use sha2::{Digest, Sha256};
use std::{env, fs, path::PathBuf};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    println!("cargo::rustc-check-cfg=cfg(exact_core_product, exact_text_root, exact_text_root_admission)");
    println!("cargo::rerun-if-env-changed=EXACT_ANDROID_PLAN");
    let file = env::var_os("EXACT_ANDROID_PLAN");
    // Only the test of the fixed text's session supplies a plan on another system.
    if env::var("CARGO_CFG_TARGET_OS")? != "android" && file.is_none() {
        return Ok(());
    }
    let file = file.ok_or("build Hello with exact-android-tool")?;
    // Cargo reruns for a missing input. A source file cannot contain this path.
    let name = file.to_str().filter(|s| !s.contains(['\n', '\r']));
    let watched = name.unwrap_or("build.rs/unwatchable-plan");
    println!("cargo::rerun-if-changed={watched}");
    let bytes = fs::read(&file)?;
    // The tool signs the plan it staged only if it is the one this script admitted.
    let digest = Sha256::digest(&bytes);
    println!("cargo::rustc-env=EXACT_ANDROID_PLAN_SHA256={digest:x}");
    // The packages of the engine read this variable, and only this script can read the plan.
    println!("cargo::rerun-if-env-changed=EXACT_ORIGIN_CODE");
    let given = env::var_os("EXACT_ORIGIN_CODE");
    let plan = Plan::decode(&bytes).map_err(|e| {
        let fix = match (&e, &given) {
            // This script's own decoder has only the parts that the variable names.
            (PlanError::UnadmittedTable { .. }, Some(_)) => {
                ". Unset EXACT_ORIGIN_CODE, and this script names the value for the plan"
            }
            _ => "",
        };
        format!("decode the compiled Hello plan: {e}{fix}")
    })?;
    let mut code = exact_core_link::archive_code(&plan);
    code.paged = true;
    let code = code.to_string();
    if given.is_none_or(|given| given != *code) {
        return Err(format!("Set EXACT_ORIGIN_CODE to `{code}` for the plan in EXACT_ANDROID_PLAN, or build Hello with exact-android-tool").into());
    }
    let mut missing = Vec::new();
    if !plan.resources.is_empty() || !plan.fetches.is_empty() || !plan.mutations.is_empty() {
        missing.push("requests");
    }
    if plan
        .nodes
        .iter()
        .any(|node| node.node_type == NodeType::List as u8)
    {
        missing.push("lists");
    }
    if !missing.is_empty() {
        return Err(format!(
            "Hello's product links do not admit its plan: missing links: {}; supply these capability links",
            missing.join(", ")
        )
        .into());
    }
    let links = exact_core_link::emit(&plan)
        .map_err(|e| format!("Hello's product links do not admit its plan: {e}"))?;
    let dir = PathBuf::from(env::var_os("OUT_DIR").ok_or("Cargo did not supply OUT_DIR")?);
    fs::write(dir.join("links.rs"), links).map_err(Into::into)
}
