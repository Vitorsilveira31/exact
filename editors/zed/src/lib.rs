use zed_extension_api::{
    register_extension,
    serde_json::Value,
    settings::{CommandSettings, LspSettings},
    Command, EnvVars, Extension, LanguageServerId, Result, Worktree,
};

struct Contract;

/// The command in the user's `lsp` settings, then `exact` on `PATH`. An
/// extension cannot see a binary that the project itself has built.
fn command(
    binary: Option<CommandSettings>,
    on_path: Option<String>,
    mut env: EnvVars,
) -> Result<Command> {
    let (path, arguments, set) =
        binary.map_or((None, None, None), |b| (b.path, b.arguments, b.env));
    let set = set.unwrap_or_default();
    env.retain(|(name, _)| !set.contains_key(name));
    env.extend(set);
    Ok(Command {
        command: path
            .or(on_path)
            .ok_or("Install exact: https://exact.expo.dev/docs/start.md. Then restart Zed.")?,
        args: arguments.unwrap_or_else(|| vec!["lsp".into()]),
        env,
    })
}

impl Extension for Contract {
    fn new() -> Self {
        Self
    }

    fn language_server_command(
        &mut self,
        id: &LanguageServerId,
        worktree: &Worktree,
    ) -> Result<Command> {
        let binary = LspSettings::for_worktree(id.as_ref(), worktree)?.binary;
        command(binary, worktree.which("exact"), worktree.shell_env())
    }

    fn language_server_initialization_options(
        &mut self,
        id: &LanguageServerId,
        worktree: &Worktree,
    ) -> Result<Option<Value>> {
        Ok(LspSettings::for_worktree(id.as_ref(), worktree)?.initialization_options)
    }
}

register_extension!(Contract);

#[cfg(test)]
#[path = "command_tests.rs"]
mod tests;
