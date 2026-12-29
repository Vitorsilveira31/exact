//! One leased simulator per app. Each case reads UIKit in a fresh installation.
use super::*;
use crate::hosts::journal::TestJournal;
use crate::test_driver::{expect, TestResult};
use contract_syntax::{Span, Step, TestDecl};
use exact_session_host::Host;
use test_files::Case;
use web_test::Problem::{self, Failed, Incomplete};

enum Action<'a> {
    Open(&'a str, bool),
    Input(Record, String),
    Text(&'a str, &'a str),
}

fn action(step: &Step) -> Result<Action<'_>, String> {
    Ok(match step {
        Step::At { location, .. } => Action::Open(location, false),
        Step::Tap {
            form: contract_syntax::TapForm::Hover,
            ..
        } => {
            return Err(
                "iOS tests do not support hover. Use `exact test web` for pointer input.".into(),
            );
        }
        Step::ExpectText { target, value, .. } if !target.is_empty() => Action::Text(target, value),
        Step::Drag {
            target,
            dx,
            dy,
            over,
            to: None,
            from: None,
            mouse: false,
            into: None,
            press: None,
            hold: None,
            during,
            path,
            ..
        } if during.is_empty() && path.is_empty() && ((*dx == 0.) != (*dy == 0.)) => {
            let ms = over.unwrap_or(300.);
            if !(1.0..=10_000.0).contains(&ms) || ms.fract() != 0. {
                return Err("Give a whole drag duration from 1 to 10000 ms.".into());
            }
            // A finger moves against the change in content offset.
            let by = -(dx + dy);
            if !by.is_finite() {
                return Err("Give a finite drag distance.".into());
            }
            let drag = Record::Drag {
                test_id: target.clone(),
                by,
                horizontal: Some(*dy == 0.),
                duration_ms: ms as u32,
            };
            Action::Input(drag, format!("drag {target} {dx} {dy} over {ms}"))
        }
        Step::Drag { .. } => {
            return Err(
                "Drag along one scroll axis, as in `tap \"list\" drag 0 -80 over 300`.".into(),
            )
        }
        _ => {
            let Some((record, name)) = platform_input(step) else {
                return Err(step.host_refusal("ios").unwrap_or_else(|| {
                    format!(
                        "iOS tests do not support `{}`. Use `at`, plain `tap`, replacement `type`, \
                         `back`, a straight scroll drag or `expect text`.",
                        step.kind()
                    )
                }));
            };
            Action::Input(record, name)
        }
    })
}

fn admit(test: &TestDecl) -> Result<Vec<(Span, Action<'_>)>, (Span, String)> {
    if !test.hosts.is_empty() && !test.hosts.iter().any(|h| h == "ios") {
        return Err((
            test.span,
            format!("requires a host from {}", test.hosts.join(", ")),
        ));
    }
    let mut opening = (test.span, "/");
    let mut live = false;
    let mut steps = Vec::new();
    for step in &test.steps {
        let action = action(step).map_err(|why| (step.span(), why))?;
        if let Action::Open(location, _) = action {
            opening = (step.span(), location);
            continue;
        }
        live |= matches!(action, Action::Input(Record::Drag { .. }, _));
        steps.push((step.span(), action));
    }
    steps.insert(0, (opening.0, Action::Open(opening.1, live)));
    Ok(steps)
}

impl Action<'_> {
    fn execute(
        self,
        host: &mut dyn Host,
        journal: &mut Option<TestJournal>,
        inputs: &mut Vec<String>,
    ) -> Result<(), Problem> {
        if matches!(self, Self::Open(_, false)) {
            *journal = Some(TestJournal::new("ios", &json!(host.about().design)));
        }
        let expected = match self {
            Self::Text(id, value) => Some((id, value)),
            _ => None,
        };
        let opening = matches!(self, Self::Open(..));
        let mut send = |record| {
            let answer = match journal {
                Some(log) => log.send(host, record),
                None => host.send(record),
            };
            let value = answer.result.map_err(|e| {
                if e.id == ids::SESSION_NO_TARGET.name
                    || !opening && e.id == ids::SESSION_REFUSED.name
                {
                    if let Some((id, value)) = expected {
                        Failed(format!(
                            "expected text {id:?} to be {value:?}, {}",
                            e.message
                        ))
                    } else {
                        Failed(e.message)
                    }
                } else {
                    Incomplete(e.message)
                }
            })?;
            if answer.at.applied != answer.at.presented {
                return Err(Incomplete(
                    "UIKit has not presented the current revision.".into(),
                ));
            }
            Ok(value)
        };
        match self {
            Self::Open(url, live) => {
                let record = if live {
                    Record::OpenLive(url.into())
                } else {
                    Record::Open(url.into())
                };
                match send(record)? {
                    Hosted::Opened(Ok(_)) => inputs.push(format!("open {url}")),
                    Hosted::Opened(Err(e)) => {
                        return Err(Failed(format!("open {url}: {}. {}", e.detail, e.fix)))
                    }
                    _ => return Err(Incomplete("No iOS open receipt.".into())),
                }
            }
            Self::Input(record, name) => {
                let drag = matches!(record, Record::Drag { .. });
                match send(record)? {
                    Hosted::Input {
                        verdict: Verdict::Accepted,
                        through: Through::Platform,
                    } if !drag => inputs.push(name),
                    Hosted::Scrolled {
                        through: Through::Platform,
                        ..
                    } if drag => inputs.push(name),
                    Hosted::Input {
                        through: Through::Engine(why),
                        ..
                    } => return Err(Failed(format!("{name}: {why}"))),
                    Hosted::Input { verdict, .. } if !drag => {
                        return Err(Failed(format!("{name}: {verdict:?}")))
                    }
                    _ => return Err(Incomplete(format!("No UIKit receipt for {name}."))),
                }
            }
            Self::Text(id, expected) => {
                let Hosted::Texts(parts) = send(Record::Texts(id.into()))? else {
                    return Err(Incomplete(format!("No UIKit text for {id:?}.")));
                };
                if parts.is_empty() {
                    return Err(Failed(format!("expected text {id:?} to be {expected:?}, but UIKit showed no text for that ID")));
                }
                if let Some(why) = expect::text(id, expected, Some(&parts.concat()), String::new) {
                    return Err(Failed(why));
                }
            }
        }
        Ok(())
    }
}

pub(super) fn run(
    launch: &LaunchIos,
    app: &Path,
    cases: &[Case<'_>],
    findings: &mut Vec<Diagnostic>,
) -> Vec<(TestResult, Vec<String>)> {
    let mut rows: Vec<_> = cases
        .iter()
        .map(|_| (TestResult::default(), Vec::new()))
        .collect();
    let mut session = None;
    let mut last = 0;
    for (index, case) in cases.iter().enumerate() {
        let test = case.test;
        let (result, inputs) = &mut rows[index];
        let steps = match admit(test) {
            Ok(steps) => steps,
            Err(reason) => {
                result.unknown = Some(reason);
                continue;
            }
        };
        let restart = session.is_some();
        let started = session.get_or_insert_with(|| case.publish(app, "ios", findings, launch));
        let setup = |why: &str| (test.span, format!("iOS launch: {why}"));
        let (host, _) = match started {
            Ok(pair) => pair,
            Err(why) => {
                result.unknown = Some(setup(why));
                continue;
            }
        };
        last = index;
        if host.about().platform.as_deref() != Some("ios") || host.about().host != "ios" {
            result.unknown = Some(setup("The session did not start an iOS host."));
            continue;
        }
        if restart {
            if let Err(why) = host.reset_case() {
                result.unknown = Some(setup(&why));
                continue;
            }
        }
        let mut journal = None;
        for (span, action) in steps {
            let check = matches!(action, Action::Text(..));
            if let Err(error) = action.execute(&mut **host, &mut journal, inputs) {
                error.record(span, result);
                if !check || result.unknown.is_some() {
                    break;
                }
            }
        }
        if result.unknown.is_none() {
            result.checkpoint = journal.map(|log| log.checkpoint());
        }
    }
    if let Some(Ok((mut host, dir))) = session {
        let result = &mut rows[last].0;
        let close = host.send(Record::Close);
        drop(host);
        let mut problems = Vec::new();
        match close.result {
            Ok(Hosted::Closed) => {}
            Err(e) => problems.push(e.message),
            _ => problems.push("No iOS close receipt.".into()),
        }
        if let Err(e) = dir.close() {
            problems.push(e.to_string());
        }
        if !problems.is_empty() {
            let (_, why) = result
                .unknown
                .get_or_insert((cases[last].test.span, String::new()));
            *why = format!("{why} iOS cleanup: {}", problems.join(". "))
                .trim()
                .into();
            if result.failures.is_empty() {
                result.checkpoint = None;
            }
        }
    }
    rows
}

#[cfg(test)]
mod tests {
    use super::*;
    use exact_session_host::{About, Answer, Revisions, ScrollPosition};

    struct Phone(About, &'static str);

    impl IosTestHost for Phone {
        fn reset_case(&mut self) -> Result<(), String> {
            match self.1 {
                "reset" => {
                    self.1 = "reinstall";
                    Err("reinstall failed".into())
                }
                "reinstall" => {
                    self.1 = "static";
                    Ok(())
                }
                "other host" => panic!("a non-iOS session must never be reset"),
                _ => panic!("one case"),
            }
        }
    }

    impl Host for Phone {
        fn about(&self) -> &About {
            &self.0
        }

        fn send(&mut self, record: Record) -> Answer {
            let mut at = Revisions::default();
            let value = match record {
                Record::OpenLive(url) if self.1 != "static" => Hosted::Opened(Ok(url)),
                Record::Open(url)
                    if matches!(self.1, "static" | "blank" | "missing" | "reset" | "cleanup") =>
                {
                    Hosted::Opened(Ok(url))
                }
                Record::Texts(_) if self.1 == "missing" => Hosted::Texts(vec![]),
                Record::Texts(_) if self.1 == "blank" => Hosted::Texts(vec![String::new()]),
                Record::Texts(id) if id == "title" => {
                    if self.1 == "stale" {
                        at.applied = 1;
                    }
                    Hosted::Texts(vec!["Ti".into(), "tle".into()])
                }
                Record::Type { test_id, text } => {
                    assert_eq!((test_id.as_str(), text.as_str()), ("field", "private"));
                    Hosted::Input {
                        verdict: if self.1 == "drop" {
                            Verdict::Dropped
                        } else {
                            Verdict::Accepted
                        },
                        through: if self.1 == "engine" {
                            Through::Engine("fallback".into())
                        } else {
                            Through::Platform
                        },
                    }
                }
                Record::Drag {
                    test_id,
                    by,
                    horizontal: Some(false),
                    duration_ms: 120,
                } => {
                    assert_eq!((test_id.as_str(), by), ("list", 42.));
                    Hosted::Scrolled {
                        position: ScrollPosition {
                            offset: 1.,
                            maximum: 20.,
                        },
                        through: Through::Platform,
                    }
                }
                Record::Close if matches!(self.1, "leak" | "cleanup") => Hosted::Relaunched,
                Record::Close => Hosted::Closed,
                _ => panic!("unexpected {record:?}"),
            };
            Answer {
                at,
                result: Ok(value),
            }
        }
    }

    fn suite_rows(
        fault: &'static str,
        source: &str,
        count: usize,
    ) -> Vec<(TestResult, Vec<String>)> {
        let launch = |_: &Path, _: &Path| -> Result<Box<dyn IosTestHost>, web_test::Unpublished> {
            if fault == "absent" {
                return Err("No simulator".into());
            }
            let about = About {
                platform: Some("ios".into()),
                host: if fault == "other host" { "web" } else { "ios" }.into(),
                design: "test".into(),
                refuses: vec![],
            };
            Ok(Box::new(Phone(about, fault)))
        };
        let test = contract_syntax::parse(source).unwrap().tests.remove(0);
        let case = Case {
            test: &test,
            source,
            root: Path::new("."),
        };
        run(&launch, case.root, &vec![case; count], &mut vec![])
    }

    #[test]
    fn only_a_presented_ios_answer_and_a_finished_pan_count() {
        let source = r#"test "locale" on ios
  expect text "title" == "Title"
  type "field" "private"
  tap "list" drag 0 -42 over 120
"#;
        for fault in [
            "",
            "wrong",
            "stale",
            "engine",
            "drop",
            "leak",
            "absent",
            "other host",
            "static",
            "blank",
            "missing",
        ] {
            let title = source.split_once("  type").unwrap().0;
            let suite = match fault {
                "wrong" => source.replace("Title", "Other"),
                "static" => title.into(),
                "blank" | "missing" => title.replace("Title", ""),
                _ => source.into(),
            };
            let (result, inputs) = suite_rows(fault, &suite, 1).pop().unwrap();
            let complete = matches!(
                fault,
                "" | "wrong" | "static" | "blank" | "missing" | "engine" | "drop"
            );
            assert_eq!(
                result.unknown.is_none(),
                complete,
                "{fault}: {:?}",
                result.unknown
            );
            assert_eq!(
                result.failures.len(),
                usize::from(matches!(fault, "wrong" | "missing" | "engine" | "drop"))
            );
            let replayable = matches!(fault, "static" | "blank" | "missing");
            assert_eq!(result.checkpoint.is_some(), replayable, "{fault}");
            if replayable || matches!(fault, "engine" | "drop") {
                assert_eq!(inputs, ["open /"]);
            } else if complete {
                assert_eq!(inputs, ["open /", "type field", "drag list 0 -42 over 120"]);
            }
        }
    }

    #[test]
    fn each_case_requires_an_ios_installation_even_after_a_failed_reset() {
        let source = r#"test "title" on ios
  expect text "title" == "Title"
"#;
        for fault in ["reset", "other host"] {
            let rows = suite_rows(fault, source, 3);
            for (i, (result, inputs)) in rows.iter().enumerate() {
                let blocked = fault == "other host" || i == 1;
                assert_eq!(inputs.is_empty(), blocked);
                assert_eq!(result.unknown.is_some(), blocked);
                assert_eq!(result.checkpoint.is_some(), !blocked);
            }
        }
    }

    #[test]
    fn cleanup_preserves_the_failed_assertion_and_its_checkpoint() {
        let source = r#"test "wrong" on ios
  expect text "title" == "Other"
"#;
        let (result, _) = suite_rows("cleanup", source, 1).pop().unwrap();
        assert_eq!(result.failures.len(), 1);
        assert!(result.unknown.unwrap().1.contains("cleanup"));
        assert!(result.checkpoint.is_some());
    }
}
