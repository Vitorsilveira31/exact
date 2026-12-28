//! File offers are independent of uploads. The bytecode may omit their read grants.
use exact_grants::{Grant, GrantSet, Operation};

pub fn drag_files(plan: &exact_plan::Plan) -> bool {
    crate::classify::uses_any_prop(plan, &[exact_schema::PropId::TransferFiles])
}

/// A literal list of pictures or temporary files needs no installed grants.
/// Computed paths can reach app:/data/ and are checked again at lift.
pub fn needs_drag_reads(plan: &exact_plan::Plan) -> bool {
    use exact_plan::{bytecode::instructions_of, BindingKind, Opcode, StrId};
    plan.bindings.iter().any(|binding| {
        if binding.kind != BindingKind::Prop
            || binding.id != exact_schema::PropId::TransferFiles as u16
        {
            return false;
        }
        let mut code = instructions_of(plan.code_at(binding.expr));
        while let Some(Ok(step)) = code.next() {
            match step.op {
                Opcode::Str => {
                    let path = plan.str(StrId(step.args[0] as u32));
                    if !path.starts_with("assets/") && !path.starts_with("app:/tmp/") {
                        return true;
                    }
                }
                // The final map encodes the list for transfer. A map in the
                // author's expression can replace even a literal picture path.
                Opcode::List => {
                    use Opcode::*;
                    return !code
                        .map(|step| step.ok().map(|s| s.op))
                        .eq([Map, LoadLocal, Call, Str, Concat, Str, Call, Return]
                            .map(Option::Some));
                }
                _ => return true,
            }
        }
        true
    })
}

fn read_paths(grants: &GrantSet) -> Vec<String> {
    grants
        .iter()
        .filter_map(|g| match g {
            Grant::FsRead(prefix) => Some(prefix.components().join("/")),
            _ => None,
        })
        .collect()
}

pub fn drag_reads(
    plan: &exact_plan::Plan,
    map: &contract::SourceMap,
) -> Result<Vec<String>, String> {
    if !drag_files(plan) {
        return Ok(Vec::new());
    }
    let grants = read_grants(map.compiled_app_root())?;
    let mut reads = read_paths(&grants);
    reads.retain(|path| path == "app:" || path == "app:/data" || path.starts_with("app:/data/"));
    reads.sort_unstable();
    reads.dedup();
    for path in map.drag_paths() {
        let name = &path.text;
        if !name.starts_with("app:")
            || name.starts_with("app:/tmp/")
            || (!path.whole && "app:/tmp/".starts_with(name))
        {
            continue;
        }
        let granted = if path.whole {
            grants.permits(&Operation::FsRead { path: name.clone() })
        } else {
            let start = if "app:/data/".starts_with(name) {
                "app:/data/"
            } else {
                name
            };
            reads.iter().any(|prefix| {
                let folder = format!("{prefix}/");
                start.starts_with(&folder) || prefix.starts_with(start)
            })
        };
        if !granted {
            return Err(format!("A link drags `{name}`, which app.ts does not let the app read. Add a line such as `fs.read app:/data` to its `grants`."));
        }
    }
    Ok(reads)
}

/// Shared development hosts use the same executable for apps with different grants.
/// `shares_on` names the host if its share sheet delivers app files. Without one, the bundle has
/// no table for it, and a changed grant does not refuse an update.
pub fn stage_file_reads(
    bundle: &std::path::Path,
    plan: &exact_plan::Plan,
    map: &contract::SourceMap,
    shares_on: Option<&str>,
) -> Result<(), String> {
    let drag = needs_drag_reads(plan)
        .then(|| drag_reads(plan, map))
        .transpose()?;
    stage(&bundle.join("ExactDragReads.json"), drag)?;
    let reads = shares_on.map_or_else(GrantSet::none, |host| map.share_reads(plan, host));
    stage(
        &bundle.join("ExactShareReads.json"),
        (!reads.is_empty()).then(|| read_paths(&reads)),
    )
}

fn stage(path: &std::path::Path, reads: Option<Vec<String>>) -> Result<(), String> {
    if let Some(reads) = reads {
        let data = serde_json::to_vec(&reads).map_err(|e| e.to_string())?;
        crate::fs_confined::write_file_mode(path, &data, false).map_err(|e| e.to_string())?;
    } else if let Err(error) = std::fs::remove_file(path) {
        if error.kind() != std::io::ErrorKind::NotFound {
            return Err(error.to_string());
        }
    }
    Ok(())
}

fn read_grants(root: &std::path::Path) -> Result<GrantSet, String> {
    let entry = root.join("app.ts");
    let lines = if entry.is_file() {
        let file = entry.canonicalize().map_err(|e| e.to_string())?;
        if !file.starts_with(root.canonicalize().map_err(|e| e.to_string())?) {
            return Err("Keep app.ts inside the app directory.".into());
        }
        let source = std::fs::read_to_string(file).map_err(|e| e.to_string())?;
        exact_js_admit::check_app_grants(&source)
            .map_err(|e| e.message)?
            .map_or(String::new(), |export| export.files.join("\n"))
    } else {
        String::new()
    };
    GrantSet::parse(&lines)
}

#[cfg(all(test, unix))]
#[test]
fn drag_grants_follow_the_project_alias_but_stay_in_the_project() {
    use std::os::unix::fs::symlink;
    let dir = tempfile::tempdir().unwrap();
    let project = dir.path().join("project");
    let alias = dir.path().join("alias");
    std::fs::create_dir(&project).unwrap();
    symlink(&project, &alias).unwrap();
    let entry = project.join("app.ts");
    std::fs::write(&entry, r#"export const grants = "fs.read app:/data/mail";"#).unwrap();
    read_grants(&alias).unwrap();
    let outside = dir.path().join("outside.ts");
    std::fs::rename(&entry, &outside).unwrap();
    symlink(outside, entry).unwrap();
    assert!(matches!(read_grants(&alias), Err(message) if message.contains("inside the app")));
}

#[test]
fn only_a_share_that_can_send_an_app_path_installs_manifest_reads() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    let manifest = serde_json::json!({
        "app": {"id":"org.example.words", "name":"Words"},
        "grants": ["fs.read app:/data", "fs.write app:/cache", "storage.files"]
    });
    std::fs::write(root.join("app.json"), manifest.to_string()).unwrap();
    let path = root.join("ExactShareReads.json");
    for (args, selected) in [
        ("files=[file]", true),
        (r##"files=["#card"]"##, false),
        (r#"files=["app:/data/words.csv"]"#, true),
        (r#"text="Words""#, false),
    ] {
        let source = format!(
            r#"component App:
  state file = "app:/cache/no.csv"
  action send:
    share({args})
  view:
    button "Share" press=send id="card"
"#
        );
        let (plan, map) =
            contract::compile_path_source_mapped(&root.join("app.contract"), &source).unwrap();
        stage_file_reads(root, &plan, &map, Some("ios")).unwrap();
        assert!(!root.join("ExactDragReads.json").exists());
        if selected {
            assert_eq!(std::fs::read_to_string(&path).unwrap(), r#"["app:/data"]"#);
        } else {
            assert!(!path.exists());
        }
    }
}

#[test]
fn only_a_host_that_can_run_the_file_share_installs_its_read_table() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    let manifest =
        r#"{"app":{"id":"org.example.words","name":"Words"},"grants":["fs.read app:/data"]}"#;
    std::fs::write(root.join("app.json"), manifest).unwrap();
    for (guard, delivered) in [
        ("page.canShareFiles", true),
        (r#"page.platform == "web""#, false),
    ] {
        let source = format!(
            r#"type Page = {{ canShareFiles: bool, platform: string }}
component App:
  resource page = exactPage() as shape Page
  action send:
    if {guard}:
      share(files=["app:/data/words.csv"])
  view:
    button "Share" press=send
"#
        );
        let (plan, map) =
            contract::compile_path_source_mapped(&root.join("app.contract"), &source).unwrap();
        contract::check_plan_target(&plan, "ios", Some(&map), &root.join("app.contract")).unwrap();
        for (shares_on, staged) in [(Some("ios"), delivered), (None, false)] {
            stage_file_reads(root, &plan, &map, shares_on).unwrap();
            let table = root.join("ExactShareReads.json");
            assert_eq!(table.exists(), staged, "{guard} on {shares_on:?}");
        }
    }
}
