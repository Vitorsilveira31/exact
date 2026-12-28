//! Release APKs of a probe app that differ only by a fault in one Kotlin file of the host.
use super::device::repo_root;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;

/// Source text that stands once in the file, and its replacement.
pub type Fault<'a> = (&'a str, &'a str);

/// Builds the app with an unchanged copy of `file`, a path below `exact/android`, then once with
/// each fault. All builds take their other sources from the selection of `build.sh`.
pub fn build_apks(app: &Path, file: &str, faults: &[Fault], flags: &[&str]) -> Vec<PathBuf> {
    let original = repo_root()
        .join("android/hybrid/app/src/main/java/exact/android")
        .join(file);
    let source = fs::read_to_string(&original).unwrap();
    let mut texts = vec![source.clone()];
    for (anchor, fault) in faults {
        assert_eq!(source.matches(anchor).count(), 1, "{file}: {anchor}");
        texts.push(source.replace(anchor, fault));
    }
    let mut apks = Vec::new();
    let mut selected = None;
    for (index, text) in texts.iter().enumerate() {
        let work = app.with_extension(format!("{index}.build"));
        fs::create_dir(&work).unwrap();
        let copy = work.join(original.file_name().unwrap());
        fs::write(&copy, text).unwrap();
        let apk = work.join("probe.apk");
        let sources = build(app, &original, &copy, &apk, flags);
        assert_eq!(
            sources.iter().filter(|path| **path == original).count(),
            1,
            "{file} is no source of this app: {sources:#?}"
        );
        assert_eq!(selected.get_or_insert_with(|| sources.clone()), &sources);
        apks.push(apk);
    }
    apks
}

/// Compiles `copy` in place of `original`, and returns the sources that `build.sh` selected.
fn build(app: &Path, original: &Path, copy: &Path, apk: &Path, flags: &[&str]) -> Vec<PathBuf> {
    let root = repo_root();
    let script = root.join("android/hybrid/build.sh");
    let recipe = fs::read_to_string(&script).unwrap();
    // The host cache reads this list, so the replacement comes before it.
    let handoff = r#"printf '%s\0' "$@" > "$stage/kt-sources.list""#;
    assert_eq!(recipe.matches(handoff).count(), 1);
    // The two temporary folders have another name in each build.
    let replace = r#"
for probe_source do
    case $probe_source in
        "$stage"/*) echo "stage/${probe_source#"$stage"/}" ;;
        "$nv_stage"/*) echo "modules/${probe_source#"$nv_stage"/}" ;;
        *) echo "$probe_source" ;;
    esac
done > "$probe_list"
for probe_source do
    shift
    [ "$probe_source" != "$probe_original" ] || probe_source=$probe_copy
    set -- "$@" "$probe_source"
done
"#;
    let list = apk.with_extension("sources");
    let output = Command::new("sh")
        .arg("-c")
        .arg(recipe.replace(handoff, &format!("{replace}{handoff}")))
        .arg(&script)
        .env("probe_original", original)
        .env("probe_copy", copy)
        .env("probe_list", &list)
        .current_dir(&root)
        .arg(app)
        .arg("--out")
        .arg(apk)
        .args(["--profile", "release"])
        .args(flags)
        .output()
        .expect("run android/hybrid/build.sh");
    assert!(
        output.status.success() && apk.is_file(),
        "build {}: {}\n{}{}",
        apk.display(),
        output.status,
        String::from_utf8_lossy(&output.stdout),
        String::from_utf8_lossy(&output.stderr)
    );
    let sources = fs::read_to_string(list).unwrap();
    sources.lines().map(PathBuf::from).collect()
}
