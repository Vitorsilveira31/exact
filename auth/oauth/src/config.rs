use crate::AuthError;
use std::collections::{BTreeMap, BTreeSet};
use ureq::http::{HeaderName, HeaderValue};
use url::Url;

const ACCESS_NAME_HELP: &str =
    "Use an access secret name matching [a-z0-9._-]{1,64} without a leading period.";

/// How a person signs in: what the first token request exchanges.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, serde::Serialize, serde::Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Grant {
    /// An authorization code from the system browser, with S256 PKCE.
    #[default]
    Code,
    /// The user name and password the host asked for (RFC 6749 §4.3). The authorization
    /// endpoint and the callback are empty.
    Password,
}

impl Grant {
    fn is_code(&self) -> bool {
        *self == Self::Code
    }
}

/// How a token request's body is written.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, serde::Serialize, serde::Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum BodyFormat {
    /// `application/x-www-form-urlencoded` (RFC 6749 §4.3.2).
    #[default]
    Form,
    /// A JSON object of strings. The address carries `grant_type` too, because some of these
    /// services read it only there.
    Json,
}

/// How a service that signs in with a password differs from RFC 6749: `auth.tokenRequest` in
/// app.json. It covers the sign-in and every refresh.
#[derive(Clone, Debug, Default, PartialEq, Eq, serde::Serialize, serde::Deserialize)]
#[serde(default, rename_all = "camelCase", deny_unknown_fields)]
pub struct TokenRequest {
    pub format: BodyFormat,
    /// Public values: they ship with the app.
    pub headers: BTreeMap<String, String>,
    /// The body's name for the user name, in place of `username`.
    pub username_field: Option<String>,
    /// The path to the account's identifier in the answer, such as `user.id`. The answer may
    /// then leave out the issuer.
    pub subject_field: Option<String>,
}

impl TokenRequest {
    fn validate(&self) -> Result<(), AuthError> {
        let mut names = BTreeSet::new();
        let headers = self.headers.iter().all(|(name, value)| {
            HeaderName::from_bytes(name.as_bytes())
                .is_ok_and(|name| !reserved_header(name.as_str()) && names.insert(name.to_string()))
                && !value.is_empty()
                && value.trim() == value
                && HeaderValue::from_str(value).is_ok()
        });
        ensure(
            headers,
            "Give auth.tokenRequest.headers distinct HTTP names and nonempty values, without a header that the host or the connection sets.",
        )?;
        let plain = |name: &str| {
            !name.is_empty() && !name.contains(|c: char| c.is_whitespace() || c.is_control())
        };
        ensure(
            self.username_field.as_deref().is_none_or(|name| {
                let taken = [
                    "grant_type",
                    "client_id",
                    "password",
                    "scope",
                    "refresh_token",
                ];
                plain(name) && !taken.contains(&name)
            }),
            "Set auth.tokenRequest.usernameField to a name that the token request does not use.",
        )?;
        ensure(
            self.subject_field
                .as_deref()
                .is_none_or(|path| path.split('.').all(plain)),
            "Set auth.tokenRequest.subjectField to names joined by dots, such as `user.id`.",
        )
    }
}

fn reserved_header(name: &str) -> bool {
    const RESERVED: &[&str] = &[
        "accept",
        "authorization",
        "connection",
        "content-length",
        "content-type",
        "cookie",
        "expect",
        "host",
        "keep-alive",
        "te",
        "trailer",
        "transfer-encoding",
        "upgrade",
    ];
    name.starts_with("proxy-") || RESERVED.contains(&name)
}

#[derive(Clone, Debug, PartialEq, Eq, serde::Serialize, serde::Deserialize)]
#[serde(deny_unknown_fields)]
pub struct AuthConfig {
    /// Left out for a code: a host derives an account's storage from this record.
    #[serde(default, skip_serializing_if = "Grant::is_code")]
    pub grant: Grant,
    pub issuer: String,
    pub authorization_endpoint: String,
    pub token_endpoint: String,
    pub client_id: String,
    pub scopes: Vec<String>,
    pub callback_uri: String,
    pub access_secret: String,
    /// Only for a password. [`crate::ServiceTransport`] applies it.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub token_request: Option<Box<TokenRequest>>,
}

pub(crate) struct Endpoints {
    pub(crate) token: Url,
    /// The authorization endpoint and the callback of a browser sign-in.
    pub(crate) browser: Option<(Url, Url)>,
}

impl Endpoints {
    pub(crate) fn resource(&self) -> Option<(&'static str, String)> {
        let (authorization, _) = self.browser.as_ref()?;
        authorization
            .query_pairs()
            .find(|(name, _)| name == "resource")
            .map(|(_, value)| ("resource", value.into_owned()))
    }
}

fn ensure(ok: bool, help: &'static str) -> Result<(), AuthError> {
    ok.then_some(()).ok_or(AuthError::InvalidConfig(help))
}

fn checked_url(
    url: Option<Url>,
    help: &'static str,
    reserved: impl Fn(&str) -> bool,
) -> Result<Url, AuthError> {
    url.filter(|u| {
        u.query().is_none() || {
            let mut keys = BTreeSet::new();
            u.query_pairs()
                .all(|(n, _)| !reserved(&n) && keys.insert(n))
        }
    })
    .ok_or(AuthError::InvalidConfig(help))
}

impl AuthConfig {
    pub fn validate(&self) -> Result<(), AuthError> {
        self.endpoints().map(|_| ())
    }

    pub(crate) fn endpoints(&self) -> Result<Endpoints, AuthError> {
        ensure(
            parse_endpoint(&self.issuer).is_some(),
            "Use an HTTPS or loopback HTTP URL without credentials or fragments.",
        )?;
        let browser = match self.grant {
            Grant::Code => Some((self.authorization()?, callback_url(&self.callback_uri)?)),
            Grant::Password => {
                ensure(
                    self.authorization_endpoint.is_empty() && self.callback_uri.is_empty(),
                    "Omit the authorization endpoint and the callback from a password sign-in.",
                )?;
                None
            }
        };
        if let Some(request) = &self.token_request {
            ensure(
                self.grant == Grant::Password,
                "Set auth.tokenRequest only for a password sign-in.",
            )?;
            request.validate()?;
        }
        let token = checked_url(
            parse_endpoint(&self.token_endpoint),
            "Use a valid token URL and omit OAuth parameters from its query.",
            |k| {
                matches!(k, "grant_type" | "code" | "client_id" | "redirect_uri")
                    || matches!(k, "code_verifier" | "refresh_token" | "resource")
                    || matches!(k, "username" | "password")
            },
        )?;
        let bad_scope = self
            .scopes
            .iter()
            .any(|s| s.is_empty() || s.chars().any(|c| c.is_whitespace() || c.is_control()));
        ensure(
            !self.client_id.trim().is_empty() && !self.client_id.chars().any(char::is_control),
            "Configure a valid OAuth client ID without control characters.",
        )?;
        ensure(
            !bad_scope,
            "Configure OAuth scopes without whitespace or control characters.",
        )?;
        ensure(
            exact_secrets::check_app_name(&self.access_secret).is_ok(),
            ACCESS_NAME_HELP,
        )?;
        Ok(Endpoints { token, browser })
    }

    fn authorization(&self) -> Result<Url, AuthError> {
        checked_url(
            parse_endpoint(&self.authorization_endpoint),
            "Use a valid authorization URL and omit OAuth parameters from its query.",
            |k| {
                matches!(k, "response_type" | "client_id" | "redirect_uri" | "scope")
                    || matches!(k, "state" | "code_challenge" | "code_challenge_method")
            },
        )
    }
}

/// The scheme a system sign-in sheet waits on for `callback_uri`, by the rule
/// [`AuthConfig::validate`] applies to the callback.
pub fn callback_scheme(callback_uri: &str) -> Result<String, AuthError> {
    callback_url(callback_uri).map(|url| url.scheme().to_owned())
}

fn callback_url(raw: &str) -> Result<Url, AuthError> {
    checked_url(
        parse_callback(raw),
        "Use a custom callback scheme and omit OAuth parameters from its query.",
        |k| {
            matches!(k, "code" | "state" | "iss" | "error")
                || matches!(k, "error_description" | "error_uri")
        },
    )
}

pub fn parse_endpoint(raw: &str) -> Option<Url> {
    let (_, address) = raw.split_once(':')?;
    let authority = address.strip_prefix("//")?.split(['/', '?', '#']).next()?;
    let url = parse_url(raw)?;
    if authority.is_empty() || url.host().is_none() || url.port() == Some(0) {
        return None;
    }
    let raw_host = authority.split(':').next()?;
    match url.scheme() {
        "https" => Some(url),
        "http" if raw_host == "127.0.0.1" || raw_host.eq_ignore_ascii_case("localhost") => {
            Some(url)
        }
        _ => None,
    }
}

pub(crate) fn parse_callback(raw: &str) -> Option<Url> {
    let url = parse_url(raw)?;
    let s = url.scheme();
    let forbidden = matches!(s, "http" | "https" | "ws" | "wss" | "javascript" | "data")
        || matches!(
            s,
            "file" | "ftp" | "about" | "blob" | "mailto" | "tel" | "sms"
        );
    (!url.cannot_be_a_base() && !forbidden && (url.host().is_some() || !url.path().is_empty()))
        .then_some(url)
}

fn parse_url(raw: &str) -> Option<Url> {
    if raw.trim() != raw || raw.contains('\\') || raw.bytes().any(|b| b.is_ascii_control()) {
        return None;
    }
    let url = Url::parse(raw).ok()?;
    let (_, after_scheme) = raw.split_once(':')?;
    let authority = after_scheme
        .strip_prefix("//")
        .and_then(|part| part.split(['/', '?', '#']).next());
    (url.fragment().is_none() && authority.is_none_or(|part| !part.contains('@'))).then_some(url)
}
