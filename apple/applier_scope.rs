/// The Swift files that the build links into every UIKit app, by their paths under `apple`.
/// The reference app links only the first.
pub(crate) const LINKED: [&str; 7] = [
    "swift/App.swift",
    "swift/Applier.swift",
    "swift/ApplierTake.swift",
    "swift/ApplierApply.swift",
    "swift/ApplierMount.swift",
    "swift/Snapshot.swift",
    "scene/SceneReads.swift",
];

type SwiftFiles = std::collections::BTreeMap<String, String>;

/// Every Swift file under `apple` with its text, by its path from there. Folders of tests are
/// left out.
fn swift_files_of_host(apple: &std::path::Path) -> std::io::Result<SwiftFiles> {
    let mut files = SwiftFiles::new();
    let mut folders = vec![apple.to_path_buf()];
    while let Some(folder) = folders.pop() {
        for entry in std::fs::read_dir(folder)? {
            let path = entry?.path();
            let name = path.strip_prefix(apple).unwrap().to_string_lossy();
            let name = name.replace('\\', "/");
            if path.is_dir() {
                if !name.ends_with("tests") && name != "target" {
                    folders.push(path);
                }
            } else if name.ends_with(".swift") {
                files.insert(name, std::fs::read_to_string(&path)?);
            }
        }
    }
    Ok(files)
}

/// The lines of the files in `LINKED`, and of all files.
fn swift_line_counts(files: &SwiftFiles) -> [usize; 2] {
    let lines = |text: &String| text.lines().count();
    [
        LINKED.iter().map(|file| lines(&files[*file])).sum(),
        files.values().map(lines).sum(),
    ]
}

/// A message for each count of `swift_line_counts` that is over its limit.
fn swift_lines_over(files: &SwiftFiles, limits: [usize; 2]) -> Vec<String> {
    ["applier_lines", "swift_lines"]
        .iter()
        .zip(swift_line_counts(files))
        .zip(limits)
        .filter(|((_, lines), limit)| lines > limit)
        .map(|((name, lines), limit)| {
            format!("{name}: {lines} lines, ceiling {limit}; reduce the source")
        })
        .collect()
}
