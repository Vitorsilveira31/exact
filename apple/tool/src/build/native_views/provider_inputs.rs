//! Prepare every binding before Swift can reject a provider.
use super::*;

impl Packages {
    pub(super) fn provider_inputs(
        &self,
        ctx: &Build<'_>,
        mode: Composition<'_>,
        search: &[String],
    ) -> Result<Vec<(&Provider, Vec<PathBuf>)>, String> {
        let mut inputs = Vec::with_capacity(self.providers.len());
        for provider in &self.providers {
            let name = &provider.module;
            let glue = ctx.out.join(format!("{name}Bindings.swift"));
            fs::write(&glue, &provider.bindings).map_err(|e| e.to_string())?;
            let mut files = provider.sources.clone();
            if provider.package == local::MAPS && files.iter().any(|p| p.ends_with("MapUser.swift"))
            {
                for file in &mut files {
                    let name = file.file_name().unwrap().to_string_lossy();
                    if let Some(source) = local::maps::under_user(&name) {
                        *file = ctx.out.join(&*name);
                        fs::write(file, source).map_err(|e| e.to_string())?;
                    }
                }
            }
            files.push(glue);
            inputs.push((provider, files));
        }
        #[cfg(target_os = "macos")]
        if let Some(dir) = self.editor.as_deref() {
            editor::export(dir, ctx, mode, &self.providers, search)?;
        }
        Ok(inputs)
    }
}

impl Provider {
    pub(super) fn compiler_flags(
        &self,
        ctx: &Build<'_>,
        flags: &[String],
    ) -> Result<Vec<String>, String> {
        let mut options = flags.to_vec();
        if ctx.sdk_name != "macosx" && local::app_owned(&self.package) && self.library.is_none() {
            crate::build::widgets::collect_shortcuts(
                ctx.out,
                &self.module,
                &self.sources,
                &mut options,
            )
            .map_err(|e| e.to_string())?;
        }
        Ok(options)
    }
}
