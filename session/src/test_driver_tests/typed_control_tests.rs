use super::*;

fn check(app: &str, test: &str, passed: usize) {
    let outcome = run_fixture(app, test);
    assert!(outcome.findings.is_empty(), "{:#?}", outcome.findings);
    assert_eq!(outcome.text, format!("{passed} tests, 0 failed"));
}

#[test]
fn hostless_type_sets_a_checkbox_and_switch() {
    check(
        r#"component App:
  state agreed = false
  state share = true
  state log = ""
  action trackInput(next: bool, event: InputEvent):
    agreed = next
    log = log + `I:${event.value}:${event.checked} `
  action trackChange(next: bool, event: InputEvent):
    log = log + `C:${event.value}:${event.checked} `
  view:
    column:
      input type="checkbox" value="yes" checked=agreed input=trackInput change=trackChange aria-label="Agree" testId="agree"
      input type="checkbox" switch bind=share aria-label="Share" testId="share"
      input type="checkbox" checked=agreed disabled=true input=trackInput aria-label="Locked" testId="locked"
"#,
        r#"test "reports the state, value and order":
  type "agree" "true"
  expect state agreed == true
  type "agree" "true"
  type "agree" "off"
  type "agree" "false"
  expect state agreed == false
  expect state log == "I:yes:true C:yes:true I:yes:false C:yes:false "

test "sets a bound switch":
  type "share" "false"
  expect state share == false
  type "share" " On "
  expect state share == true
  type "share" "0"
  expect state share == false
  type "share" "1"
  expect state share == true

test "refuses other text and a disabled control":
  type "agree" "maybe" expect refusal
  type "agree" "" expect refusal
  type "locked" "true" expect refusal
  expect state agreed == false
  expect state log == ""
"#,
        3,
    );
}

#[test]
fn hostless_radio_reports_its_own_value_as_it_becomes_checked() {
    check(
        r#"component App:
  state color = "red"
  state size = ""
  state log = ""
  action choose(value: string):
    color = value
    log = log + `I:${value} `
  action chosen(value: string, event: InputEvent):
    log = log + `C:${event.value}:${event.checked} `
  action pickSize(value: string):
    size = value
  view:
    column:
      for c in ["red", "green"] key=c:
        input type="radio" name="color" value=c checked=(color == c) input=choose change=chosen aria-label=c testId=c
      input type="radio" name="color" value="blue" checked=(color == "blue") disabled=true change=choose aria-label="Blue" testId="blue"
      input type="radio" name="size" checked=(size == "on") change=pickSize aria-label="Large" testId="large"
"#,
        r#"test "selects by text":
  type "green" "green"
  expect state color == "green"
  type "green" "green"
  expect state log == "I:green C:green:true "
  type "large" "on"
  expect state size == "on"

test "selects by tap once":
  tap "green"
  expect state color == "green"
  tap "green"
  expect state log == "I:green C:green:true "
  tap "Large"
  expect state size == "on"

test "refuses another value and a disabled radio":
  type "green" "red" expect refusal
  type "large" "large" expect refusal
  type "blue" "blue" expect refusal
  tap "blue" expect refusal
  expect state color == "red"
  expect state log == ""
"#,
        3,
    );
}

#[test]
fn hostless_range_clamps_and_snaps_before_input_and_change() {
    check(
        r#"component App:
  state volume = 20
  state level = 0
  state top = 10
  state log = ""
  action drag(next: number, event: InputEvent):
    volume = next
    log = log + `I:${event.value} `
  action commit(next: number):
    log = log + `C:${next} `
  action setLevel(next: number):
    level = next
  view:
    column:
      input type="range" value=volume min=0 max=100 step=5 input=drag change=commit aria-label="Volume" testId="volume"
      input type="range" value=level min=5 max=50 step=0.1 change=setLevel aria-label="Width" testId="width"
      input type="range" value=level change=setLevel aria-label="Default" testId="default"
      input type="range" value=level min=1 max=10 step=4 change=setLevel aria-label="Offset" testId="offset"
      input type="range" value=level min=0 max=1 step="any" change=setLevel aria-label="Any" testId="any"
      input type="range" value=volume min=-10 max=10 step="any" input=drag aria-label="Balance" testId="balance"
      input type="range" value="" input=drag aria-label="Empty" testId="empty"
      input type="range" min=10 max=0 change=setLevel aria-label="Reversed" testId="reversed"
      input type="range" value=level min=0 max=top change=setLevel aria-label="Bound" testId="bound"
      input type="range" value=level disabled=true change=setLevel aria-label="Locked" testId="locked"
"#,
        r#"test "reports the settled value in order":
  type "volume" "20"
  type "volume" "42"
  expect state volume == 40
  type "volume" "41"
  type "volume" "900"
  expect state volume == 100
  type "volume" "-3"
  expect state volume == 0
  expect state log == "I:40 C:40 I:100 C:100 I:0 C:0 "

test "an empty value shows the midpoint and zero has no sign":
  type "empty" "50"
  expect state log == ""
  type "balance" "-0"
  expect state log == "I:0 "

test "uses each range's bounds and step":
  type "default" "61.6"
  expect state level == 62
  type "offset" "3"
  expect state level == 5
  type "width" "5.049999"
  expect state level == 5
  type "width" "5.05"
  expect state level == 5.1
  type "offset" "10"
  expect state level == 9
  type "any" "0.375"
  expect state level == 0.375
  type "any" "7"
  expect state level == 1
  type "reversed" "4"
  expect state level == 10
  type "bound" "50"
  expect state level == 10

test "refuses text that is not a finite number and a disabled range":
  type "volume" "loud" expect refusal
  type "volume" "" expect refusal
  type "volume" "NaN" expect refusal
  type "volume" "inf" expect refusal
  type "locked" "5" expect refusal
  expect state volume == 20
  expect state level == 0
  expect state log == ""
"#,
        4,
    );
}

#[test]
fn hostless_select_accepts_only_an_enabled_option() {
    check(
        r#"component App:
  state city = "sf"
  state log = ""
  action choose(next: string):
    city = next
    log = log + `I:${next} `
  action chosen(next: string, event: InputEvent):
    log = log + `C:${event.value} `
  view:
    column:
      select value=city input=choose change=chosen aria-label="City" testId="city":
        option "Choose" value=""
        option "San Francisco" value="sf"
        option "New York" value="ny"
        option "Closed" value="closed" disabled=true
        option "Inert" value="inert" inert=true
        option "  New \n Delhi "
        option "A\u{a0}B"
        optgroup label="Away" disabled=true:
          option "Paris" value="paris"
      select value=city disabled=true change=choose aria-label="Locked" testId="locked":
        option "sf"
        option "ny"
      select input=choose change=chosen aria-label="Unbound" testId="unbound":
        option "ny"
"#,
        r#"test "reports the option's value in order":
  type "city" "sf"
  type "city" "ny"
  expect state city == "ny"
  type "city" ""
  expect state city == ""
  type "city" "New Delhi"
  expect state city == "New Delhi"
  expect state log == "I:ny C:ny I: C: I:New Delhi C:New Delhi "
  type "city" "A\u{a0}B"
  expect state city == "A\u{a0}B"

test "an unbound select reports each edit":
  type "unbound" "ny"
  type "unbound" "ny"
  expect state log == "I:ny C:ny I:ny C:ny "

test "refuses a value no enabled option has":
  type "city" "zz" expect refusal
  type "city" "New York" expect refusal
  type "city" "New  Delhi" expect refusal
  type "city" "A B" expect refusal
  type "city" "closed" expect refusal
  type "city" "inert" expect refusal
  type "city" "paris" expect refusal
  type "locked" "ny" expect refusal
  expect state city == "sf"
  expect state log == ""
"#,
        3,
    );
}

#[test]
fn hostless_change_requires_the_same_available_control_and_option_after_input() {
    check(
        r#"component App:
  state open = true
  state level = 0
  state city = "sf"
  state changes = 0
  action drag(next: number):
    level = next
    open = false
  action choose(next: string):
    city = next
    open = false
  action count(next: string):
    changes = changes + 1
  action countNumber(next: number):
    changes = changes + 1
  view:
    column:
      input type="range" value=level disabled=(!open) input=drag change=countNumber aria-label="Level" testId="level"
      select value=city input=choose change=count aria-label="City" testId="city":
        option "sf"
        option "ny" disabled=(!open)
        option "Alternate" value="ny" disabled=open
      column display=(open ? "flex" : "none"):
        input type="range" value=level input=drag change=countNumber aria-label="Volume" testId="volume"
        input type="radio" name="city" value="ny" change=count input=choose aria-label="New York" testId="ny"
"#,
        r#"test "a range that input disables":
  type "level" "7"
  expect state level == 7
  expect state changes == 0

test "a newly enabled option with the same value cannot take over":
  type "city" "ny"
  expect state city == "ny"
  expect state changes == 0

test "input hides the range before change":
  type "volume" "8"
  expect state level == 8
  expect state changes == 0
  type "ny" "ny" expect refusal
  expect state city == "sf"

test "a tap hides the radio before change":
  tap "ny"
  expect state city == "ny"
  expect state changes == 0
"#,
        4,
    );
}

#[test]
fn hostless_refused_text_names_what_the_control_takes() {
    let dir = Dir::fresh().unwrap();
    std::fs::write(
        dir.0.join("app.contract"),
        r#"component App:
  state on = false
  state text = ""
  state level = 0
  action setOn(next: bool):
    on = next
  action setText(next: string):
    text = next
  action setLevel(next: number):
    level = next
  view:
    column:
      input type="checkbox" checked=on change=setOn aria-label="On" testId="check"
      input type="radio" name="size" value="s" checked=(text == "s") change=setText aria-label="Small" testId="radio"
      input type="range" value=level change=setLevel aria-label="Level" testId="range"
      select value=text change=setText aria-label="Size" testId="select":
        option "s"
"#,
    )
    .unwrap();
    let steps = [
        ("check", "a checkbox or switch takes `true` or `false`"),
        (
            "radio",
            "a radio takes its own `value`, or `on` without one",
        ),
        ("range", "a range takes a finite number"),
        (
            "select",
            "a `select` takes the value of an enabled `option`",
        ),
    ];
    let test: String = steps
        .iter()
        .map(|(id, _)| format!("test \"{id}\":\n  type \"{id}\" \"zz\"\n"))
        .collect();
    std::fs::write(dir.0.join("app.test.contract"), test).unwrap();
    let outcome = exact_test(&dir.0, "app.test.contract");
    assert_eq!(outcome.findings.len(), 4, "{:#?}", outcome.findings);
    for ((id, takes), finding) in steps.iter().zip(&outcome.findings) {
        assert!(
            finding.message.starts_with(id) && finding.message.contains(takes),
            "{finding:?}"
        );
    }
}

const RECORDED: &str = r#"component App:
  state level = 5
  state city = "sf"
  action preview(value: number):
    level = value
  action save(value: number):
    level = value > 50 ? 50 : value
  action choose(value: string):
    city = value
  action chosen(value: string):
    city = value + "!"
  action send(value: number):
    send stored = store(`${value}`)
  mutation stored as shape string
  view:
    column:
      input type="range" input=preview change=send aria-label="Sent" testId="sent"
      input type="range" value=level input=preview change=save aria-label="Volume" testId="volume"
      select value=city input=choose change=chosen aria-label="City" testId="city":
        option "sf"
        option "ny"
      input type="date" min="2026-01-01" input=choose change=chosen aria-label="Day" testId="day"
      input type="time" min="09:00" input=choose change=chosen aria-label="Hour" testId="hour"
"#;

/// Run `steps` on `RECORDED`, then read the session.
fn recorded(steps: &str, read: impl FnMut(&mut dyn FnMut(Op) -> Answer)) {
    let dir = Dir::fresh().unwrap();
    std::fs::write(dir.0.join("app.contract"), RECORDED).unwrap();
    let store = "export function store(value: string): string { return value }";
    std::fs::write(dir.0.join("app.ts"), store).unwrap();
    let mode = CompileMode::Authored;
    let tests = parse(&dir.0, &format!("test \"edits\":\n{steps}"), mode).unwrap();
    let mut read = read;
    let carrier = crate::built_carrier();
    run(&dir.0, carrier, &tests[0], mode, |client, result| {
        assert!(result.failures.is_empty(), "{result:?}");
        read(&mut |op| call(client, op).unwrap());
        Ok(())
    })
    .unwrap();
}

fn last_turn(ask: &mut dyn FnMut(Op) -> Answer) -> String {
    let Answer::Record(turns) = ask(Op::Record(Range::Last)) else {
        panic!("missing turn")
    };
    turns[0].to_string()
}

#[test]
fn a_typed_control_records_both_actions_in_order() {
    for (step, handler) in [
        (
            r#"type "volume" "70""#,
            "  handler preview at app.contract:4:3 then save at app.contract:6:3\n",
        ),
        (
            r#"type "city" "ny""#,
            "  handler choose at app.contract:8:3 then chosen at app.contract:10:3\n",
        ),
        (
            r#"type "day" "2026-12-07""#,
            "  handler choose at app.contract:8:3 then chosen at app.contract:10:3\n",
        ),
        (
            r#"type "hour" "09:30""#,
            "  handler choose at app.contract:8:3 then chosen at app.contract:10:3\n",
        ),
    ] {
        recorded(&format!("  {step}\n"), |ask| {
            let turn = last_turn(ask);
            assert!(turn.contains(handler), "{turn}");
        });
    }
}

#[test]
fn why_lists_each_turn_of_a_typed_control_once() {
    let steps = "  type \"volume\" \"20\"\n  type \"volume\" \"70\"\n";
    recorded(steps, |ask| {
        let Answer::Why(Ok(why)) = ask(Op::Why("level".into())) else {
            panic!("missing answer")
        };
        let why = why.to_string();
        let cited = |word: &str, text: &str| {
            let lines = why.lines().filter(|line| line.trim().starts_with(word));
            let lines: Vec<_> = lines.collect();
            assert_eq!(lines.len(), 1, "{why}");
            assert!(lines[0].ends_with(text), "{why}");
        };
        cited("written by", "input type volume \"70\"");
        cited("earlier", "input type volume \"20\"");
        assert!(why.contains("  20 -> 50 at app.contract:7:5\n"), "{why}");
    });
}

#[test]
fn why_names_both_actions_of_the_edit_that_issued_a_request() {
    recorded("  type \"sent\" \"70\"\n", |ask| {
        let Answer::Why(Ok(why)) = ask(Op::Why("1".into())) else {
            panic!("missing answer")
        };
        let why = why.to_string();
        let handler = "  handler preview at app.contract:4:3 then send at app.contract:12:3;";
        assert!(why.contains(handler), "{why}");
    });
}

#[test]
fn a_typed_control_records_that_a_refused_value_ran_no_action() {
    for (id, reason) in [
        ("volume", "a range takes a finite number"),
        ("city", "a `select` takes the value of an enabled `option`"),
        (
            "day",
            "a date takes `YYYY-MM-DD` within its `min` and `max`, or nothing",
        ),
        (
            "hour",
            "a time takes `HH:MM` within its `min` and `max`, or nothing",
        ),
    ] {
        recorded(&format!("  type \"{id}\" \"zz\" expect refusal\n"), |ask| {
            let turn = last_turn(ask);
            assert!(turn.contains("  handler absent\n"), "{turn}");
            let refused = format!("  edit refused: {reason}; no action ran\n");
            assert!(turn.contains(&refused), "{turn}");
        });
    }
}

#[test]
fn hostless_type_adds_and_removes_an_option_of_a_multiple_select() {
    check(
        r#"component App:
  state deck = true
  state verbs = false
  state got = ""
  action choose(ids: string[]):
    got = `${got}[${ids.join(",")}]`
    verbs = ids.includes("verbs")
  view:
    select multiple change=choose aria-label="Filters" testId="filters":
      option "Study" value="deck" selected=deck
      option "Study" value="verbs" selected=verbs
      option "Old  words" selected=false
      option "Closed" value="closed" disabled=true selected=false
      optgroup label="More":
        option "Nouns" value="nouns" selected=false
"#,
        r#"test "reports every chosen value in the options' order":
  type "filters" "verbs"
  expect state got == "[deck,verbs]"
  type "filters" "deck"
  expect state got == "[deck,verbs][verbs]"
  type "filters" "Old words"
  expect state got == "[deck,verbs][verbs][deck,verbs,Old words]"
  type "filters" "verbs"
  expect state verbs == false
  type "filters" "nouns"
  expect state got == "[deck,verbs][verbs][deck,verbs,Old words][deck][deck,nouns]"
  type "filters" "closed" expect refusal
"#,
        1,
    );
}

#[test]
fn a_date_or_time_that_shows_the_value_already_runs_no_action() {
    check(
        r#"component App:
  state day = "2026-12-06"
  state hour = "09:30"
  state both = "2026-12-06T09:30"
  state empty = ""
  state log = ""
  action first(value: string):
    log = log + "I:" + value + " "
  action second(value: string):
    log = log + "C:" + value + " "
  view:
    column:
      input type="date" value=day input=first change=second aria-label="Day" testId="day"
      input type="time" value=hour input=first change=second aria-label="Hour" testId="hour"
      input type="datetime-local" value=both input=first change=second aria-label="Both" testId="both"
      input type="date" value=empty input=first change=second aria-label="Empty" testId="empty"
      input type="date" input=first change=second aria-label="Unbound" testId="unbound"
"#,
        r#"test "the value shown":
  type "day" "2026-12-06"
  type "hour" "09:30"
  type "both" "2026-12-06T09:30"
  type "empty" ""
  expect state log == ""
test "a new value":
  type "day" "2026-12-07"
  type "hour" "09:31"
  type "both" "2026-12-06T09:31"
  type "empty" "2026-12-06"
  expect state log == "I:2026-12-07 C:2026-12-07 I:09:31 C:09:31 I:2026-12-06T09:31 C:2026-12-06T09:31 I:2026-12-06 C:2026-12-06 "
test "an unbound control reports every edit":
  type "unbound" ""
  type "unbound" "2026-12-06"
  type "unbound" "2026-12-06"
  expect state log == "I: C: I:2026-12-06 C:2026-12-06 I:2026-12-06 C:2026-12-06 "
"#,
        3,
    );
}

/// `exact record` and `expect no failures` read the same turn.
#[test]
fn a_refused_edit_reads_the_same_in_the_record_and_the_failures() {
    let app = r#"component App:
  state level = 5
  action save(value: number):
    level = value
  action choose(value: string):
    level = 6
  view:
    column:
      input type="range" value=level aria-label="Unwired" testId="unwired"
      input type="range" value=level change=save aria-label="Volume" testId="volume"
      input type="date" min="2026-01-01" change=choose aria-label="Day" testId="day"
      input type="date" min="2026-01-01" aria-label="Unwired day" testId="unwired-day"
"#;
    let range = "a range takes a finite number";
    let day = "a date takes `YYYY-MM-DD` within its `min` and `max`, or nothing";
    for (id, text, reason) in [
        ("unwired", "loud", range),
        ("volume", "loud", range),
        ("day", "2025-12-31", day),
        ("unwired-day", "2025-12-31", day),
    ] {
        let dir = Dir::fresh().unwrap();
        std::fs::write(dir.0.join("app.contract"), app).unwrap();
        let test = format!(
            "test \"edit\":\n  type \"{id}\" \"{text}\" expect refusal\n  expect no failures\n"
        );
        let mode = CompileMode::Authored;
        let tests = parse(&dir.0, &test, mode).unwrap();
        run(
            &dir.0,
            crate::built_carrier(),
            &tests[0],
            mode,
            |client, result| {
                let turn = last_turn(&mut |op| call(client, op).unwrap());
                let refused = format!("edit refused: {reason}; no action ran");
                assert!(turn.contains("  handler absent\n"), "{turn}");
                assert!(turn.contains(&format!("  {refused}\n")), "{turn}");
                let [(_, failure)] = result.assertions.as_slice() else {
                    panic!("{result:?}");
                };
                assert!(failure.ends_with(&refused), "{failure}");
                Ok(())
            },
        )
        .unwrap();
    }
}
