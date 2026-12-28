use super::{command, CommandSettings};

fn env(pairs: &[(&str, &str)]) -> Vec<(String, String)> {
    pairs
        .iter()
        .map(|(name, value)| (name.to_string(), value.to_string()))
        .collect()
}

#[test]
fn without_settings_the_server_is_the_exact_on_path() {
    let shell = env(&[("PATH", "/bin")]);
    let found = command(None, Some("/bin/exact".into()), shell.clone()).unwrap();
    assert_eq!(found.command, "/bin/exact");
    assert_eq!(found.args, ["lsp"]);
    assert_eq!(found.env, shell);
    let missing = command(None, None, shell).unwrap_err();
    assert!(missing.contains("Install exact"), "{missing}");
}

#[test]
fn the_settings_come_before_path_and_the_shell() {
    let binary = CommandSettings {
        path: Some("/mine/exact".into()),
        arguments: Some(vec!["lsp".into(), "--more".into()]),
        env: Some([("LEVEL".into(), "set".into())].into()),
    };
    let shell = env(&[("LEVEL", "shell"), ("PATH", "/bin")]);
    let found = command(Some(binary), Some("/bin/exact".into()), shell).unwrap();
    assert_eq!(found.command, "/mine/exact");
    assert_eq!(found.args, ["lsp", "--more"]);
    assert_eq!(found.env, env(&[("PATH", "/bin"), ("LEVEL", "set")]));
}
