//! Collect release symbols before signing the staged executables.
use super::*;

pub(super) fn extract(executable: &Path, bundle: &Path) -> Result<(), String> {
    run_tool!("dsymutil", executable, "-o", bundle => "dsymutil failed")?;
    reject_if!(!bundle.is_dir() => "dsymutil produced no symbol bundle");
    run_tool!("strip", "-S", "-x", executable => "strip -S -x failed")?;
    Ok(())
}

pub(crate) fn archive(
    stage: &Path,
    executable: &Path,
    stem: &str,
    relay: Option<&Path>,
    binary: Option<&Path>,
) -> Result<PathBuf, String> {
    let symbols = stage.join("symbols");
    fs::create_dir_all(&symbols).map_err(|e| e.to_string())?;
    if let Some(helper) = relay {
        fs::rename(
            helper.with_extension("dSYM"),
            symbols.join("exact-mcp.dSYM"),
        )
        .map_err(|e| format!("collect MCP relay symbols: {e}"))?;
        run_tool!("strip", "-S", "-x", helper => "strip MCP relay")?;
    }
    if let Some(helper) = binary {
        extract(helper, &symbols.join("helper.dSYM"))?;
    }
    extract(executable, &symbols.join(format!("{stem}.app.dSYM")))?;
    let zip = stage.join(format!("{stem}.dSYM.zip"));
    run_tool!("ditto", "-c", "-k", &symbols, &zip => "ditto dSYM archive failed")?;
    Ok(zip)
}
