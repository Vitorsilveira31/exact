//! Exercise the account presenter with a private provider and disposable data.
use exact_auth_door::DoorConfig;
use exact_auth_oauth::{AuthConfig, Grant};
use exact_auth_test_idp::{IdpConfig, TestIdp};
use exact_plan::collection::CollectionPlan;

use std::time::Duration;

pub struct Notebook {
    pub config: DoorConfig,
    pub provider: TestIdp,
    pub data: tempfile::TempDir,
}

pub const NOTES: &str = include_str!("../../../../apps/notes/release/app.contract");

pub fn notebook(source: &str) -> Result<Notebook, String> {
    notebook_with(
        source,
        include_str!("../../../../apps/notes/release/app.json"),
        &[],
    )
}

/// `tables` holds the app's files in the folder `strings`.
pub fn notebook_with(
    source: &str,
    manifest: &str,
    tables: &[(&str, &str)],
) -> Result<Notebook, String> {
    notebook_at("", source, manifest, tables)
}

/// The provider's endpoints and the addresses in the files begin with the path `mount`.
pub fn notebook_at(
    mount: &'static str,
    source: &str,
    manifest: &str,
    tables: &[(&str, &str)],
) -> Result<Notebook, String> {
    let project = tempfile::tempdir().map_err(|e| e.to_string())?;
    let root = project.path();
    let provider = TestIdp::spawn(IdpConfig {
        accounts: vec!["north".into(), "south".into()],
        mount,
        api_key: manifest.contains("tokenRequest").then_some("public-key"),
        allowed_callback_schemes: vec!["com.exact.notebookauth".into()],
        ..Default::default()
    })
    .map_err(|e| e.to_string())?;
    let issuer = provider.issuer();
    let files = [("app.json", manifest), ("app.contract", source)];
    for (name, source) in files.iter().chain(tables) {
        let path = root.join(name);
        std::fs::create_dir_all(path.parent().unwrap()).map_err(|e| e.to_string())?;
        let source = source
            .replace("8787/oauth/", &format!("8787{mount}/oauth/"))
            .replace("8787/api/", &format!("8787{mount}/api/"))
            .replace("http://127.0.0.1:8787", issuer);
        std::fs::write(path, source).map_err(|e| e.to_string())?;
    }
    let c = contract::compile_path_collection_mapped(&root.join("app.contract"))
        .map_err(|e| format!("{e:?}"))?;
    let manifest = contract::Manifest::read(root)?;
    let auth = manifest.auth()?.ok_or("missing account configuration")?;
    let config = DoorConfig {
        second_client: None,
        grants: vec![auth.secret.clone()],
        auth: AuthConfig {
            grant: match auth.password {
                true => Grant::Password,
                false => Grant::Code,
            },
            issuer: auth.issuer,
            authorization_endpoint: auth.authorization_endpoint,
            token_endpoint: auth.token_endpoint,
            client_id: auth.client_id,
            scopes: auth.scopes,
            callback_uri: auth.callback,
            access_secret: auth.secret,
            token_request: auth
                .token_request
                .map(serde_json::from_value)
                .transpose()
                .map_err(|error| error.to_string())?,
        },
        envelope: c.envelope,
        read: CollectionPlan::decode_extended,
        base: root.to_owned(),
        url: "/".into(),
        silent: Duration::from_secs(10),
    };
    Ok(Notebook {
        config,
        provider,
        data: project,
    })
}
