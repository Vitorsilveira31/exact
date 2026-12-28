//! Vector data is baked before linking; only a reached SVG selects either archive.
use super::*;
use std::collections::BTreeSet;

pub(super) fn swift(
    out: &Path,
    sdk: &str,
    triple: &str,
    development: bool,
    [clips, gradients, motion, loops]: [bool; 4],
    colours: &BTreeSet<u8>,
    cache: &Path,
    host: Option<&mut Vec<String>>,
) -> Result<PathBuf> {
    let archive = out.join("libExactVectors.a");
    let source = |name: &str| {
        root()
            .join(format!("apple/vectors/swift/{name}.swift"))
            .display()
            .to_string()
    };
    let mut args = swift_link::optimized_module("ExactVectors", "5", sdk, triple);
    args.extend(strings(&["-emit-library", "-static"]));
    if let Some(host) = host {
        let dir = native_views::reuse::sdk_directory(out, "ExactVectors", host)?;
        swift_link::emit_module(&mut args, &dir, "ExactVectors");
        args.extend(native_views::reuse::cache_flags(cache)?);
    } else {
        swift_link::emit_module(&mut args, out, "ExactVectors");
    }
    if clips {
        args.extend(strings(&["-D", "VECTOR_CLIPS"]));
    }
    if gradients {
        args.extend(strings(&["-D", "VECTOR_GRADIENTS"]));
        args.push(source("VectorGradients"));
    }
    if motion {
        args.extend(strings(&["-D", "VECTOR_MOTION", "-D", "VECTOR_DASHES"]));
        args.extend(["VectorMotion", "VectorDashes"].map(source));
    }
    if loops {
        args.extend(strings(&["-D", "VECTOR_LOOPS"]));
        args.push(source("VectorLoops"));
    }
    if !colours.is_empty() {
        let path = out.join("VectorSystemColours.swift");
        fs::write(&path, system_colours::swift(colours))?;
        args.extend(strings(&["-D", "VECTOR_SYSTEM_COLOURS"]));
        args.push(path.display().to_string());
    }
    if development {
        args.extend(strings(&["-D", "VECTOR_SEEDS"]));
    } else {
        args.extend(strings(swift_link::embedded_release_flags()));
    }
    source_paths(&mut args, cache, sdk);
    super::paths::link_paths(&mut args);
    args.extend(["VectorRecord", "VectorView"].map(source));
    args.extend(["-o".into(), archive.display().to_string()]);
    run_swift(&args, cache)?;
    Ok(archive)
}

#[cfg(test)]
#[path = "vectors_tests.rs"]
mod tests;
