//! Check the HTTP requests an authored test released, and hold the replies to
//! requests and calls back.
use super::{call, settle, Request, TestResult};
use crate::api::{Answer, Op, ReplySelector};
use crate::client::Client;
use crate::test_faults::Faults;
use contract_syntax::{SentFile, Step};
use std::path::Path;

pub(super) fn take_requests(
    client: &Client,
    faults: Option<&Faults>,
) -> Result<(Vec<Request>, Vec<String>), String> {
    let Answer::Work(work) = call(client, Op::TakeWork)? else {
        return Err("the session did not return its released work".into());
    };
    let mut labels = faults
        .map(|f| std::mem::take(&mut f.lock().secret_headers))
        .unwrap_or_default();
    Ok(work
        .into_iter()
        .map(|w| {
            let fields = labels.remove(&w.capability.ticket).unwrap_or_default();
            ((w.method, w.url, w.body), fields)
        })
        .unzip())
}

fn format_requests(issued: &[Request], labels: &[String]) -> String {
    if issued.is_empty() {
        return "no HTTP requests".into();
    }
    issued
        .iter()
        .zip(labels)
        .map(|((method, url, body), fields)| {
            let body = match std::str::from_utf8(body) {
                Ok(text) => text.into(),
                Err(_) => format!("({} bytes)", body.len()),
            };
            format!("{method} {url}{fields} {body}")
                .trim_end()
                .to_string()
        })
        .collect::<Vec<_>>()
        .join(", ")
}

pub fn checks_requests(steps: &[Step]) -> bool {
    steps.iter().any(|step| {
        matches!(
            step,
            Step::ExpectRequest { .. } | Step::ExpectNoRequests { .. } | Step::ExpectFetch { .. }
        )
    })
}

/// The replies that a `defer` or `release` names, and how many of them a release delivers.
pub(crate) fn selector(step: &Step, faults: &Faults) -> (ReplySelector, Option<Option<u32>>) {
    let call = |source: &str| ReplySelector::Call(faults.lock().plan_name(source));
    match step {
        Step::DeferFetch { prefix, method, .. } => {
            (ReplySelector::Fetch(prefix.clone(), method.clone()), None)
        }
        Step::DeferCall { source, .. } => (call(source), None),
        Step::ReleaseFetch {
            prefix,
            method,
            times,
            ..
        } => (
            ReplySelector::Fetch(prefix.clone(), method.clone()),
            Some(*times),
        ),
        Step::ReleaseCall { source, times, .. } => (call(source), Some(*times)),
        _ => unreachable!("only a `defer` or `release` of `fetch` or `call` reaches this"),
    }
}

pub(super) fn defer(client: &Client, step: &Step, faults: &Faults) -> Result<(), String> {
    let (selector, times) = selector(step, faults);
    if let Some(times) = times {
        call(client, Op::TestRelease { selector, times })?;
        return settle(client);
    }
    call(client, Op::TestDefer(selector.clone()))?;
    faults.lock().defers(selector, step.span());
    Ok(())
}

pub(super) fn expect(
    client: &Client,
    step: &Step,
    faults: &Faults,
    result: &mut TestResult,
) -> Result<(), String> {
    let mut fail = |why| result.assertions.push((step.span(), why));
    match step {
        Step::ExpectFetch { assertion, .. } => {
            if let Some(why) = faults.lock().check_fetch(assertion) {
                fail(why);
            }
        }
        Step::ExpectNoRequests { .. } | Step::ExpectRequest { .. } => {
            let (issued, labels) = take_requests(client, Some(faults))?;
            if let Some(why) = mismatch(step, faults, &issued, &labels)? {
                fail(why);
                result.request_mismatches.push((step.span().line, issued));
            }
        }
        _ => unreachable!("only request assertions reach this check"),
    }
    Ok(())
}

/// The bytes of the fixture that the step expects in a body.
fn sent_bytes(file: &SentFile, root: &Path) -> Result<Vec<u8>, String> {
    let SentFile { path, range } = file;
    let root = root.canonicalize().map_err(|e| e.to_string())?;
    let found = super::fixture(&root, path)
        .ok_or_else(|| format!("there is no file {path:?} in the test file's directory"))?;
    let mut bytes = std::fs::read(found).map_err(|e| format!("{path:?}: {e}"))?;
    if let Some((start, end)) = *range {
        let size = bytes.len();
        if end > size as u64 {
            return Err(format!("{path:?} has {size} bytes, not {end}"));
        }
        bytes.truncate(end as usize);
        bytes.drain(..start as usize);
    }
    Ok(bytes)
}

/// Why the requests of one batch are not the ones the step names.
pub(crate) fn mismatch(
    step: &Step,
    faults: &Faults,
    issued: &[Request],
    labels: &[String],
) -> Result<Option<String>, String> {
    use crate::request_json::{matches_request, parse_expected};
    let (wanted, hint) = match step {
        Step::ExpectRequest {
            method,
            url,
            file: Some(file),
            ..
        } => {
            let expected = sent_bytes(file, &faults.lock().fixtures)?;
            let hint = match issued {
                [(m, u, sent)] if m == method && u == url => {
                    if *sent == expected {
                        return Ok(None);
                    }
                    let same = sent.iter().zip(&expected).take_while(|(a, b)| a == b);
                    format!(" (the bodies differ from byte {})", same.count())
                }
                [] => faults.lock().unsent(),
                _ => String::new(),
            };
            let (path, size) = (&file.path, expected.len());
            let wanted = format!("exactly one {method} {url} with {size} bytes of {path:?}");
            (wanted, hint)
        }
        Step::ExpectRequest {
            method, url, body, ..
        } => {
            let parsed = parse_expected(body.as_deref())?;
            if matches_request(method, url, parsed.as_ref(), issued)? {
                return Ok(None);
            }
            let wanted = match body {
                Some(body) => format!("exactly one {method} {url} {body}"),
                None => format!("exactly one {method} {url}"),
            };
            let hint = match (body, issued) {
                (None, [(m, u, b)]) if m == method && u == url && std::str::from_utf8(b).is_err() => {
                    " (request carried bytes; name the file they come from, such as `file \"photo.jpg\"`)".into()
                }
                (None, [(m, u, b)]) if m == method && u == url && !b.is_empty() => {
                    " (request carried a JSON body; include the expected body after the URL)".into()
                }
                (_, []) => faults.lock().unsent(),
                _ => String::new(),
            };
            (wanted, hint)
        }
        _ if issued.is_empty() => return Ok(None),
        _ => ("no HTTP requests".into(), String::new()),
    };
    let released = format_requests(issued, labels);
    Ok(Some(format!(
        "expected {wanted}, released {released}{hint}"
    )))
}
