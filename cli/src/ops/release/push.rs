//! Check a distribution profile or prepare and publish updates.
use super::*;

/// Validate a profile and optional recovery pair without publishing (LLP 1209.002 D2).
fn policy(request: &Request) -> Outcome {
    let profile_raw = request.string("profile").unwrap_or("app-store");
    let profile = match DistributionProfile::parse(profile_raw) {
        Ok(p) => p,
        Err(refusal) => return profile_refusal(profile_raw, refusal),
    };
    if request.path("recovery").is_some() != request.path("candidate").is_some() {
        return Outcome::refused(vec![Diagnostic::new(
            ids::CLI_MISSING_ARGUMENT,
            "Supply both --recovery and --candidate for update admission.",
        )]);
    }
    let mut verdict = "admitted-no-evolution-check";
    if let (Some(rec_path), Some(cand_path)) = (request.path("recovery"), request.path("candidate"))
    {
        #[derive(serde::Deserialize)]
        #[serde(untagged)]
        enum Receipt {
            State(EvolutionManifest),
            Native(exact_module_schema::local::Release),
        }
        let read = |p: &Path| read_json::<Receipt>(p).map_err(|e| format!("{}: {e}", p.display()));
        let (rec, cand) = match (read(&rec_path), read(&cand_path)) {
            (Ok(r), Ok(c)) => (r, c),
            (Err(e), _) | (_, Err(e)) => {
                return Outcome::refused(vec![Diagnostic::new(ids::CLI_ARGUMENT_MALFORMED, e)
                    .fix(super::super::help::step(
                        "push",
                        "Show OTA manifest options",
                    ))]);
            }
        };
        let check = match (rec, cand) {
            (Receipt::State(a), Receipt::State(b)) => check_beta_ota_evolution(&a, &b)
                .map(|_| "rollback-safe")
                .map_err(|e| format!("{e:?}")),
            (Receipt::Native(linked), Receipt::Native(candidate)) => {
                linked.check(&candidate).map(|_| "native-surface-contained")
            }
            _ => Err("Compare two ExactModules.json records or two evolution manifests.".into()),
        };
        verdict = match check {
            Ok(v) => v,
            Err(refusal) => {
                let mut out = Outcome::new(
                    json!({
                        "profile": profile.as_str(),
                        "admitted": false,
                        "published": false,
                        "verdict": format!("{refusal}"),
                    }),
                    format!("push refused: {refusal}"),
                );
                out.findings.push(
                    Diagnostic::new(
                        ids::PUSH_EVOLUTION_REFUSED,
                        format!("The candidate failed the compatibility check: {refusal}"),
                    )
                    .fix(super::super::help::step("push", "Show OTA check options")),
                );
                return out;
            }
        };
    }
    if !request.flag("check") {
        return Outcome::refused(vec![Diagnostic::new(
            ids::PUSH_UNAVAILABLE,
            "This CLI cannot publish over-the-air updates. No update was uploaded.",
        )
        .fix(Fix::command(
            "Check the distribution profile locally without publishing",
            Applicability::PossiblyWrong,
            ["exact", "push", "--check", "--profile", profile.as_str()],
        ))]);
    }
    Outcome::new(
        json!({
            "profile": profile.as_str(),
            "admitted": true,
            "published": false,
            "verdict": verdict,
        }),
        format!(
            "Local check ({}) completed with {verdict}. No update was published.",
            profile.as_str()
        ),
    )
}

/// Publish a Mac build from source or compare prepared releases (LLP 1209.002.000 D3).
pub fn push(request: &Request) -> Outcome {
    let source = ["against", "keys", "commit", "sequence"]
        .iter()
        .any(|arg| request.arg(arg).is_some());
    let configured = request.args.values().all(Option::is_none)
        && request.cwd.join("delivery.json").is_file()
        && contract::Manifest::read(&request.cwd)
            .is_ok_and(|app| app.json["host"]["macos"].is_object());
    if source
        || configured
        || (request.host == Some("macos") && request.path("bootstrap").is_none())
    {
        return mac_push::run(request).unwrap_or_else(|e| refuse(e.to_string()));
    }
    if request.host == Some("macos") {
        let bootstrap = request.path("bootstrap").unwrap();
        if let Err(error) = exact_delivery::prepare::mac_build(&bootstrap) {
            return refuse(format!(
                "Use the Mac release's bundled delivery.json. {error}"
            ));
        }
    }
    let Some(selected) = request.string("ios-build") else {
        return compare(request, None);
    };
    match expressions::Build::load(&request.cwd, selected) {
        Ok(build) => build.receipt(compare(request, Some(&build))),
        Err(error) => expressions::unchecked(refuse(format!(
            "iOS expressions and styles not checked. {error}"
        ))),
    }
}

fn refuse(message: String) -> Outcome {
    Outcome::refused(vec![Diagnostic::new(ids::PUSH_UPDATE_REFUSED, message)
        .lost("No update was staged or published.")
        .fix(super::super::help::step(
            "push",
            "Inspect the check and stage inputs",
        ))])
}

/// A plan that this toolchain cannot read stays pending, as the receipt says.
pub(super) fn plan_needs(
    manifest: &exact_delivery::BundleManifest,
    prior: &[u8],
    plan: &[u8],
    ibc: Option<&[u8]>,
) -> Result<(), String> {
    use exact_plan::collection::{Admission, CollectionPlan};
    if let Some(bytes) = ibc {
        exact_apple_tool::build::delivery::check_ios_bytecode(manifest, bytes)?;
    }
    let read = |bytes: &[u8]| {
        let origin = || {
            CollectionPlan::decode_with_paging(bytes, Admission::Open, |bytes, admission| {
                let read = CollectionPlan::decode_extended;
                CollectionPlan::decode_with_account(bytes, admission, read)
            })
        };
        let plan = exact_plan::Plan::decode(bytes).ok();
        plan.or_else(|| Some(origin().ok()?.into_plan()))
    };
    let prior = read(prior);
    read(plan).map_or(Ok(()), |plan| {
        exact_apple_tool::build::delivery::check_ios_update(prior.as_ref(), &plan, manifest)
    })
}

fn compare(request: &Request, ios: Option<&dyn exact_delivery::prepare::PlanCheck>) -> Outcome {
    if request.path("set").is_some()
        || request.flag("publish")
        || request.string("fleet-sha256").is_some()
    {
        return sets::run(request, ios);
    }
    if request.path("bootstrap").is_none()
        && ios.is_none()
        && !request.flag("stage")
        && request.string("expect").is_none()
        && request.string("out").is_none()
    {
        return policy(request);
    }
    if request.string("profile").is_some() {
        return refuse("Use --profile for a policy check without a bootstrap.".into());
    }
    let (Some(bootstrap), Some(recovery), Some(candidate)) = (
        request.path("bootstrap"),
        request.path("recovery"),
        request.path("candidate"),
    ) else {
        return refuse(
            "Supply --bootstrap, --recovery and --candidate for --check or --stage.".into(),
        );
    };
    let (state, stage) = match (
        request.flag("check"),
        request.flag("stage"),
        request.string("expect"),
        request.string("out"),
    ) {
        (true, false, None, None) => ("checked", None),
        (false, true, Some(digest), Some(out)) if !out.trim().is_empty() => {
            ("staged", Some((digest, request.cwd.join(out))))
        }
        _ => return refuse("Use --check alone, or --stage with --expect and --out.".into()),
    };
    let mut plan_decoding = "pending";
    match exact_delivery::prepare::compare_with(
        &bootstrap,
        &recovery,
        &candidate,
        stage,
        ios,
        plan_needs,
        |app, old, new| {
            exact_linux_api::delivery::package::compare(app, old, new)?;
            plan_decoding = "passed";
            Ok(())
        },
    ) {
        Ok(receipt) => {
            let text = format!(
                "{state} {} against recovery {} with supplied bootstrap {} (provenance unverified). \
                 Plan decoding {plan_decoding}. Comparison {}",
                receipt.target, receipt.recovery.sequence, receipt.bootstrap_sha256, receipt.comparison
            );
            Outcome {
                result: json!({
                    "state":state,"target":receipt.target,"bootstrap_sha256":receipt.bootstrap_sha256,
                    "bootstrap_provenance":"unverified","recovery":receipt.recovery,"release":receipt.release,
                    "manifest_sha256":receipt.manifest_sha256,"manifest_bytes":receipt.manifest_bytes,
                    "comparison":receipt.comparison,"plan_decoding":plan_decoding
                }),
                text,
                artifacts: receipt
                    .files
                    .into_iter()
                    .map(|(path, blob)| exact_op::Artifact {
                        path: path.display().to_string(),
                        bytes: blob.bytes,
                        revision: exact_delivery::encode_hex(blob.sha256),
                    })
                    .collect(),
                ..Outcome::default()
            }
        }
        Err(e) => refuse(format!("Update comparison refused: {e}")),
    }
}
