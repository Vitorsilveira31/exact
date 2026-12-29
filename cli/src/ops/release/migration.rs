//! Exact 2 source migration (LLP 1209.008 D4).
use super::super::check::located;
use super::*;

pub fn migrate(request: &Request) -> Outcome {
    let inventory = request.flag("stability-inventory");
    let write = request.flag("write");
    let from_exact2 = write || (!inventory && request.flag("from-exact2"));
    let mut checklist = Vec::new();
    if write {
        if let Err(findings) = rewrite(request, &mut checklist) {
            return Outcome::refused(findings);
        }
    } else if !inventory {
        checklist.extend(include_str!("migration.txt").lines().map(String::from));
        if from_exact2 {
            let project = request.cwd.join(request.target.as_deref().unwrap_or("."));
            if let Err(error) = migration_checklist(&project, &mut checklist) {
                let message = format!("Cannot inspect {}: {error}", project.display());
                return Outcome::refused(vec![Diagnostic::new(ids::CHECK_FINDING, message)]);
            }
        }
    }
    let text = if inventory {
        let count = STABILITY_INVENTORY.len();
        format!("1.0 stability inventory: {count} surface families")
    } else {
        checklist.join("\n")
    };
    Outcome::new(
        json!({
            "from_exact2": from_exact2,
            "stability_inventory": inventory.then_some(STABILITY_INVENTORY),
            "os_support_policy": BETA_OS_SUPPORT_POLICY,
            "checklist": checklist,
        }),
        text,
    )
}

fn rewrite(request: &Request, checklist: &mut Vec<String>) -> Result<(), Vec<Diagnostic>> {
    let refuse = |reason| vec![Diagnostic::new(ids::CHECK_FINDING, reason)];
    let usage = || refuse("Run `exact migrate <file.contract> --write` on one source file.".into());
    let file = request.target.as_deref().ok_or_else(usage)?;
    if !file.ends_with(".contract") || request.flag("stability-inventory") {
        return Err(usage());
    }
    let path = request.cwd.join(file);
    let io = |e| refuse(format!("{file}: {e}"));
    let before = std::fs::read_to_string(&path).map_err(io)?;
    let mut session = contract::CompileSession::new();
    let after = session.migrate_path_source(&path, &before).map_err(|es| {
        let mut finding = located(file, &before);
        es.into_iter()
            .map(|e| finding(&e.into()))
            .collect::<Vec<_>>()
    })?;
    let action = if before == after {
        "unchanged"
    } else {
        super::super::fix::write_source(&path, &before, &after)
            .map_err(|why| refuse(format!("{file}: {why}")))?;
        "migrated"
    };
    checklist.push(format!("{file}: {action}"));
    if before.contains("task") {
        checklist.extend(session.migration_task_warnings(&path, [(path.clone(), before, after)]));
    }
    Ok(())
}

pub(super) fn migration_checklist(root: &Path, steps: &mut Vec<String>) -> std::io::Result<()> {
    let policy = contract::WorkspacePolicy::new(root, 16 * 1024 * 1024, usize::MAX)?;
    for issue in contract::Manifest::authored_diagnostics(&policy) {
        steps.push(format!("app.json#{}: {}", issue.pointer, issue.remedy));
    }
    let (_, files, truncated) = policy.list_contract_files(None, usize::MAX, 128, usize::MAX)?;
    let mut session = contract::CompileSession::with_workspace_policy(policy.clone());
    let mut edits = Vec::new();
    let mut has_tasks = false;
    for file in files {
        let (path, _, source) = policy.read_relative_file(&file, policy.max_file_bytes())?;
        has_tasks |= source.contains("task");
        let after = match session.migrate_path_source(&path, &source) {
            Ok(after) => after,
            Err(errors) => {
                steps.extend(contract::migration_refusals(&file, &source, errors));
                continue;
            }
        };
        let start = steps.len();
        let mut sounds = Vec::new();
        session.set_contract_overlay(&path, after.as_str());
        match session.compile_path_all(&path, false) {
            Ok((plan, _)) => {
                let missing = music_without_host(&plan);
                if !missing.is_empty() {
                    steps.push(format!(
                        "{file}: no host runs {}. On standalone iOS, macOS, Android and web, run `exact module install audio` for timed samples. On standalone iOS, Android and web, run `exact module install midi` for notes from a keyboard.",
                        missing.join(", ")
                    ));
                }
                sounds = sound_steps(&file, &plan);
            }
            Err(errors) => steps.extend(errors.into_iter().filter_map(|e| {
                (matches!(
                    e.id.as_str(),
                    "contract-use-standard-unavailable" | "contract-module-stream-unsupported"
                ) || e.id == "contract-use-unknown" && e.message.starts_with("`@exact/"))
                .then(|| format!("{file}: {}", e.message))
            })),
        }
        session.clear_contract_overlays();
        let status = if after == source {
            "unchanged"
        } else {
            edits.push((path, source, after));
            "ready for `exact migrate --write`."
        };
        if steps.len() == start {
            steps.push(format!("{file}: {status}"));
        }
        steps.append(&mut sounds);
    }
    if has_tasks {
        steps.extend(session.migration_task_warnings(policy.root(), edits));
    }
    if truncated {
        steps.push("The directory walk reached its depth limit. Run the checklist in the remaining subdirectory.".into());
    }
    Ok(())
}

/// The music built-ins in `plan` that every host refuses.
fn music_without_host(plan: &exact_plan::Plan) -> Vec<String> {
    let host = |name: &str| plan.module_named(name).is_none() && plan.fetch_named(name).is_none();
    let reads =
        |name: &str| host(name) && plan.resources.iter().any(|r| plan.str(r.source) == name);
    let runs = |name: &str| host(name) && exact_core_plan::any_command(plan, |c, _| c == name);
    let mut names = Vec::new();
    if !plan.sequences.is_empty() {
        names.push("`sequence`".into());
    }
    let sources = ["exactTransport", "exactMIDI"]
        .into_iter()
        .filter(|name| reads(name));
    let commands = ["requestMIDIAccess", "sendMIDI"]
        .into_iter()
        .filter(|name| runs(name));
    names.extend(sources.chain(commands).map(|name| format!("`{name}()`")));
    names
}

/// What `file` must change for its sounds to play, and the hosts that refuse them.
fn sound_steps(file: &str, plan: &exact_plan::Plan) -> Vec<String> {
    let mut steps = Vec::new();
    let plays = |name: &str| {
        plan.module_named(name).is_none() && exact_core_plan::any_command(plan, |c, _| c == name)
    };
    if plan.sounds.is_empty() && (plays("playSound") || plays("playSounds")) {
        steps.push(format!(
            "{file}: it plays a sound but declares no `sound`, so nothing is heard and `exact check web` refuses it. Declare each WAV file, for example `sound \"assets/kick.wav\"`."
        ));
    }
    let refusing = hosts_refusing_sounds(plan);
    if !refusing.is_empty() {
        steps.push(format!(
            "{file}: `exact check` refuses its sounds on {}. To ship there, move them to a component file that you import `by platform`, and add a file without sounds for each of these hosts.",
            refusing.join(", ")
        ));
    }
    steps
}

/// The native hosts whose engine links lack a sound that `plan` uses.
/// Windows also has a list of commands of its own, which it checks first.
fn hosts_refusing_sounds(plan: &exact_plan::Plan) -> Vec<&'static str> {
    use exact_core_plan::{AdmissionHost, StyleColumn};
    if !exact_core_plan::sounds_required(plan) {
        return Vec::new();
    }
    let windows = exact_core_link::dynamic_desktop(StyleColumn::Neutral);
    [
        ("iOS", contract::target_links("ios", plan)),
        ("macOS", contract::target_links("macos", plan)),
        ("Android", contract::target_links("android", plan)),
        (
            "Linux",
            (exact_linux_api::providers::links(plan), AdmissionHost::Gtk),
        ),
        ("Windows", (windows, AdmissionHost::Portable)),
    ]
    .into_iter()
    .filter(|(_, (links, host))| {
        let admission = links.admit_on(*host, plan, |_, _| {});
        admission.is_ok_and(|a| {
            a.missing.keys().any(|key| {
                key == "table.sounds"
                    || key
                        .strip_prefix("command.")
                        .is_some_and(|name| exact_plan::SOUND_COMMANDS.contains(&name))
            })
        })
    })
    .map(|(name, _)| name)
    .collect()
}
