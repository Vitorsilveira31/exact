//! SourceKit-LSP reads one command per source, including generated definitions.
use super::*;

impl Packages {
    // SwiftPM and Rust produce import paths that must outlive staging too.
    pub(super) fn dependency_build<'a>(&'a self, ctx: &Build<'a>) -> Build<'a> {
        Build {
            out: self.editor.as_deref().unwrap_or(ctx.out),
            ..*ctx
        }
    }

    pub(super) fn snapshot_provider(
        &self,
        ctx: &Build<'_>,
        mode: Composition<'_>,
        name: &str,
    ) -> Result<(), String> {
        // Installed providers can import only their SDK.
        if !matches!(mode, Composition::Installed(_)) {
            if let Some(dir) = &self.editor {
                snapshot(dir, ctx.out, name)?;
            }
        }
        Ok(())
    }

    /// Only app builds opt in. Compiler work can be shared or discarded after linking.
    pub fn prepare_editor(&mut self, app: &Path, platform: Target) -> Result<(), String> {
        let dir = editor_path(app, platform);
        clear(&dir)?;
        self.editor = self
            .providers
            .iter()
            .any(authored)
            .then(|| std::path::absolute(dir))
            .transpose()
            .map_err(|e| e.to_string())?;
        Ok(())
    }
}

fn editor_path(app: &Path, platform: Target) -> PathBuf {
    app.join(".exact/build")
        .join(platform.as_str())
        .join("work/ExactEditor")
}

pub fn clear_ios_editor(app: &Path) -> Result<(), String> {
    clear(&editor_path(app, Target::Ios))
}

fn clear(dir: &Path) -> Result<(), String> {
    let path = dir.join("compile_commands.json");
    if path
        .try_exists()
        .map_err(|e| format!("inspect {}: {e}", path.display()))?
    {
        publish(dir, &[])?;
    }
    Ok(())
}

fn authored(provider: &Provider) -> bool {
    local::app_owned(&provider.package) && !provider.sources.is_empty()
}

fn publish(out: &Path, entries: &[serde_json::Value]) -> Result<(), String> {
    let database = out.join("compile_commands.json");
    let write = || -> std::io::Result<()> {
        let mut file = tempfile::NamedTempFile::new_in(out)?;
        serde_json::to_writer(&mut file, entries)?;
        file.persist(&database)?;
        Ok(())
    };
    write().map_err(|error| format!("write {}: {error}", database.display()))
}

pub(super) fn export(
    out: &Path,
    ctx: &Build<'_>,
    mode: Composition<'_>,
    providers: &[Provider],
    search: &[String],
) -> Result<(), String> {
    let directory = std::env::current_dir().map_err(|e| e.to_string())?;
    let compiler = crate::run("xcrun", &strings(&["--find", "swiftc"]))?;
    let mut entries = Vec::new();

    let mut imports = search.to_vec();
    for index in 1..imports.len() {
        if matches!(imports[index - 1].as_str(), "-I" | "-F") {
            imports[index] = directory.join(&imports[index]).display().to_string();
        }
    }
    let installed = matches!(mode, Composition::Installed(_));
    if !installed {
        for name in ["ExactModules", "ExactAppModules"] {
            snapshot(out, ctx.out, name)?;
            add_import(out, name, &mut imports)?;
        }
    }
    fs::create_dir_all(out).map_err(|e| e.to_string())?;
    for (index, provider) in providers.iter().enumerate() {
        if authored(provider) {
            let glue = out.join(format!("{}Bindings.swift", provider.module));
            fs::write(&glue, &provider.bindings)
                .map_err(|e| format!("write {}: {e}", glue.display()))?;
            let mut arguments =
                swift_link::module_command(&provider.module, "6", ctx.sdk, ctx.triple, []);
            arguments[0] = compiler.clone();
            arguments.extend_from_slice(&imports);
            // SourceKit looks up an open file by its resolved path.
            let paths = provider
                .sources
                .iter()
                .chain([&glue])
                .map(|path| {
                    path.canonicalize()
                        .map_err(|e| format!("resolve {}: {e}", path.display()))
                })
                .collect::<Result<Vec<_>, _>>()?;
            arguments.extend(paths.iter().map(|p| p.display().to_string()));
            for file in paths {
                entries.push(serde_json::json!({
                    "directory": directory,
                    "file": file,
                    "arguments": arguments,
                }));
            }
        }
        if !installed && index + 1 < providers.len() {
            add_import(out, &provider.module, &mut imports)?;
        }
    }
    publish(out, &entries)
}

fn snapshot(out: &Path, work: &Path, name: &str) -> Result<(), String> {
    let modules = out.join("Modules");
    let file = format!("{name}.swiftmodule");
    fs::create_dir_all(&modules)
        .and_then(|_| fs::copy(work.join(&file), modules.join(&file)))
        .map(|_| ())
        .map_err(|error| format!("copy {file} to {}: {error}", modules.display()))
}

// A reused work directory can still contain a removed provider's swiftmodule.
// Give the editor only the runtime and the preceding targets in this build.
fn add_import(out: &Path, name: &str, imports: &mut Vec<String>) -> Result<(), String> {
    let directory = out.join(name);
    let link = directory.join(format!("{name}.swiftmodule"));
    let stage = || -> std::io::Result<()> {
        fs::create_dir_all(&directory)?;
        let target = Path::new("../Modules").join(link.file_name().unwrap());
        if link.is_symlink() {
            if fs::read_link(&link)? == target {
                return Ok(());
            }
            fs::remove_file(&link)?;
        }
        std::os::unix::fs::symlink(target, &link)
    };
    stage().map_err(|error| format!("prepare {}: {error}", link.display()))?;
    imports.extend(["-I".into(), directory.display().to_string()]);
    Ok(())
}
