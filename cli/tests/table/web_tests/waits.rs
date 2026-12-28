//! A step of `exact test web` ends while a function in `app.ts` waits for the test.
use super::{run, wrong_lines};
use exact_diag::Severity;

const MANIFEST: &[u8] = br#"{"app":{"id":"example.test","name":"Test"},"modules":["app-sources"]}"#;

/// The errors of `exact test web`, each with its id, line and message.
fn errors(app: &str, module: &str, suite: &str) -> Vec<(String, usize, String)> {
    let files: super::super::Files = &[
        ("app.json", MANIFEST),
        ("app.contract", app.as_bytes()),
        ("app.ts", module.as_bytes()),
        ("app.test.contract", suite.as_bytes()),
    ];
    let (out, _) = run("exact test web", files);
    (out.findings.into_iter())
        .filter(|f| f.severity == Severity::Error)
        .map(|f| (f.id, f.range.map_or(0, |range| range.line), f.message))
        .collect()
}

fn only_the_wrong_lines_fail(app: &str, module: &str, suite: &str) {
    let errors = errors(app, module, suite);
    let found: Vec<_> = errors.iter().map(|(id, line, _)| (&**id, *line)).collect();
    assert_eq!(found, wrong_lines(suite), "{errors:#?}");
}

const READER: &str = r#"type Said = { words: string }
component App:
  state beats = 0
  state way = "WAY"
  resource said = readSaid(way) as shape Said
  task beat when way == "beside":
    every(100, tick)
  action tick:
    beats = beats + 1
  view:
    column:
      text (failed(said) ? "lost" : pending(said) ? "asking" : said.words) testId="said"
      text `${beats}` testId="beats"
      button "More" press=tick testId="more"
"#;

#[test]
#[ignore = "launches a browser"]
fn a_function_waits_for_a_timer_until_the_clock_moves() {
    let module = r#"
export const grants = 'net.fetch https://api.test';
type Said = { words: string };
const pause = (ms: number) => new Promise(done => setTimeout(done, ms));
const ask = async (): Promise<string> => {
  const reply = await fetch('https://api.test/said');
  // The text arrives after the headers.
  return JSON.parse(await reply.text()).words;
};
export const readSaid = async (way: string): Promise<Said> => {
  if (way === 'once' || way === 'beside') await pause(500);
  if (way === 'poll') {
    let polls = 0;
    await new Promise<void>(done => {
      const id = setInterval(() => { if (++polls === 3) { clearInterval(id); done(); } }, 100);
    });
    return { words: polls + ' polls' };
  }
  if (way === 'retry') {
    for (let tries = 1; ; tries++) {
      try { return { words: await ask() + ' after ' + tries }; }
      catch { await pause(1000 * tries); }
    }
  }
  if (way === 'work') {
    void pause(9000);
    await crypto.subtle.digest('SHA-512', new Uint8Array(3e8));
    for (let frame = 0; frame < 30; frame++) await new Promise(requestAnimationFrame);
  }
  return { words: 'late' };
};
"#;
    let once = r#"test "at its time":
  clock data
  expect text "said" == "asking"
  tap "more"
  expect text "beats" == "1"
  clock +499
  expect text "said" == "asking"
  clock +1
  expect text "said" == "late"
  expect text "said" == "x" // wrong
test "in one step":
  clock data
  clock +500
  clock data
  expect text "said" == "late"
  expect no failures
"#;
    let poll = r#"test "an interval":
  clock +299
  expect text "said" == "asking"
  clock +1
  expect text "said" == "3 polls"
"#;
    let retry = r#"test "a second and a third try":
  fail fetch "https://api.test/said"
  expect text "said" == "asking"
  expect fetch "https://api.test/said" times == 1
  clock +1000
  expect fetch "https://api.test/said" times == 2
  expect text "said" == "asking"
  answer fetch "https://api.test/said" with 200 {"words":"hello"}
  clock +2000
  expect text "said" == "hello after 3"
  expect text "said" == "x" // wrong
"#;
    let beside = r#"test "beside a task of the app":
  clock +400
  expect text "beats" == "4"
  expect text "said" == "asking"
  clock +100
  expect text "beats" == "5"
  expect text "said" == "late"
"#;
    let work = r#"test "work that needs no clock":
  expect text "said" == "late"
"#;
    for (way, suite) in [
        ("once", once),
        ("poll", poll),
        ("retry", retry),
        ("beside", beside),
        ("work", work),
    ] {
        only_the_wrong_lines_fail(&READER.replace("WAY", way), module, suite);
    }
}

#[test]
#[ignore = "launches a browser"]
fn a_function_that_hangs_says_what_it_waits_for() {
    let module = r#"
export const grants = 'net.fetch https://api.test';
type Said = { words: string };
export const readSaid = async (way: string): Promise<Said> => {
  if (way === 'busy') {
    setTimeout(() => {}, 700);
    for (;;) await new Promise(done => setTimeout(done, 0));
  }
  await new Promise(() => {});
  return { words: 'never' };
};
"#;
    let early = r#"
export const grants = 'net.fetch https://api.test';
const early = fetch('https://api.test/early');
export const readSaid = async (way: string): Promise<{ words: string }> => ({ words: await (await early).text() });
"#;
    let ticking = READER.replace("way == \"beside\"", "true");
    let suite = "test \"hangs\":\n  expect text \"beats\" == \"0\"\n";
    let nothing = "It waits for nothing that the test can see: no request without a reply, and no timer from `setTimeout` or `setInterval`.";
    let cases = [
        (READER, "nothing", module, nothing),
        (&ticking, "nothing", module, nothing),
        (
            &ticking,
            "early",
            early,
            "These requests have no reply: GET https://api.test/early",
        ),
        (
            READER,
            "busy",
            module,
            "The page stayed busy. Its next timer is at +700 ms.",
        ),
    ];
    // Each case waits ten seconds.
    std::thread::scope(|scope| {
        for (app, way, module, reason) in cases {
            scope.spawn(move || {
                let errors = errors(&app.replace("WAY", way), module, suite);
                let [(id, _, message)] = &errors[..] else {
                    panic!("{way}: {errors:#?}");
                };
                assert_eq!(id, "verify.incomplete");
                let expected = format!("`readSaid` did not finish in 10 seconds. {reason}");
                assert!(message.contains(&expected), "{message}");
            });
        }
    });
}

/// The runner watches the browser's promises. The page still hears of an error that it did not catch.
#[test]
#[ignore = "launches a browser"]
fn an_error_that_the_app_does_not_catch_reaches_the_page() {
    let module = r#"
export const grants = 'net.fetch https://api.test';
export const readSaid = async (): Promise<{ words: string }> => {
  const uncaught = (work: () => Promise<unknown>) => new Promise<string>(done => {
    addEventListener('unhandledrejection', event => done(event.reason.name), { once: true });
    void work();
  });
  const request = await uncaught(() => fetch('https://api.test/said'));
  return { words: request + ', ' + await uncaught(() => new Response('Tea').json()) };
};
"#;
    let suite = r#"test "a request that fails and a body that is not JSON":
  fail fetch "https://api.test/said"
  expect text "said" == "TypeError, SyntaxError"
"#;
    only_the_wrong_lines_fail(
        &READER.replace("readSaid(way)", "readSaid()"),
        module,
        suite,
    );
}
