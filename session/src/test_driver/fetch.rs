//! Check the HTTP requests an authored test released, and hold the replies to
//! requests and calls back.
use super::{call, settle, Request, TestResult};
use crate::api::{Answer, Op, ReplySelector};
use crate::client::Client;
use crate::test_faults::Faults;
use contract_syntax::{Span, Step};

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
            format!("{method} {url}{fields} {}", String::from_utf8_lossy(body))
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

pub(super) fn defer(client: &Client, step: &Step, faults: &Faults) -> Result<(), String> {
    match step {
        Step::DeferFetch {
            prefix,
            method,
            span,
        } => {
            let selector = ReplySelector::Fetch(prefix.clone(), method.clone());
            hold(client, selector, *span, faults)
        }
        Step::DeferCall { source, span } => {
            hold(client, ReplySelector::Call(source.clone()), *span, faults)
        }
        Step::ReleaseFetch {
            prefix,
            method,
            times,
            ..
        } => {
            let selector = ReplySelector::Fetch(prefix.clone(), method.clone());
            release(client, selector, *times)
        }
        Step::ReleaseCall { source, times, .. } => {
            release(client, ReplySelector::Call(source.clone()), *times)
        }
        _ => unreachable!("only a `defer` or `release` of `fetch` or `call` reaches this"),
    }
}

fn hold(
    client: &Client,
    selector: ReplySelector,
    span: Span,
    faults: &Faults,
) -> Result<(), String> {
    call(client, Op::TestDefer(selector.clone()))?;
    faults.lock().defers(selector, span);
    Ok(())
}

fn release(client: &Client, selector: ReplySelector, times: Option<u32>) -> Result<(), String> {
    call(client, Op::TestRelease { selector, times })?;
    settle(client)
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
