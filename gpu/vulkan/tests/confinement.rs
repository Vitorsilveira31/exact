//! LLP 1187 D7. Count the executor, its build and all its test sources.
use std::{fs, path::Path};

// Base Vulkan FFI (95) + LLP 1226.002 present drawer (3) + LLP 1232.001 timestamps/transients/adapter (11) + LLP 1232.002 compute FFI (5)
// + Android before 13: its frame callback, optional functions and window attachment, with their tests (5)
// + memory that Android's window system shows: made, held, let go, imported and freed (5).
const BASE: usize = 95 + 3 + 11 + 5 + 5 + 5;
// LLP 1187.003 adds two production call sites and five driver-fixture calls.
const SCOPED: [(&str, usize); 12] = [
    ("src/ffi.rs", 12), // Includes the original eleven loader calls.
    ("src/ffi/provider.rs", 1),
    ("src/ffi/borrowed.rs", 0),
    ("src/ffi/provider/tests.rs", 4),
    ("src/ffi/borrowed/tests.rs", 1),
    ("src/ffi/mesh_pipeline.rs", 3), // Registration, feature query and mesh draw.
    ("src/ffi/rate.rs", 1),          // Enumerate supported fragment shading rates.
    ("src/ffi/copies.rs", 9),        // Eight existing calls and counted draws.
    ("src/ffi/adapter.rs", 5),       // Four existing calls and the sparse format query.
    ("src/ffi/resources/atlas.rs", 4), // Sparse limits, image, allocation and queue.
    ("src/ffi/resources/buffer_pages.rs", 2), // Requirements query and sparse allocation handle.
    ("src/ffi/resources.rs", 9),     // Eight existing calls and the alias format query.
];
const CEILING: usize = BASE + 2 + 5 + 3 + 1 + 1 + 1 + 4 + 2 + 1;

fn blocks(path: &Path, source: &str) -> Result<usize, String> {
    let ffi = path == Path::new("src/ffi.rs") || path.starts_with("src/ffi");
    let mut count = 0;
    let mut documented = false;
    for (line_number, line) in source.lines().enumerate() {
        if line.trim_start().starts_with("// SAFETY: ") {
            documented = true;
            continue;
        }
        let code = line.split("//").next().unwrap();
        let block = code.contains(concat!("unsafe", " {"));
        let declaration = [" fn", " impl", " extern"]
            .iter()
            .any(|suffix| code.contains(&format!("unsafe{suffix}")));
        if !ffi && (block || declaration || code.contains(concat!("allow(", "unsafe_code"))) {
            return Err(format!(
                "{}:{}: outside FFI",
                path.display(),
                line_number + 1
            ));
        }
        if block {
            if !documented {
                return Err(format!(
                    "{}:{}: missing safety invariant",
                    path.display(),
                    line_number + 1
                ));
            }
            count += 1;
            documented = false;
        } else if code.trim_end().ends_with('}') || code.trim().is_empty() && line.trim().is_empty()
        {
            documented = false;
        }
    }
    Ok(count)
}

fn source_tree(root: &Path, path: &Path) -> usize {
    if path.is_dir() {
        return fs::read_dir(path)
            .unwrap()
            .map(|e| source_tree(root, &e.unwrap().path()))
            .sum();
    }
    if path.extension().is_none_or(|x| x != "rs") {
        return 0;
    }
    blocks(
        path.strip_prefix(root).unwrap(),
        &fs::read_to_string(path).unwrap(),
    )
    .unwrap()
}

fn within_ceiling(blocks: usize, ceiling: usize) -> bool {
    blocks <= ceiling
}

#[test]
fn unsafe_code_stays_in_the_ffi_module() {
    #[cfg(target_os = "android")]
    let root = Path::new(".");
    #[cfg(not(target_os = "android"))]
    let root = Path::new(env!("CARGO_MANIFEST_DIR"));
    let total = ["src", "tests", "build.rs"]
        .iter()
        .map(|p| source_tree(root, &root.join(p)))
        .sum();
    assert!(
        within_ceiling(total, CEILING),
        "{total} unsafe blocks exceed the recorded ceiling of {CEILING}"
    );
    let mut outside_scoped = total;
    for (path, budget) in SCOPED {
        let count = source_tree(root, &root.join(path));
        assert!(
            count <= budget,
            "{path}: {count} unsafe blocks exceed {budget}"
        );
        outside_scoped -= count;
    }
    assert!(
        outside_scoped <= BASE - 11 - 8 - 8 - 4,
        "ordinary executor exceeds its existing allowance"
    );
    let fragment = ["unsafe", "{ run() }"].join(" ");
    let documented = format!("// SAFETY: The owner is live.\n{fragment}");
    assert!(
        blocks(Path::new("src/render.rs"), &documented)
            .unwrap_err()
            .contains("outside FFI")
    );
    assert!(
        blocks(Path::new("src/ffi.rs"), &fragment)
            .unwrap_err()
            .contains("missing safety invariant")
    );
    assert!(!within_ceiling(CEILING + 1, CEILING));
    eprintln!("{total} unsafe blocks");
}
