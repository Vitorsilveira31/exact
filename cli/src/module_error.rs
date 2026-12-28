//! Locate a native compiler error in the module source the author can edit.
use exact_diag::{ids, Applicability, Diagnostic, Fix, Range};
use std::path::{Component, Path, PathBuf};

/// Swift and Rust report the original source. Android compiles a copy in the
/// package's staging directory, which is gone by the time the builder exits.
fn original(path: &Path) -> Option<PathBuf> {
    if path.extension()? == "kt" {
        let provider = path.parent()?;
        let src = provider.parent()?;
        let stage = src.parent()?.file_name()?.to_str()?;
        if src.ends_with("src") && stage.starts_with(".exact-nv-stage.") {
            let slug = provider.file_name()?.to_str()?.strip_prefix("provider_")?;
            let dir = Path::new("modules").join(slug).join("android");
            return Some(dir.join(path.file_name()?));
        }
    }
    Some(path.to_owned())
}

fn locate(app: &Path, path: &Path, line: usize, column: usize) -> Option<Range> {
    let path = original(path)?;
    let extension = path.extension()?.to_str()?;
    let file = app.join(&path);
    // A workspace link keeps its name under modules/. Only a declared Rust
    // path dependency may report a source outside the app.
    if path.components().any(|c| c == Component::ParentDir) {
        return None;
    }
    let name = file.strip_prefix(app).unwrap_or(&file);
    if !name.starts_with("modules") {
        if extension != "rs" {
            return None;
        }
        if name.is_absolute() {
            let mut modules = app.join("modules").read_dir().ok()?.flatten();
            let declared = modules.any(|dir| {
                exact_module_schema::local::rust::inputs(&dir.path())
                    .is_ok_and(|files| files.contains(&file))
            });
            if !declared {
                return None;
            }
        }
    }
    let text = std::fs::read_to_string(&file).ok()?;
    let start = std::iter::once(0)
        .chain(text.match_indices('\n').map(|(i, _)| i + 1))
        .nth(line.checked_sub(1)?)?;
    // Swift counts UTF-8 bytes, Kotlin UTF-16 units and rustc characters.
    let mut offset = start;
    let mut remaining = column.checked_sub(1)?;
    for ch in text[start..].chars().take_while(|c| *c != '\n') {
        if remaining == 0 {
            break;
        }
        let units = match extension {
            "swift" => ch.len_utf8(),
            "kt" => ch.len_utf16(),
            _ => 1,
        };
        remaining = remaining.checked_sub(units)?;
        offset += ch.len_utf8();
    }
    let name = name.to_str()?.replace(std::path::MAIN_SEPARATOR, "/");
    (remaining == 0).then(|| Range::in_text(name, &text, offset, offset))
}

fn position<'a>(app: &Path, line: &'a str) -> Option<(Range, &'a str)> {
    let (place, message) = line.split_once(": error: ")?;
    let mut parts = place.rsplitn(3, ':');
    let column = parts.next()?.parse().ok()?;
    let line = parts.next()?.parse().ok()?;
    // Build tools can prefix the first line with an output directory or step.
    let file = Path::new(parts.next()?.rsplit(": ").next()?);
    match file.extension()?.to_str()? {
        "swift" | "kt" | "rs" => Some((locate(app, file, line, column)?, message)),
        _ => None,
    }
}

/// Use the first error in an app source. Other failures keep the caller’s finding.
pub fn module_error<S: Into<String>>(
    app: &Path,
    log: &str,
    argv: impl IntoIterator<Item = S>,
) -> Option<Diagnostic> {
    let mut errors = log.lines().filter_map(|line| position(app, line));
    let (range, message) = errors.next()?;
    let line = range.line;
    let remedy = format!("Correct the code at {}:{line} and try again", range.file);
    let mut finding = Diagnostic::new(ids::BUILD_MODULE_ERROR, message)
        .range(range)
        .lost("The module did not compile.")
        .fix(Fix::command(remedy, Applicability::None, argv));
    for (range, message) in errors {
        finding = finding.related(range, message);
    }
    Some(finding)
}
