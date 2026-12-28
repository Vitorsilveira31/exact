//! The addresses a Linux app may open or read, and the requests its plan may declare.
use super::{
    clock,
    streams::{declared_url, sends_headers, socket_message},
    App, Provider,
};
use exact_plan::{FetchesRow, Plan};

pub const LOOPBACK_CLIENT_HEADER: &str = "X-Exact-Loopback-Client";

pub const HEADERS_REPAIR: &str = "No custom headers are sent, except `X-Exact-Loopback-Client` to http://127.0.0.1 or http://[::1], with a value of up to 64 letters, digits, dots, hyphens or underscores.";

/// Whether `value` may name the app, in public, to the local service at `url`.
pub fn loopback_client(url: &str, value: &str) -> bool {
    url.starts_with("http://")
        && read_url(url)
        && (1..=64).contains(&value.len())
        && value
            .bytes()
            .all(|b| b.is_ascii_alphanumeric() || matches!(b, b'.' | b'-' | b'_'))
}

/// Whether a request names the app to a local service.
pub fn names_client(plan: &Plan) -> bool {
    plan.fetches.iter().any(|request| {
        plan.fetch_parts(request.headers)
            .any(|(name, _)| name.eq_ignore_ascii_case(LOOPBACK_CLIENT_HEADER))
    })
}

/// Whether a desktop window can send each header that `request` declares: the client
/// identifier, and the content type of a JSON body. The compiler refuses a repeated header.
pub fn request_headers(plan: &Plan, request: &FetchesRow) -> bool {
    plan.fetch_parts(request.headers).all(|(name, value)| {
        if name.eq_ignore_ascii_case(LOOPBACK_CLIENT_HEADER) {
            loopback_client(plan.str(request.url), value)
        } else {
            name.eq_ignore_ascii_case("content-type")
                && value == "application/json"
                && !plan.str(request.body).is_empty()
        }
    })
}

/// The compiler expands path arguments. An argument must never select an authority.
pub fn read_url(url: &str) -> bool {
    let Some((scheme, rest)) = url.split_once("://") else {
        return false;
    };
    let host = rest.split(['/', '?']).next().unwrap_or_default();
    if host.contains(['@', '{', '}']) || url.contains(['#', '\\']) {
        return false;
    }
    let Ok(authority) = host.parse::<http::uri::Authority>() else {
        return false;
    };
    let name = authority.host();
    if name.is_empty() || (name.len() != host.len() && authority.port_u16().is_none()) {
        return false;
    }
    match scheme {
        "https" => true,
        "http" => matches!(name, "127.0.0.1" | "[::1]"),
        _ => false,
    }
}

/// Whether `url` is what [`read_url`] accepts, with the scheme of a WebSocket.
pub fn socket_url(url: &str) -> bool {
    let rest = url.strip_prefix("ws");
    rest.is_some_and(|rest| read_url(&format!("http{rest}")))
}

/// The address rule for WebSocket sources on both desktop hosts.
pub fn invalid_socket_url(url: &str) -> Option<&'static str> {
    (url.starts_with("ws") && !socket_url(url)).then_some(
        "Use wss:// for a WebSocket, or ws:// on a numeric loopback address (127.0.0.1 or [::1]) in a development build.",
    )
}

pub fn web_link(value: &str) -> bool {
    let base = value.split('#').next().unwrap_or_default();
    value.starts_with("https://") && read_url(base) && value.chars().all(|c| !c.is_control())
}

// Reserve host facts before matching operations. A URL cannot claim the
// same slot and a second slot cannot masquerade as the same source.
pub(crate) fn window_sources(
    app: &App,
    plan: &Plan,
    provider: Provider,
) -> Result<std::collections::BTreeSet<usize>, String> {
    let mut ids = std::collections::BTreeSet::new();
    let mut names = std::collections::BTreeSet::new();
    for (id, source) in plan.sources.iter().enumerate() {
        let name = plan.str(source.name);
        if !names.insert(name) {
            return Err("duplicate Linux data source".into());
        }
        if matches!(name, "exactPage" | "exactViewport") {
            let window = provider.data_commands() || super::module_commands(app, plan);
            if !window && !plan.split_source(source.name) {
                return Err("Linux window facts require a window presenter".into());
            }
            ids.insert(id);
        }
        if name == "exactTime" && clock(app, plan) {
            ids.insert(id);
        }
        if name == "exactSurface" && app.surfaces.is_some() {
            ids.insert(id);
        }
    }
    Ok(ids)
}

pub(crate) fn network(app: &App, plan: &Plan) -> Result<(), String> {
    if app.provider(plan).submits() && plan.app_id != app.id {
        return Err("use the declared app id for Linux submissions".into());
    }
    let mut sources = window_sources(app, plan, app.provider(plan))?;
    for call in plan.modules.iter() {
        if call.source.0 as usize >= plan.sources.len() || !sources.insert(call.source.0 as usize) {
            return Err("each Linux module operation needs its own source".into());
        }
    }
    for read in plan.fetches.iter() {
        let method = plan.str(read.method);
        let body = plan.str(read.body);
        let source = plan
            .sources
            .get(read.source.0 as usize)
            .ok_or("missing Linux source")?
            .name;
        if method != "GET" && plan.resources.iter().any(|r| r.source == source) {
            let query = match body {
                "graphql" => {
                    exact_plan::launch_set::is_readonly_graphql_document(plan.str(read.document))
                }
                "json" => plan
                    .fetch_parts(read.params)
                    .any(|(name, _)| name == "query"),
                _ => false,
            };
            if method != "POST" || !query {
                return Err("a Linux resource needs GET or a read-only GraphQL POST".into());
            }
        }
        // The connection carries the message, so it has no address of its own.
        let message = socket_message(&app.streams, plan, &read);
        let headers = request_headers(plan, &read);
        let valid = match method {
            _ if message => true,
            "GET" => body.is_empty() && (headers || sends_headers(&app.streams, plan, &read)),
            "POST" | "PATCH" => matches!(body, "" | "json" | "graphql") && headers,
            _ => false,
        };
        if !valid
            || !sources.insert(read.source.0 as usize)
            || plan.str(read.origin) == Plan::SERVING_ORIGIN
            || !(message || declared_url(&app.streams, plan, &read))
        {
            if let Some(why) = invalid_socket_url(plan.str(read.url)) {
                return Err(format!("Linux cannot open `{}`. {why}", plan.str(read.url)));
            }
            return Err(format!("Linux needs GET or a JSON POST or PATCH over HTTPS or numeric loopback HTTP. {HEADERS_REPAIR}"));
        }
    }
    if sources.len() != plan.sources.len() {
        return Err("Linux needs a declared URL for every remote source".into());
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn client_identifier_admission_is_limited_to_numeric_loopback() {
        let app: App =
            serde_json::from_str(r#"{"id":"dev.example.client","name":"Client","dev":true}"#)
                .unwrap();
        let check = |method: &str, url: &str, headers: &[(&str, &str)]| {
            let calls = match method {
                "GET" => "  resource subject = mailbox(\"inbox\") as shape string\n  view:\n    text subject\n",
                _ => "  mutation subject as shape string\n  action file:\n    send subject = mailbox(\"inbox\")\n  view:\n    button \"File\" press=file\n",
            };
            let headers: String = headers
                .iter()
                .map(|(name, value)| format!("  header \"{name}\" \"{value}\"\n"))
                .collect();
            let mut plan = contract::compile(&format!(
                r#"source mailbox(name: string) -> string:
  url "{url}"
  method "{method}"
{headers}
component Inbox:
{calls}"#
            ))
            .unwrap();
            plan.app_id.clone_from(&app.id);
            network(&app, &plan)
        };
        let marker = (LOOPBACK_CLIENT_HEADER, "mail-reader");
        let local = "http://127.0.0.1:1/{name}";
        let long = "a".repeat(65);
        for method in ["GET", "POST", "PATCH"] {
            for url in [local, "http://[::1]:1/{name}"] {
                assert_eq!(check(method, url, &[marker]), Ok(()), "{method}");
            }
            for (url, headers) in [
                ("https://example.test/{name}", &[marker][..]),
                ("https://127.0.0.1:1/{name}", &[marker]),
                (local, &[("Authorization", "mail-reader")]),
                (local, &[("Content-Type", "application/json")]),
                (local, &[marker, ("X-Key", "k")]),
                (local, &[(LOOPBACK_CLIENT_HEADER, "two words")]),
                (local, &[(LOOPBACK_CLIENT_HEADER, "")]),
                (local, &[(LOOPBACK_CLIENT_HEADER, long.as_str())]),
                (local, &[(LOOPBACK_CLIENT_HEADER, "{name}")]),
            ] {
                let refusal =
                    check(method, url, headers).expect_err(&format!("{method} {url} {headers:?}"));
                assert!(refusal.contains(LOOPBACK_CLIENT_HEADER), "{refusal}");
            }
        }
    }
}
