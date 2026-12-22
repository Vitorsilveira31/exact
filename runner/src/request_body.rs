//! A request body read from an app file, and a reply written to one (LLP 1108 D6 R2).
use super::{Request, MAX_BODY_FROM_PATH};

/// The largest bound of a [`Request::body_range`]: JavaScript's largest safe
/// integer, so a range a module names is exact.
const MAX_BODY_RANGE: u64 = (1 << 53) - 1;

impl Request {
    /// With its body read from the app file `path` when the host runs it
    /// (see [`Request::body_from`]): `fetch(url, {exactBodyFrom})`.
    pub fn body_from(mut self, path: impl Into<String>) -> Self {
        self.body_from = Some(path.into());
        self
    }

    /// With only the bytes of its [`Request::body_from`] file from `start` up
    /// to `end`, or to the file's end (see [`Request::body_range`]):
    /// `fetch(url, {exactBodyFrom: {path, start, end}})`.
    pub fn body_range(mut self, start: u64, end: Option<u64>) -> Self {
        self.body_range = Some((start, end));
        self
    }

    /// Why this request's [`Request::body_from`] is refused, if it is: a
    /// path that is not `app:/`, a [`Request::body_range`] without one, out of
    /// order or past 2^53 - 1, a body beside it, a `GET` or `HEAD`, or work
    /// that is not HTTP. The path's grant and the file are the host's to check.
    pub fn body_from_refusal(&self) -> Option<&'static str> {
        let Some(path) = self.body_from.as_deref() else {
            return self
                .body_range
                .is_some()
                .then_some("exactBodyFrom: a range needs a path");
        };
        if self.body_range.is_some_and(|(start, end)| {
            let end = end.unwrap_or(start);
            start > end || end > MAX_BODY_RANGE
        }) {
            return Some("exactBodyFrom {path, start, end}: start and end are integers, 0 <= start <= end <= 9007199254740991");
        }
        if !path.starts_with("app:/") {
            Some("exactBodyFrom must be an app:/ path")
        } else if path.len() > MAX_BODY_FROM_PATH {
            Some("exactBodyFrom: a path is at most 4096 bytes")
        } else if !self.body.is_empty() {
            Some("fetch: a request has one body: body or exactBodyFrom")
        } else if self.stream
            && ["ws:", "wss:"].iter().any(|scheme| {
                self.url
                    .get(..scheme.len())
                    .is_some_and(|s| s.eq_ignore_ascii_case(scheme))
            })
        {
            Some("exactBodyFrom: a WebSocket sends no body")
        } else if ["GET", "HEAD"]
            .iter()
            .any(|m| self.method.eq_ignore_ascii_case(m))
        {
            Some("fetch: a GET or HEAD request cannot have a body")
        } else if self.storage.is_some()
            || self.continuation.is_some()
            || self.surface.is_some()
            || self.is_native()
            || self.is_auth()
            || self.is_share_ack()
        {
            Some("only HTTP takes exactBodyFrom")
        } else {
            None
        }
    }

    /// With a 2xx reply's body written to the app file `path` (see
    /// [`Request::body_to`]): `fetch(url, {exactBodyTo})`.
    pub fn body_to(mut self, path: impl Into<String>) -> Self {
        self.body_to = Some(path.into());
        self
    }

    /// Why this request's [`Request::body_to`] is refused, if it is: a path
    /// that is not a plain `app:/` one, a stream, a `HEAD` (its reply has no
    /// body to write), or work that is not HTTP. The path's grant and its
    /// parent directory are the host's to check.
    pub fn body_to_refusal(&self) -> Option<&'static str> {
        let path = self.body_to.as_deref()?;
        let segments = path.get(5..).unwrap_or("").split('/');
        if !path.starts_with("app:/") {
            Some("exactBodyTo must be an app:/ path")
        } else if path.len() > MAX_BODY_FROM_PATH {
            Some("exactBodyTo: a path is at most 4096 bytes")
        } else if path.contains('\0') || segments.into_iter().any(|s| s == "." || s == "..") {
            Some("exactBodyTo: an app:/ path has no . or .. segment")
        } else if self.stream {
            Some("exactBodyTo: a stream's body is its messages, not a file")
        } else if self.method.eq_ignore_ascii_case("HEAD") {
            Some("exactBodyTo: a HEAD reply has no body to write")
        } else if self.storage.is_some()
            || self.continuation.is_some()
            || self.surface.is_some()
            || self.is_native()
            || self.is_auth()
            || self.is_share_ack()
        {
            Some("only HTTP takes exactBodyTo")
        } else {
            None
        }
    }
}
