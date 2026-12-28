//! Event streams and WebSockets that `app.json` declares (LLP 1016.000).
use super::{previews, Manifest, StreamRefusal};

/// Callbacks and the idle deadline for a declared web event stream (LLP 1016.000 D1).
#[derive(Clone, serde::Deserialize)]
#[serde(deny_unknown_fields)]
pub struct EventStream {
    /// Root action to run for each decoded event.
    pub on_event: String,
    /// Root action to run when the connection opens.
    pub on_open: Option<String>,
    /// Root action to run when the current connection ends.
    pub on_end: Option<String>,
    /// Maximum interval between incoming bytes.
    pub idle_ms: Option<u64>,
    /// Open another connection when one drops, after a growing delay.
    #[serde(default)]
    pub reconnect: bool,
}

/// A stream bound to the plan that issues the request.
#[derive(Clone, Copy)]
pub struct ResolvedStream {
    /// Declared resource name.
    pub resource: exact_plan::StrId,
    /// URL template when this resource receives WebSocket messages.
    pub socket_url: Option<exact_plan::StrId>,
    /// Action that receives each decoded value.
    pub on_event: exact_plan::ActionsId,
    /// Optional action on opening the subscription.
    pub on_open: Option<exact_plan::ActionsId>,
    /// Optional action on a clean close or failure.
    pub on_end: Option<exact_plan::ActionsId>,
    /// Transport idle deadline in milliseconds.
    pub idle: u64,
    /// Whether a dropped connection opens again.
    pub reconnect: bool,
    /// Whether each line is a value, as the source's `Accept` header asks.
    pub ndjson: bool,
}

pub(super) const NO_STREAMS: &str = "event_streams needs a standalone app with no canvas, world, collection, sign-in or host pack. Remove those from this target, or read a separate source that answers once.";

/// The `Accept` header that makes a stream read a value from each line (LLP 1016.000 D10).
const NDJSON: &str = "application/x-ndjson";

impl ResolvedStream {
    /// The media type that the request accepts and the answer must have.
    pub fn media(&self) -> &'static str {
        if self.ndjson {
            NDJSON
        } else {
            "text/event-stream"
        }
    }
}

impl ResolvedStream {
    /// Check the address of a WebSocket against `net.websocket` in the manifest's grants.
    /// Only a development build opens `ws:`, and only on loopback.
    pub fn check_socket(
        &self,
        plan: &exact_plan::Plan,
        manifest: &serde_json::Value,
        development: bool,
    ) -> Result<(), String> {
        let Some(url) = self.socket_url else {
            return Ok(());
        };
        let name = plan.str(self.resource);
        let url = url::Url::parse(plan.str(url)).map_err(|e| e.to_string())?;
        let loopback = match url.host() {
            Some(url::Host::Ipv4(ip)) => ip.is_loopback(),
            Some(url::Host::Ipv6(ip)) => ip.is_loopback(),
            host => host == Some(url::Host::Domain("localhost")),
        };
        if url.scheme() == "ws" && !(development && loopback) {
            return Err(format!(
                "{name} needs wss:// outside a loopback development build"
            ));
        }
        let grants = manifest["grants"].as_array().into_iter().flatten();
        let grants = (grants.filter_map(serde_json::Value::as_str))
            .filter(|g| g.split_whitespace().next() == Some("net.websocket"))
            .collect::<Vec<_>>()
            .join("\n");
        if exact_data_seam::grants::admitting(&grants, None, url.as_str()).is_none() {
            return Err(format!(
                "Add `net.websocket {}` to grants in app.json for `{name}`",
                url.origin().ascii_serialization()
            ));
        }
        Ok(())
    }
}

impl EventStream {
    /// Bind one declaration for both web publication and hostless testing.
    pub fn resolve(&self, plan: &exact_plan::Plan, name: &str) -> Result<ResolvedStream, String> {
        use exact_plan::{ActionsId, Opcode, ResourcesId};
        let matches = plan
            .resources
            .iter()
            .enumerate()
            .filter(|(_, r)| plan.str(r.name) == name)
            .collect::<Vec<_>>();
        let &[(i, row)] = matches.as_slice() else {
            return Err(format!(
                "event_streams.{name} must select one declared resource"
            ));
        };
        if plan.pagination(ResourcesId(i as u32)).is_some() {
            return Err(format!("{name} is paginated and needs one reply per page"));
        }
        if !row.each.is_empty() {
            return Err(format!("Remove `for` from {name}. Each row would hold a connection, and a browser allows six to a host over HTTP/1.1. Read one stream that carries every row"));
        }
        if row.keep {
            return Err(format!(
                "Remove `keep` from {name}. An event from an earlier visit would be shown as if it were live"
            ));
        }
        let fetch = plan
            .fetch_named(plan.str(row.source))
            .ok_or_else(|| format!("{name} needs a declared source with a URL"))?;
        let origin = plan.str(fetch.origin);
        let socket = origin.starts_with("wss://") || origin.starts_with("ws://");
        let accept = (plan.fetch_parts(fetch.headers))
            .find_map(|(n, value)| n.eq_ignore_ascii_case("accept").then_some(value));
        let ndjson = accept.is_some_and(|value| value.trim().eq_ignore_ascii_case(NDJSON));
        if plan.str(fetch.method) != "GET" || !plan.str(fetch.body).is_empty() {
            return Err(format!("{name} needs a GET without a body"));
        }
        if accept.is_some() && (!ndjson || socket) {
            return Err(format!(
                "Remove the Accept header from the source of {name} to read server-sent events, or set it to `{NDJSON}` over HTTP to read a JSON value from each line"
            ));
        }
        let callback = |name: &str| -> Result<ActionsId, String> {
            let mut candidates = plan
                .actions
                .iter()
                .enumerate()
                .filter(|(_, a)| plan.str(a.name) == name);
            let Some((id, action)) = candidates.next() else {
                return Err(format!("Missing stream action {name}"));
            };
            if candidates.next().is_some()
                || action.params.len != 0
                || exact_plan::bytecode::instructions(&plan.code_at(action.body))
                    .any(|op| op.is_ok_and(|i| i.op == Opcode::Refresh))
            {
                return Err(format!("Stream action {name} must be unique, take no arguments and never refresh resources"));
            }
            Ok(ActionsId(id as u32))
        };
        let idle = self.idle_ms.unwrap_or(60000);
        if !(100..=3600000).contains(&idle) {
            return Err(format!("{name} idle_ms must be between 100 and 3600000"));
        }
        Ok(ResolvedStream {
            resource: row.name,
            socket_url: socket.then_some(fetch.url),
            on_event: callback(&self.on_event)?,
            on_open: self.on_open.as_deref().map(callback).transpose()?,
            on_end: self.on_end.as_deref().map(callback).transpose()?,
            idle,
            reconnect: self.reconnect,
            ndjson,
        })
    }
}

impl Manifest {
    /// [`Self::stream_rows`], in a standalone app without sign-in.
    pub fn native_streams(
        &self,
        plan: &exact_plan::Plan,
        standalone: bool,
        development: bool,
    ) -> Result<String, String> {
        self.native_streams_located(plan, standalone, development)
            .map_err(String::from)
    }

    /// Like [`Self::native_streams`], retaining the resource that caused a refusal.
    pub fn native_streams_located(
        &self,
        plan: &exact_plan::Plan,
        standalone: bool,
        development: bool,
    ) -> Result<String, StreamRefusal> {
        let streams = self.json["event_streams"].is_object();
        if streams && (!standalone || self.draws_in_rust() || self.json.get("auth").is_some()) {
            return Err(NO_STREAMS.to_owned().into());
        }
        self.stream_rows_located(plan, development)
    }

    /// The declared streams as a native build gives them to its engine. One row for each:
    /// the resource, `on_event`, `on_open`, `on_end`, `idle_ms`, `reconnect` and format
    /// (`0` for SSE, `1` for NDJSON or `socket`). A missing action is `-`.
    pub fn stream_rows(
        &self,
        plan: &exact_plan::Plan,
        development: bool,
    ) -> Result<String, String> {
        self.stream_rows_located(plan, development)
            .map_err(String::from)
    }

    /// Keep the resource that selected a refused WebSocket for source diagnostics.
    pub fn stream_rows_located(
        &self,
        plan: &exact_plan::Plan,
        development: bool,
    ) -> Result<String, StreamRefusal> {
        let Some(streams) = self.json["event_streams"].as_object() else {
            return Ok(String::new());
        };
        let rows = streams.iter().map(|(name, options)| {
            let stream = <EventStream as serde::Deserialize>::deserialize(options)
                .map_err(|error| format!("event_streams.{name}: {error}"))?;
            let bound = stream.resolve(plan, name)?;
            bound
                .check_socket(plan, &self.json, development)
                .map_err(|message| StreamRefusal {
                    message,
                    resource: plan
                        .resources
                        .iter()
                        .position(|r| r.name == bound.resource)
                        .map(|i| exact_plan::ResourcesId(i as u32)),
                })?;
            Ok(format!(
                "{name} {} {} {} {} {} {}",
                stream.on_event,
                stream.on_open.as_deref().unwrap_or("-"),
                stream.on_end.as_deref().unwrap_or("-"),
                bound.idle,
                u8::from(bound.reconnect),
                if bound.socket_url.is_some() {
                    "socket"
                } else if bound.ndjson {
                    "1"
                } else {
                    "0"
                },
            ))
        });
        rows.collect::<Result<Vec<_>, StreamRefusal>>()
            .map(|rows| rows.join("\n"))
    }

    pub(crate) fn check_sockets(
        &self,
        file: &contract_syntax::File,
        host: Option<&str>,
        web: bool,
    ) -> Result<(), contract_lower::LowerError> {
        for source in &file.sources {
            if !source.is_socket() && source.socket_target().is_none() {
                continue;
            }
            let name = &source.name;
            let fail = |message| contract_lower::LowerError {
                id: "source-line",
                message,
                span: source.span,
            };
            if !web
                && !matches!(
                    host,
                    Some("ios" | "macos" | "android" | "linux" | "windows")
                )
            {
                return Err(fail(format!("WebSocket source `{name}` needs the web publisher or an iOS, macOS, Android, Linux or Windows build. Use a separate HTTP source on this target.")));
            }
            // The browser's constructor takes a URL and subprotocols.
            let mut headers = source.lines.iter().filter(|line| line.key == "header");
            let refused = headers.find_map(|line| match line.words.first() {
                Some(
                    contract_syntax::SourceWord::Bare(field)
                    | contract_syntax::SourceWord::Quoted(field),
                ) if !field.eq_ignore_ascii_case("sec-websocket-protocol") => Some(field),
                _ => None,
            });
            if let Some(field) = refused.filter(|_| host == Some("web")) {
                return Err(fail(format!("A browser cannot set `{field}` on WebSocket source `{name}`. Use one Sec-WebSocket-Protocol token for a subprotocol or a single-use ticket in the URL for authentication.")));
            }
            let resources = file.components.iter().flat_map(|c| &c.resources);
            let one_shot = previews(file, name);
            let mut owners = resources.filter(|r| r.source == *name);
            if let Some(target) = source.socket_target() {
                if !file
                    .sources
                    .iter()
                    .any(|s| s.name == target && s.is_socket())
                {
                    return Err(fail(format!("For `socket {target}`, name a WebSocket source used by a resource in `event_streams`.")));
                }
                if one_shot || owners.next().is_some() {
                    return Err(fail(format!(
                        "Use `send` with socket message `{name}` in an action."
                    )));
                }
                continue;
            }
            let root = file.components.first();
            let selected = owners.next().is_some_and(|r| {
                root.is_some_and(|c| c.resources.contains(r))
                    && self.json["event_streams"].get(&r.name).is_some()
            });
            if !selected
                || owners.next().is_some()
                || one_shot
                || file
                    .components
                    .iter()
                    .flat_map(|c| &c.actions)
                    .any(|a| contract_lower::send_using(&a.body, name, false).is_some())
            {
                return Err(fail(format!("Use WebSocket source `{name}` only on one root resource named by `event_streams`.")));
            }
        }
        Ok(())
    }

    /// The actions of the root component that app.json starts.
    pub(crate) fn started_actions(&self) -> Vec<&str> {
        let streams = self.json["event_streams"].as_object();
        let streams = streams.into_iter().flat_map(|streams| streams.values());
        streams
            .flat_map(|stream| ["on_event", "on_open", "on_end"].map(|on| stream[on].as_str()))
            .flatten()
            .collect()
    }

    pub(crate) fn event_streams(
        &self,
        root: Option<&contract_syntax::Component>,
    ) -> Result<Vec<(String, EventStream)>, String> {
        let Some(streams) = self.json.get("event_streams") else {
            return Ok(Vec::new());
        };
        let streams = streams
            .as_object()
            .filter(|rows| !rows.is_empty())
            .ok_or("event_streams must name at least one root resource")?;
        let root = root.ok_or("event_streams requires a root component")?;
        streams
            .iter()
            .map(|(name, options)| {
                let stream: EventStream = serde::Deserialize::deserialize(options)
                    .map_err(|error| format!("event_streams.{name}: {error}"))?;
                if !root.resources.iter().any(|resource| resource.name == *name) {
                    return Err(format!(
                        "event_streams.{name} must select one declared root resource"
                    ));
                }
                for action in [
                    Some(&stream.on_event),
                    stream.on_open.as_ref(),
                    stream.on_end.as_ref(),
                ]
                .into_iter()
                .flatten()
                {
                    if !root.actions.iter().any(|declared| declared.name == *action) {
                        return Err(format!(
                            "Missing stream action {action} on the root component"
                        ));
                    }
                }
                Ok((name.clone(), stream))
            })
            .collect()
    }
}

#[cfg(test)]
mod stream_tests {
    use crate::Manifest;

    #[test]
    fn only_a_development_build_streams_from_a_loopback_ws_address() {
        for (origin, release) in [("wss://feed.example", true), ("ws://127.0.0.1", false)] {
            let source = format!(
                r#"source updates() -> string:
  url "{origin}/updates"
component App:
  resource value = updates() as shape string?
  action record:
  view:
    text "Hi"
"#
            );
            let plan = crate::compile(&source).unwrap();
            let manifest = Manifest {
                json: serde_json::json!({
                    "grants": [format!("net.websocket {origin}")],
                    "event_streams": {"value": {"on_event": "record"}}
                }),
                id: "test.app".into(),
                name: "Test".into(),
                declared: true,
            };
            let rows = |development| manifest.native_streams(&plan, true, development);
            assert_eq!(rows(true).unwrap(), "value record - - 60000 0 socket");
            match rows(false) {
                Ok(row) => assert!(release, "{row}"),
                Err(why) => assert!(!release && why.contains("needs wss://"), "{why}"),
            }
        }
    }
}
