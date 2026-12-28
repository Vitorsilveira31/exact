//! Direct setup writes go only to the loopback listener selected by the test runner.
use super::cookies::{now, Jar};
use std::collections::BTreeMap;
use std::net::SocketAddr;
use std::time::Duration;
use ureq::http::{HeaderValue, Request};

pub(super) fn send(
    method: &str,
    path: &str,
    body: Option<&str>,
    persona: Option<(&str, &mut Jar)>,
    expected: Option<u16>,
) -> Result<(), String> {
    let endpoint = std::env::var("EXACT_TEST_SERVER").unwrap_or_default();
    let addr = endpoint
        .strip_prefix("http://")
        .and_then(|s| s.parse::<SocketAddr>().ok())
        .filter(|a| a.ip().is_loopback() && a.port() > 0)
        .ok_or("Set EXACT_TEST_SERVER to the test server's loopback origin, including the port")?;
    let origin = format!("http://{addr}");
    let path = path.strip_prefix(&origin).unwrap_or(path);
    if !path.starts_with('/') || path.starts_with("//") || path.contains(['#', '\\']) {
        return Err("Use a path under EXACT_TEST_SERVER, such as /items".into());
    }
    let mut request = Request::builder()
        .method(method)
        .uri(format!("{origin}{path}"));
    let mut sent = Vec::new();
    if let Some((name, jar)) = &persona {
        if let Some(mut token) = bearer(name)? {
            token.set_sensitive(true);
            request = request.header("Authorization", token);
        }
        let (cookies, names) = jar.header(path, now());
        if let Some(mut cookies) = cookies {
            cookies.set_sensitive(true);
            request = request.header("Cookie", cookies);
        }
        sent = names;
    }
    if body.is_some() {
        request = request.header("Content-Type", "application/json");
    }
    let request = request
        .body(body.unwrap_or_default().as_bytes())
        .map_err(|_| "Invalid test request")?;
    let agent = ureq::Agent::config_builder()
        .proxy(None)
        .max_redirects(0)
        .max_redirects_will_error(false)
        .http_status_as_error(false)
        .timeout_global(Some(Duration::from_secs(5)))
        .build()
        .new_agent();
    let reply = agent
        .run(request)
        .map_err(|_| "Could not reach the test server or read its response")?;
    let status = reply.status();
    let mut cookies = String::new();
    if let Some((name, jar)) = persona {
        jar.store(reply.headers(), &addr.ip().to_string(), path, now());
        cookies = match sent.is_empty() {
            true => format!(". The request as {name} sent no cookies"),
            false => format!(
                ". The request as {name} sent these cookies: {}",
                sent.join(", ")
            ),
        };
    }
    if expected.map_or_else(|| status.is_success(), |code| status == code) {
        Ok(())
    } else {
        let want = expected.map_or_else(|| "2xx".to_owned(), |code| code.to_string());
        Err(format!(
            "Expected HTTP {want} from the test server, received {}{cookies}",
            status.as_u16()
        ))
    }
}

/// The token that `EXACT_TEST_PERSONAS` holds for `name`, which needs none.
fn bearer(name: &str) -> Result<Option<HeaderValue>, String> {
    let tokens = std::env::var("EXACT_TEST_PERSONAS").unwrap_or_default();
    if tokens.is_empty() {
        return Ok(None);
    }
    let tokens: BTreeMap<String, String> = serde_json::from_str(&tokens)
        .map_err(|_| "Supply a JSON object of test tokens in EXACT_TEST_PERSONAS")?;
    let Some(token) = tokens.get(name) else {
        return Ok(None);
    };
    if token.is_empty() {
        return Err(format!(
            "The token of {name} in EXACT_TEST_PERSONAS is empty"
        ));
    }
    HeaderValue::from_str(&format!("Bearer {token}"))
        .map(Some)
        .map_err(|_| "The test persona has an invalid token".into())
}
