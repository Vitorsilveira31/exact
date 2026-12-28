//! The cookies that one name of `request … as NAME` keeps during a test, by RFC 6265 section 5.
use chrono::{NaiveDate, NaiveDateTime, NaiveTime};
use std::time::{SystemTime, UNIX_EPOCH};
use ureq::http::{HeaderMap, HeaderValue};

/// Milliseconds since 1970 by the computer's clock. The test's clock does not expire a cookie.
pub(super) fn now() -> i64 {
    let since = SystemTime::now().duration_since(UNIX_EPOCH);
    since.map_or(0, |time| time.as_millis() as i64)
}

/// A server under test may set `Secure`, which is accepted because the server is on loopback.
/// `HttpOnly` and `SameSite` restrict only pages.
#[derive(Default)]
pub(super) struct Jar(Vec<Cookie>);

struct Cookie {
    name: Vec<u8>,
    value: Vec<u8>,
    path: Vec<u8>,
    /// Absent when the cookie lasts for the whole test.
    expires: Option<i64>,
}

impl Jar {
    /// Keep what a reply from `host` to a request for `path` sets.
    pub(super) fn store(&mut self, headers: &HeaderMap, host: &str, path: &str, now: i64) {
        for header in headers.get_all("set-cookie") {
            let Some(cookie) = Cookie::parse(header.as_bytes(), host, path, now) else {
                continue;
            };
            let old = (self.0.iter())
                .position(|kept| kept.name == cookie.name && kept.path == cookie.path);
            // A replacement keeps its place, because cookies are sent oldest first.
            match old {
                Some(at) => self.0[at] = cookie,
                None => self.0.push(cookie),
            }
        }
    }

    /// The `Cookie` header for `path`, if any cookie applies, and the names in it.
    pub(super) fn header(&self, path: &str, now: i64) -> (Option<HeaderValue>, Vec<String>) {
        let path = without_query(path).as_bytes();
        let mut sent: Vec<_> = (self.0.iter())
            .filter(|cookie| cookie.expires.is_none_or(|at| at > now) && cookie.covers(path))
            .collect();
        sent.sort_by_key(|cookie| std::cmp::Reverse(cookie.path.len()));
        let pairs: Vec<_> = (sent.iter())
            .map(|cookie| [&cookie.name[..], &cookie.value].join(&b'='))
            .collect();
        let header = HeaderValue::from_bytes(&pairs.join(&b"; "[..])).ok();
        let names = (sent.iter())
            .map(|cookie| String::from_utf8_lossy(&cookie.name).into_owned())
            .collect();
        (header.filter(|_| !sent.is_empty()), names)
    }
}

impl Cookie {
    fn parse(line: &[u8], host: &str, path: &str, now: i64) -> Option<Self> {
        let mut parts = line.split(|&byte| byte == b';').map(pair);
        let (name, value) = parts.next()?;
        let value = value.filter(|_| !name.is_empty())?;
        let (mut domain, mut own_path) = (&b""[..], &b""[..]);
        let (mut max_age, mut expires) = (None, None);
        for (key, value) in parts {
            let value = value.unwrap_or_default();
            match key.to_ascii_lowercase().as_slice() {
                b"domain" => domain = value.strip_prefix(b".").unwrap_or(value),
                b"path" => own_path = value,
                b"max-age" => max_age = lifetime(value).or(max_age),
                b"expires" => expires = date(value).or(expires),
                _ => {}
            }
        }
        // The host is an IP address, which has no subdomains.
        if !domain.is_empty() && domain != host.as_bytes() {
            return None;
        }
        if !own_path.starts_with(b"/") {
            own_path = directory(without_query(path)).as_bytes();
        }
        Some(Self {
            name: name.to_vec(),
            value: value.to_vec(),
            path: own_path.to_vec(),
            expires: max_age.map(|age| now.saturating_add(age)).or(expires),
        })
    }

    fn covers(&self, path: &[u8]) -> bool {
        path.strip_prefix(&self.path[..]).is_some_and(|rest| {
            rest.is_empty() || rest.starts_with(b"/") || self.path.ends_with(b"/")
        })
    }
}

/// `name=value` without the spaces around either, or a word alone.
fn pair(part: &[u8]) -> (&[u8], Option<&[u8]>) {
    match part.iter().position(|&byte| byte == b'=') {
        Some(at) => (part[..at].trim_ascii(), Some(part[at + 1..].trim_ascii())),
        None => (part.trim_ascii(), None),
    }
}

fn without_query(path: &str) -> &str {
    path.split_once('?').map_or(path, |(path, _)| path)
}

/// The path of a cookie that names none: the request's, up to its last `/`.
fn directory(path: &str) -> &str {
    match path.rfind('/') {
        None | Some(0) => "/",
        Some(end) => &path[..end],
    }
}

/// `Max-Age` in milliseconds. A number too large to hold never expires.
fn lifetime(value: &[u8]) -> Option<i64> {
    let digits = value.strip_prefix(b"-").unwrap_or(value);
    if digits.is_empty() || !digits.iter().all(u8::is_ascii_digit) {
        return None;
    }
    if digits.len() < value.len() {
        return Some(0);
    }
    let seconds = std::str::from_utf8(digits).ok()?.parse::<i64>();
    Some(seconds.map_or(i64::MAX, |seconds| seconds.saturating_mul(1000)))
}

/// An `Expires` date by RFC 6265 section 5.1.1, which accepts the forms that servers have sent.
fn date(value: &[u8]) -> Option<i64> {
    let (mut time, mut day, mut month, mut year) = (None, None, None, None);
    let delimiter =
        |byte: &u8| matches!(byte, b'\t' | b' '..=b'/' | b';'..=b'@' | b'['..=b'`' | b'{'..=b'~');
    for word in value.split(delimiter).filter(|word| !word.is_empty()) {
        if time.is_none() && clock(word).is_some() {
            time = clock(word);
        } else if day.is_none() && number(word, 1, 2).is_some() {
            day = number(word, 1, 2);
        } else if month.is_none() && month_of(word).is_some() {
            month = month_of(word);
        } else if year.is_none() {
            year = number(word, 2, 4);
        }
    }
    let year = match year? {
        year @ 0..=69 => year + 2000,
        year @ 70..=99 => year + 1900,
        year => year,
    };
    let day = NaiveDate::from_ymd_opt(year as i32, month?, day?).filter(|_| year >= 1601)?;
    let at = NaiveDateTime::new(day, time?);
    Some(at.and_utc().timestamp_millis())
}

fn clock(word: &[u8]) -> Option<NaiveTime> {
    let mut parts = word.splitn(3, |&byte| byte == b':');
    let mut whole = || {
        let part = parts.next()?;
        number(part, 1, 2).filter(|_| part.iter().all(u8::is_ascii_digit))
    };
    let (hour, minute) = (whole()?, whole()?);
    NaiveTime::from_hms_opt(hour, minute, number(parts.next()?, 1, 2)?)
}

fn month_of(word: &[u8]) -> Option<u32> {
    const MONTHS: [&[u8]; 12] = [
        b"jan", b"feb", b"mar", b"apr", b"may", b"jun", b"jul", b"aug", b"sep", b"oct", b"nov",
        b"dec",
    ];
    let word = word.get(..3)?.to_ascii_lowercase();
    let at = MONTHS.iter().position(|month| *month == word)?;
    Some(at as u32 + 1)
}

/// The number that starts `word`, if it has `least` to `most` digits.
fn number(word: &[u8], least: usize, most: usize) -> Option<u32> {
    let digits = word.iter().take_while(|byte| byte.is_ascii_digit()).count();
    if !(least..=most).contains(&digits) {
        return None;
    }
    std::str::from_utf8(&word[..digits]).ok()?.parse().ok()
}

#[cfg(test)]
#[path = "cookies_tests.rs"]
mod tests;
