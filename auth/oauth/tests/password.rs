//! A password grant (RFC 6749 §4.3) signs in over the same session as a browser sign-in: the
//! password is sent once and never stored, and the refresh token rotates (LLP 1172.009 E5).
use exact_auth_oauth::*;
use exact_auth_test_idp::{FaultConfig, IdpConfig, TestIdp, PASSWORD};
use exact_secrets::{CredentialLease, LeasedBackend, OAuthMemoryStore};
use std::cell::RefCell;
use url::Url;

const SECRET: &str = "auth.access_token";

fn config(idp: &TestIdp) -> AuthConfig {
    AuthConfig {
        grant: Grant::Password,
        issuer: idp.issuer().into(),
        authorization_endpoint: String::new(),
        token_endpoint: format!("{}/oauth/token", idp.issuer()),
        client_id: "notes & drafts".into(),
        scopes: vec!["notes".into(), "offline_access".into()],
        callback_uri: String::new(),
        access_secret: SECRET.into(),
        token_request: None,
    }
}

fn typed(password: &str) -> Credentials {
    Credentials {
        username: "alice".into(),
        password: password.into(),
    }
}

/// The loopback token endpoint, each form sent to it kept.
#[derive(Default)]
struct Recorded(RefCell<Vec<String>>);

impl TokenTransport for &Recorded {
    fn exchange(&self, endpoint: &Url, form: &str) -> Result<TokenResponse, AuthError> {
        self.0.borrow_mut().push(form.into());
        LoopbackHttpTransport.exchange(endpoint, form)
    }
}

#[test]
fn a_password_signs_in_once_and_its_refresh_token_rotates() {
    let idp = TestIdp::spawn(IdpConfig::default()).unwrap();
    let (store, sent) = (OAuthMemoryStore::new(), Recorded::default());
    let mut session = AuthSessionController::new(config(&idp), &store, &sent).unwrap();
    let id = session.begin_password_sign_in().unwrap();
    assert!(session.complete_password(id, &typed(PASSWORD)).unwrap().ok);
    assert_eq!(session.snapshot().subject, "alice");
    let form: Vec<_> = url::form_urlencoded::parse(sent.0.borrow()[0].as_bytes())
        .into_owned()
        .collect();
    let expected = [
        ("grant_type", "password"),
        ("client_id", "notes & drafts"),
        ("username", "alice"),
        ("password", PASSWORD),
        ("scope", "notes offline_access"),
    ];
    assert_eq!(form, expected.map(|(k, v)| (k.into(), v.into())));

    let first = session.read_secret_for_header(SECRET).unwrap().unwrap();
    assert_eq!(session.refresh_access(), Ok(Refreshed::Committed));
    let next = session.read_secret_for_header(SECRET).unwrap().unwrap();
    assert_ne!(first, next);
    assert!(!sent.0.borrow()[1].contains("password="));

    // Another launch reads the login, and no password is asked for or kept.
    let mut again = AuthSessionController::new(config(&idp), &store, &sent).unwrap();
    assert_eq!(again.load_initial().unwrap().subject, "alice");
    let record = store.lease().unwrap().read_credential("auth.session");
    assert!(!record.unwrap().unwrap().contains(PASSWORD));
    assert!(!format!("{:?}", typed(PASSWORD)).contains(PASSWORD));
}

#[test]
fn a_refused_password_leaves_the_account_and_can_be_typed_again() {
    let idp = TestIdp::spawn(IdpConfig::default()).unwrap();
    let store = OAuthMemoryStore::new();
    let mut session =
        AuthSessionController::new(config(&idp), &store, LoopbackHttpTransport).unwrap();
    let id = session.begin_password_sign_in().unwrap();
    let refused = session.complete_password(id, &typed("guess")).unwrap_err();
    assert_eq!(refused, AuthError::InvalidCredentials);
    let outcome = AuthOutcome::from(refused);
    assert!(!outcome.ok && outcome.retryable && outcome.code == "invalid_credentials");
    assert_eq!(session.snapshot().state, AccountState::SignedOut);
    assert!(session.complete_password(id, &typed(PASSWORD)).unwrap().ok);

    // A failure of the endpoint is not the person's.
    session.sign_out().unwrap();
    let id = session.begin_password_sign_in().unwrap();
    idp.set_faults(FaultConfig {
        http_500_token: true,
        ..Default::default()
    });
    let failed = session.complete_password(id, &typed(PASSWORD));
    assert_eq!(failed, Err(AuthError::TokenHttp(500)));
    assert!(session.cancel_sign_in(id));
    assert!(session.begin_password_sign_in().is_ok());
}

#[test]
fn a_sign_out_elsewhere_refuses_a_password_begun_before_it() {
    let idp = TestIdp::spawn(IdpConfig::default()).unwrap();
    let store = OAuthMemoryStore::new();
    let open = || AuthSessionController::new(config(&idp), &store, LoopbackHttpTransport).unwrap();
    let (mut first, mut other) = (open(), open());
    let id = first.begin_password_sign_in().unwrap();
    let theirs = other.begin_password_sign_in().unwrap();
    other.complete_password(theirs, &typed(PASSWORD)).unwrap();
    other.sign_out().unwrap();
    let late = first.complete_password(id, &typed(PASSWORD));
    assert_eq!(late, Err(AuthError::StaleGeneration));
    first.load_initial().unwrap();
    assert_eq!(first.snapshot().state, AccountState::SignedOut);
}

#[test]
fn each_grant_refuses_the_other_ones_steps_and_settings() {
    let idp = TestIdp::spawn(IdpConfig::default()).unwrap();
    let store = OAuthMemoryStore::new();
    let mut session =
        AuthSessionController::new(config(&idp), &store, LoopbackHttpTransport).unwrap();
    let refused = |error| matches!(error, AuthError::InvalidConfig(_));
    assert!(refused(session.begin_sign_in().unwrap_err()));
    let code = AuthConfig {
        grant: Grant::Code,
        authorization_endpoint: format!("{}/oauth/authorize", idp.issuer()),
        callback_uri: "notes://login/callback".into(),
        ..config(&idp)
    };
    let both = AuthConfig {
        grant: Grant::Password,
        ..code.clone()
    };
    assert!(refused(both.validate().unwrap_err()));
    // A host keys an account's storage by this record, so a browser app's must not change.
    let record = serde_json::to_string(&code).unwrap();
    assert!(record.starts_with(r#"{"issuer":"#), "{record}");
    assert_eq!(serde_json::from_str::<AuthConfig>(&record).unwrap(), code);
    let mut browser = AuthSessionController::new(code, &store, LoopbackHttpTransport).unwrap();
    assert!(refused(browser.begin_password_sign_in().unwrap_err()));
}

/// A service that takes JSON with its own header and field names signs in and refreshes, and a
/// configuration without them still sends the standard form.
#[test]
fn a_service_receives_its_own_request_format_and_names_the_subject() {
    let request = TokenRequest {
        format: BodyFormat::Json,
        headers: [("apikey".into(), "public-key".into())].into(),
        username_field: Some("email".into()),
        subject_field: Some("user.id".into()),
    };
    let idp = TestIdp::spawn(IdpConfig {
        api_key: Some("public-key"),
        ..Default::default()
    })
    .unwrap();
    let with = |request: TokenRequest| AuthConfig {
        token_request: Some(Box::new(request)),
        ..config(&idp)
    };
    let sign_in = |config: AuthConfig, password: &str| {
        let store = OAuthMemoryStore::new();
        let transport = ServiceTransport::new(&config);
        let mut session = AuthSessionController::new(config, &store, transport).unwrap();
        let id = session.begin_password_sign_in().unwrap();
        session.complete_password(id, &typed(password))?;
        let first = session.read_secret_for_header(SECRET).unwrap().unwrap();
        assert_eq!(session.refresh_access(), Ok(Refreshed::Committed));
        assert_ne!(session.read_secret_for_header(SECRET), Ok(Some(first)));
        Ok(session.snapshot().clone())
    };
    let account = sign_in(with(request.clone()), PASSWORD).unwrap();
    assert_eq!(
        (account.subject.as_str(), account.issuer.as_str()),
        ("alice", idp.issuer())
    );
    let guessed = sign_in(with(request.clone()), "guess");
    assert_eq!(guessed, Err(AuthError::InvalidCredentials));

    // The service refuses a request that leaves out any one of its settings.
    let refused = |request| sign_in(request, PASSWORD).unwrap_err();
    assert_eq!(refused(config(&idp)), AuthError::TokenHttp(400));
    for (change, error) in [
        (
            TokenRequest {
                format: BodyFormat::Form,
                ..request.clone()
            },
            AuthError::TokenHttp(400),
        ),
        (
            TokenRequest {
                headers: Default::default(),
                ..request.clone()
            },
            AuthError::TokenHttp(400),
        ),
        (
            TokenRequest {
                username_field: None,
                ..request.clone()
            },
            AuthError::TokenHttp(400),
        ),
        (
            TokenRequest {
                subject_field: None,
                ..request.clone()
            },
            AuthError::InvalidTokenResponse,
        ),
    ] {
        assert_eq!(refused(with(change)), error);
    }

    // An identifier may be a whole number. An answer that names another issuer is refused.
    let answer = |body| {
        idp.set_faults(FaultConfig {
            token_status: Some("200 OK"),
            token_body: Some(body),
            ..Default::default()
        });
        let (config, store) = (with(request.clone()), OAuthMemoryStore::new());
        let transport = ServiceTransport::new(&config);
        let mut session = AuthSessionController::new(config, &store, transport)?;
        let id = session.begin_password_sign_in()?;
        session.complete_password(id, &typed(PASSWORD))?;
        Ok(session.snapshot().subject.clone())
    };
    assert_eq!(
        answer(r#"{"access_token":"a1","token_type":"bearer","user":{"id":42}}"#),
        Ok("42".into())
    );
    assert_eq!(
        answer(
            r#"{"access_token":"a1","token_type":"bearer","iss":"https://other.example","user":{"id":"x"}}"#
        ),
        Err(AuthError::IssuerMismatch)
    );

    let standard = TestIdp::spawn(IdpConfig::default()).unwrap();
    assert_eq!(
        sign_in(config(&standard), PASSWORD).unwrap().subject,
        "alice"
    );
}

#[test]
fn a_token_request_refuses_what_the_host_sets_itself() {
    let idp = TestIdp::spawn(IdpConfig::default()).unwrap();
    let read = |json: serde_json::Value| AuthConfig {
        token_request: Some(serde_json::from_value(json).unwrap()),
        ..config(&idp)
    };
    let json = |json| read(json).validate();
    let allowed = serde_json::json!({
        "headers": {"apikey": "k", "X-Client": "books 1"}, "subjectField": "user.id",
    });
    assert_eq!(json(allowed.clone()), Ok(()));
    for (request, named) in [
        (
            serde_json::json!({"headers": {"Authorization": "k"}}),
            "headers",
        ),
        (
            serde_json::json!({"headers": {"content-type": "k"}}),
            "headers",
        ),
        (
            serde_json::json!({"headers": {"apikey": "a", "ApiKey": "b"}}),
            "headers",
        ),
        (serde_json::json!({"headers": {"api key": "k"}}), "headers"),
        (
            serde_json::json!({"headers": {"apikey": "k\r\nx: y"}}),
            "headers",
        ),
        (serde_json::json!({"headers": {"apikey": ""}}), "headers"),
        (
            serde_json::json!({"usernameField": "password"}),
            "usernameField",
        ),
        (
            serde_json::json!({"subjectField": "user..id"}),
            "subjectField",
        ),
    ] {
        let Err(AuthError::InvalidConfig(help)) = json(request.clone()) else {
            panic!("{request} was accepted")
        };
        assert!(
            help.contains(&format!("auth.tokenRequest.{named}")),
            "{help}"
        );
    }
    let code = AuthConfig {
        grant: Grant::Code,
        authorization_endpoint: format!("{}/oauth/authorize", idp.issuer()),
        callback_uri: "notes://login/callback".into(),
        ..read(allowed)
    };
    assert!(matches!(code.validate(), Err(AuthError::InvalidConfig(_))));
}
