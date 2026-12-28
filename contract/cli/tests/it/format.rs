//! `formatTime`, `formatDate` and `formatNumber` (LLP 1054.000.003): a
//! post's date line and its like count, formatted in the view from numbers
//! the view holds, so an optimistic `+1` is a view change.

use crate::exact_runner::Kernel;
use crate::exact_runner::{DataError, DataSource, Runner, Value};
use exact_kernel_style::PropId;

struct NoData;

impl DataSource for NoData {
    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(source.into()))
    }
}

const SRC: &str = r#"component App
  state createdAt = 1790000000000
  state offset = 0
  state likes = 1249
  action like
    likes = likes + 1
  action move(minutes: number)
    offset = minutes
  view
    column
      text `${formatDate(createdAt, offset, "medium")} at ${formatTime(createdAt, offset, "short")}` testId="stamp"
      text `Joined ${formatDate(createdAt, offset, "month-year")}` testId="joined"
      text (likes > 0 ? formatNumber(likes, "compact") : "") testId="likes"
"#;

fn text(r: &Runner<NoData>, id: &str) -> String {
    let k = r.kernel();
    let key = k.find_by_test_id(id)[0];
    let node = k.node_by_key(key).unwrap();
    node.props.str(PropId::Text).unwrap_or("").to_string()
}

#[test]
fn a_date_input_s_day_key_has_a_label() {
    let src = r#"fn label(day: string) -> string = formatDate(day, -420, "medium")
component App:
  state due = "2026-10-16"
  action pick(day: string):
    due = day
  view:
    column:
      input type="date" value=due change=pick aria-label="Due"
      text label(due) testId="due"
      text formatDate(due, 840, "iso") testId="key"
      text formatDate(due, 0, "weekday-narrow") aria-label=formatDate(due, 0, "weekday") testId="narrow"
      text formatDateRange("2026-10-09", due, "medium") testId="range"
"#;
    let plan = contract::compile(src).unwrap();
    let mut r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    assert_eq!(text(&r, "due"), "Oct 16, 2026");
    assert_eq!(text(&r, "key"), "2026-10-16");
    assert_eq!(text(&r, "narrow"), "F");
    assert_eq!(text(&r, "range"), "Oct 9 – 16, 2026");
    r.advance(8. * 86_400_000.).unwrap();
    assert_eq!(text(&r, "narrow"), "F");
    r.act("pick", vec![Value::str("2024-02-29")]).unwrap();
    assert_eq!(text(&r, "due"), "Feb 29, 2024");
    assert_eq!(text(&r, "range"), "Oct 9, 2026 – Feb 29, 2024");
    r.act("pick", vec![Value::str("2026-02-29")]).unwrap();
    assert_eq!(text(&r, "due"), "");
    assert_eq!(text(&r, "narrow"), "");
    assert_eq!(text(&r, "range"), "");
    for call in [
        r#"formatDate(true, 0, "medium")"#,
        r#"formatDate(["2026-10-16"], 0, "medium")"#,
        r#"formatDate(some("2026-10-16"), 0, "medium")"#,
        r#"formatTime("2026-10-16", 0, "short")"#,
        r#"formatDateRange(0, "2026-10-16", "medium")"#,
    ] {
        let err =
            contract::compile(&format!("component A\n  view\n    text {call}\n")).unwrap_err();
        assert_eq!(err.id, "type-argument", "{call}: {err}");
    }
}

#[test]
fn a_post_s_date_and_count_are_formatted_in_the_view() {
    let plan = contract::compile(SRC).unwrap();
    assert_eq!(crate::exact_runner::uses(&plan).to_string(), "format");
    let mut r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    // 1790000000000 is 2026-09-21T14:13:20Z.
    assert_eq!(text(&r, "stamp"), "Sep 21, 2026 at 2:13 PM");
    assert_eq!(text(&r, "joined"), "Joined September 2026");
    assert_eq!(text(&r, "likes"), "1.2K");
    r.act("like", vec![]).unwrap();
    assert_eq!(text(&r, "likes"), "1.2K", "1,250 truncates");
    // UTC+14 is past midnight: the date moves with the time.
    r.act("move", vec![Value::Number(840.0)]).unwrap();
    assert_eq!(text(&r, "stamp"), "Sep 22, 2026 at 4:13 AM");
    // An offset past ±18 h is invalid, and invalid is blank.
    r.act("move", vec![Value::Number(1200.0)]).unwrap();
    assert_eq!(text(&r, "stamp"), " at ");
}

#[test]
fn a_length_of_time_is_shown_in_whole_units() {
    for (call, shown) in [
        (r#"0, "short""#, "0 min"),
        (r#"0, "long", "hours-minutes-seconds""#, "0 seconds"),
        (r#"999, "short""#, "0 min"),
        (r#"-999, "short""#, "0 min"),
        (r#"42000, "short""#, "42 sec"),
        (r#"42000, "long", "minutes""#, "42 seconds"),
        (r#"60000, "long""#, "1 minute"),
        (r#"119999, "short""#, "1 min"),
        (r#"3600000, "short""#, "1 hr"),
        (r#"3660000, "short""#, "1 hr 1 min"),
        (r#"3660000, "long""#, "1 hour, 1 minute"),
        (r#"3660000, "short", "minutes""#, "61 min"),
        (
            r#"3661000, "long", "hours-minutes-seconds""#,
            "1 hour, 1 minute, 1 second",
        ),
        (r#"3601000, "short", "hours-minutes-seconds""#, "1 hr 1 sec"),
        (r#"90000000, "short""#, "25 hr"),
        (r#"90000000, "long""#, "25 hours"),
        (r#"-3660000, "short""#, "-1 hr 1 min"),
        (r#"3600000000, "long""#, "1,000 hours"),
    ] {
        let source =
            format!("component App:\n  view:\n    text formatDuration({call}) testId=\"length\"\n");
        let plan = contract::compile(&source).unwrap();
        let fonts = Kernel::with_monospace();
        let r = Runner::boot(plan, NoData, fonts, Default::default(), "/").unwrap();
        assert_eq!(text(&r, "length"), shown, "{call}");
    }
    for (call, listed) in [
        (r#"1, "clock""#, r#""short"`, `"long""#),
        (
            r#"1, "short", "days""#,
            r#""hours-minutes"`, `"hours-minutes-seconds"`, `"minutes""#,
        ),
    ] {
        let source = format!("component App:\n  view:\n    text formatDuration({call})\n");
        let error = contract::compile(&source).unwrap_err();
        assert_eq!(error.id, "type-format-style", "{call}: {error}");
        assert!(error.message.contains(listed), "{}", error.message);
    }
}

#[test]
fn a_zone_is_a_string_and_an_offset_is_a_number() {
    let app = |ty: &str, zone: &str, call: &str| {
        contract::compile(&format!(
            "type Row = {{\n  zone: {ty},\n}}\ncomponent App:\n  state row = Row(zone={zone})\n  view:\n    text {call}\n"
        ))
    };
    for call in [
        r#"formatDay(0, 0, row.zone, "day")"#,
        r#"formatDate(0, row.zone, "iso")"#,
        r#"formatTime(0, row.zone, "short")"#,
    ] {
        app("string", r#""Asia/Kolkata""#, call).unwrap();
        app("number", "330", call).unwrap();
        let error = app("string?", "none", call).unwrap_err();
        assert_eq!(error.id, "type-argument", "{call}: {error}");
        for part in ["expects `number | string`", "names a time zone"] {
            assert!(error.message.contains(part), "{error}");
        }
        assert!(app("number | string", "330", call).is_err(), "{call}");
    }
    // Only the offset takes a name.
    let error = app("string", r#""UTC""#, r#"formatDay(0, row.zone, 0, "day")"#).unwrap_err();
    assert_eq!(error.id, "type-argument", "{error}");
}

#[test]
fn a_time_from_now_is_shown_in_the_unit_that_fits() {
    // One target against a reference five minutes before, equal and five minutes after.
    let due = 1_700_000_300_000_i64;
    for (now, shown) in [
        (due - 300_000, "in 5 minutes"),
        (due, "now"),
        (due + 300_000, "5 minutes ago"),
    ] {
        assert_eq!(relative(&format!("{due} - {now}")), shown);
    }
    for (call, shown) in [
        ("499", "now"),
        ("-499", "now"),
        ("500", "in 1 second"),
        ("59499", "in 59 seconds"),
        ("59500", "in 1 minute"),
        ("5399999", "in 1 hour"),
        ("5400000", "in 2 hours"),
        ("-86400000", "1 day ago"),
        ("2548799999", "in 29 days"),
        ("2548800000", "in 1 month"),
        ("31556952000", "in 1 year"),
        (r#"5400000, "minutes""#, "in 90 minutes"),
        (r#"29999, "minutes""#, "in 30 seconds"),
        (r#"-10800000, "days""#, "3 hours ago"),
        (r#"0, "days""#, "now"),
        (r#"-106617600000, "days""#, "1,234 days ago"),
        ("1 / 0", ""),
        ("0 / 0", ""),
    ] {
        assert_eq!(relative(call), shown, "{call}");
    }
    let source = "component App:\n  view:\n    text relativeTime(1, \"weeks\")\n";
    let error = contract::compile(source).unwrap_err();
    assert_eq!(error.id, "type-format-style", "{error}");
    assert!(
        error.message.contains(r#""days"`, `"months"`"#),
        "{}",
        error.message
    );
}

fn relative(arguments: &str) -> String {
    let source =
        format!("component App:\n  view:\n    text relativeTime({arguments}) testId=\"due\"\n");
    let plan = contract::compile(&source).unwrap();
    let fonts = Kernel::with_monospace();
    let r = Runner::boot(plan, NoData, fonts, Default::default(), "/").unwrap();
    text(&r, "due").to_owned()
}

/// D9: a style is a string literal the roster lists, written at the call.
#[test]
fn a_style_is_a_listed_literal() {
    let refused = |from: &str, to: &str| {
        let src = SRC.replace(from, to);
        let e = contract::compile(&src).unwrap_err();
        assert_eq!(e.id, "type-format-style", "{to}: {e}");
        e.message
    };
    let m = refused(
        r#"formatDate(createdAt, offset, "medium")"#,
        r#"formatDate(createdAt, offset, "long")"#,
    );
    assert!(
        m.contains(r#"one of `"medium"`, `"month-year"`"#) && m.ends_with(r#"given `"long"`"#),
        "{m}"
    );
    let message = refused(
        r#"formatDate(createdAt, offset, "medium")"#,
        r#"formatDate("2026-12-24", "en-US", "month")"#,
    );
    for fragment in [
        "offset in minutes",
        "app",
        "language",
        "weekday-short",
        "month-short",
    ] {
        assert!(message.contains(fragment), "{message}");
    }
    // A language is refused where a zone goes, and no zone is taken for one.
    for call in [
        r#"formatDate("2026-12-24", ZONE, "month")"#,
        r#"formatTime(createdAt, ZONE, "short")"#,
        r#"formatDay(createdAt, createdAt, ZONE, "day")"#,
    ] {
        let from = r#"formatDate(createdAt, offset, "medium")"#;
        let given = |zone: &str| call.replace("ZONE", &format!("{zone:?}"));
        for tag in [
            "en-US",
            "en",
            "ja",
            "en-us",
            "zh-Hans",
            "zh-Hant-TW",
            "es-419",
            "fil-PH",
        ] {
            let message = refused(from, &given(tag));
            assert!(
                message.contains("The app supplies the language"),
                "{message}"
            );
        }
        for zone in [
            "America/New_York",
            "utc",
            "est",
            "nz",
            "gb-eire",
            "nz-chat",
            "w-su",
        ] {
            contract::compile(&SRC.replace(from, &given(zone))).unwrap();
        }
    }
    refused(r#""compact")"#, r#"(likes > 1 ? "compact" : "compact"))"#);
    refused(r#"offset, "short")"#, r#"offset, `short`)"#);
    // LLP 1116.020 D8: `formatDay`'s mode likewise.
    let e = contract::compile(
        "component A\n  state m = \"day\"\n  view\n    text formatDay(0, 0, 0, m)\n",
    )
    .unwrap_err();
    assert_eq!(e.id, "type-format-style", "{e}");
    assert!(
        e.message
            .contains(r#"one of `"day"`, `"day-time"`, `"list"`, `"section"`"#),
        "{e}"
    );
    // A wrapper can't forward a style: its parameter is an expression.
    let e = contract::compile(
        "fn day(t: number, s: string) -> string = formatDate(t, 0, s)\ncomponent A:\n  view:\n    text day(0, \"medium\")\n",
    )
    .unwrap_err();
    assert_eq!(e.id, "type-format-style", "{e}");
    // A wrapper that writes its own literal is fine.
    contract::compile(
        "fn count(n: number) -> string = formatNumber(n, \"compact\")\ncomponent A:\n  view:\n    text count(3)\n",
    )
    .unwrap();
}

#[test]
fn the_roster_names_are_the_roster_s() {
    // An app's own `fn` shadows a roster entry of its name, so a roster
    // that gains a name never breaks an app that had it first: every call in the program is the
    // app's, the built-in's arity and types no longer apply, and
    // `link-by-use` sees no roster call.
    for (src, shown) in [
        (
            "fn formatDate(t: number) -> string = `day ${t}`\ncomponent A:\n  view:\n    text formatDate(3) testId=\"x\"\n",
            "day 3",
        ),
        (
            "fn indexOf(xs: string[], p: string) -> number = 7\ncomponent A:\n  state s = [\"a\", \"b\"]\n  view:\n    text `${indexOf(s, \"b\")}` testId=\"x\"\n",
            "7",
        ),
        (
            "fn t(key: string) -> string = `[${key}]`\ncomponent A:\n  view:\n    text t(\"hi\") testId=\"x\"\n",
            "[hi]",
        ),
    ] {
        let plan = contract::compile(src).unwrap();
        assert_eq!(crate::exact_runner::uses(&plan).to_string(), "", "{src}");
        let r = Runner::boot(
            plan,
            NoData,
            Kernel::with_monospace(),
            Default::default(),
            "/",
        )
        .unwrap();
        assert_eq!(text(&r, "x"), shown, "{src}");
    }
    let e = contract::compile("component A\n  view\n    text formatClockTime(0)\n").unwrap_err();
    assert_eq!(e.id, "type-unknown-function", "{e}");
    let e = contract::compile("component A\n  view\n    text formatDate(0, 0)\n").unwrap_err();
    assert_eq!(e.id, "type-arity", "{e}");
    assert!(
        e.message.contains(
            r#"formatDate(number | string, number | string, "medium" | "month-year" | "month-day" | "iso" | "weekday" | "weekday-narrow" | "month" | "month-short" | "weekday-short" | "full")"#
        ),
        "{e}"
    );
}

/// LLP 1102 §3.1–§3.4: a birthday field's text read as a number, a total
/// rounded as JavaScript rounds it, a day as `YYYY-MM-DD`, and an age in
/// whole years, through the compiler and the runner. Only `iso` links the
/// `format` capability; the reads are the core's.
#[test]
fn a_field_s_number_an_age_and_an_iso_day() {
    let src = r#"component App
  state field = " 12.5 "
  state born = "2024-02-29"
  derive days = match calendarDiff("2026-03-07", "2026-03-09", "days") { case some(n) => n.toString(), case none => "?" }
  derive amount = match parseNumber(field) { case some(n) => n, case none => 0 }
  derive age = match calendarDiff(born, "2025-02-28", "years") { case some(n) => n.toString(), case none => "?" }
  action type(s: string)
    field = s
  view
    column
      text `${round(amount)} ${ceil(amount)} ${round(-amount)}` testId="amount"
      text age testId="age"
      text days testId="days"
"#;
    let plan = contract::compile(src).unwrap();
    assert_eq!(crate::exact_runner::uses(&plan).to_string(), "");
    let mut r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    assert_eq!(text(&r, "amount"), "13 13 -12");
    assert_eq!(text(&r, "days"), "2");
    assert_eq!(text(&r, "age"), "0", "Feb 29 completes a year on Mar 1");
    r.act("type", vec![Value::str("12px")]).unwrap();
    assert_eq!(text(&r, "amount"), "0 0 0");
    let iso =
        "component App\n  view\n    text formatDate(1790000000000, 0, \"iso\") testId=\"x\"\n";
    let plan = contract::compile(iso).unwrap();
    assert_eq!(crate::exact_runner::uses(&plan).to_string(), "format");
    let r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    assert_eq!(text(&r, "x"), "2026-09-21");
    // A unit is a listed literal, as a style is.
    let e = contract::compile(
        "component A\n  view\n    text (calendarDiff(\"2024-01-01\", \"2025-01-01\", \"weeks\") == none).toString()\n",
    )
    .unwrap_err();
    assert_eq!(e.id, "type-format-style", "{e}");
    assert!(
        e.message
            .contains(r#"one of `"years"`, `"months"`, `"days"`"#),
        "{e}"
    );
    let e = contract::compile(
        r#"component App:
  view:
    text (calendarAdd("2027-01-01", -1, "weeks") ?? "")
"#,
    )
    .unwrap_err();
    assert_eq!(e.id, "type-format-style", "{e}");
    assert!(
        e.message
            .contains(r#"one of `"days"`, `"months"`, `"years"`"#),
        "{e}"
    );
    let e =
        contract::compile("component A\n  view\n    text round(\"2\").toString()\n").unwrap_err();
    assert_eq!(e.id, "type-argument", "{e}");
}

/// LLP 1102 §3.2 (decided (c)): `toFixed` and `formatDecimal` are linked
/// `format` entries; `digits` is a whole-number literal in each one's range,
/// written at the call, as a style is.
#[test]
fn money_is_format_decimal_and_a_measure_is_to_fixed() {
    let src = r#"component App
  state price = 19.995
  state km = 1.005
  view
    column
      text `$${formatDecimal(round(price * 100), 2)}` testId="price"
      text `${km.toFixed(2)} km` testId="km"
"#;
    let plan = contract::compile(src).unwrap();
    assert_eq!(crate::exact_runner::uses(&plan).to_string(), "format");
    let r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    assert_eq!(text(&r, "price"), "$20.00");
    assert_eq!(
        text(&r, "km"),
        "1.00 km",
        "the binary value of 1.005 is below it"
    );
    for (call, given) in [
        ("(1.5).toFixed(101)", "given `101`"),
        ("(1.5).toFixed(2.5)", "given `2.5`"),
        ("(1.5).toFixed(1 + 1)", "given an expression"),
        ("formatDecimal(5, 21)", "given `21`"),
        (r#"formatNumber(1, "decimal", 101)"#, "given `101`"),
        (r#"formatNumber(1, "decimal", 1.5)"#, "given `1.5`"),
    ] {
        let e = contract::compile(&format!("component A\n  view\n    text {call}\n")).unwrap_err();
        assert_eq!(e.id, "type-literal-digits", "{call}: {e}");
        assert!(e.message.contains(given), "{call}: {e}");
    }
    let e = contract::compile("component A\n  view\n    text (1.5).toFixed(-1)\n").unwrap_err();
    assert_eq!(e.id, "type-literal-digits", "{e}");
    // A wrapper can't forward the digits: its parameter is an expression.
    let e = contract::compile(
        "fn money(v: number, d: number) -> string = v.toFixed(d)\ncomponent A:\n  view:\n    text money(1, 2)\n",
    )
    .unwrap_err();
    assert_eq!(e.id, "type-literal-digits", "{e}");
    let e = contract::compile("component A\n  view\n    text \"1.5\".toFixed(2)\n").unwrap_err();
    assert_eq!(e.id, "type-argument", "{e}");
}

/// LLP 1116 D8: a bill's grouped total, its currency and a share as a
/// percent, through the compiler and the runner: Intl's `en-US` forms, the
/// code written with `"currency"` only, and listed.
#[test]
fn a_total_its_currency_and_a_share() {
    let src = r#"component App
  state total = 1481.4666
  state share = 0.256
  action refund
    total = -5
  view
    column
      text formatNumber(total, "decimal") testId="grouped"
      text formatNumber(total, "currency", "USD") testId="usd"
      text formatNumber(total, "currency", "JPY") testId="yen"
      text formatNumber(share, "percent") testId="share"
      text formatNumber(249 / 250, "percent", 1) testId="progress"
      text formatNumber(249 / 250, "percent") testId="whole"
      text formatNumber(total, "decimal", 2) testId="cents"
      text formatNumber(total * 1000, "file") testId="size"
"#;
    let plan = contract::compile(src).unwrap();
    assert_eq!(crate::exact_runner::uses(&plan).to_string(), "format");
    let mut r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    assert_eq!(text(&r, "grouped"), "1,481.467");
    assert_eq!(text(&r, "usd"), "$1,481.47");
    assert_eq!(text(&r, "yen"), "¥1,481");
    assert_eq!(text(&r, "share"), "26%");
    assert_eq!(text(&r, "progress"), "99.6%");
    assert_eq!(text(&r, "whole"), "100%");
    assert_eq!(text(&r, "cents"), "1,481.47");
    assert_eq!(text(&r, "size"), "1.5 MB");
    r.act("refund", vec![]).unwrap();
    assert_eq!(text(&r, "usd"), "-$5.00");
    for (call, says) in [
        (
            r#"formatNumber(total, "currency")"#,
            "names its currency: an ISO 4217 code",
        ),
        (
            r#"formatNumber(total, "decimal", "USD")"#,
            r#"written only with `"currency"`"#,
        ),
        (
            r#"formatNumber(total, "currency", "XYZ")"#,
            r#"given `"XYZ"`"#,
        ),
        (
            r#"formatNumber(total, "bytes")"#,
            r#"`"file"`, written as a string literal; given `"bytes"`"#,
        ),
        (
            r#"formatNumber(total, "file", 1)"#,
            "the unit decides the fraction digits",
        ),
        (
            r#"formatNumber(total, "file", "USD")"#,
            "the unit decides the fraction digits",
        ),
        (r#"formatNumber(total, "money")"#, r#"given `"money"`"#),
        (
            r#"formatNumber(total, "currency", 2)"#,
            r#"fraction digit count only with `"decimal"` or `"percent"`"#,
        ),
        (
            r#"formatNumber(total, "compact", 1)"#,
            r#"fraction digit count only with `"decimal"` or `"percent"`"#,
        ),
    ] {
        let e =
            contract::compile(&src.replace(r#"formatNumber(total, "decimal")"#, call)).unwrap_err();
        assert_eq!(e.id, "type-format-style", "{call}: {e}");
        assert!(e.message.contains(says), "{call}: {e}");
    }
    for (call, given) in [
        (
            r#"formatNumber(total, "percent", 1 + 1)"#,
            "given an expression",
        ),
        (r#"formatNumber(total, "percent", 101)"#, "given `101`"),
        (
            r#"formatNumber(total, "decimal", 1 + 1)"#,
            "given an expression",
        ),
        (r#"formatNumber(total, "decimal", -1)"#, "given `-1`"),
    ] {
        let e =
            contract::compile(&src.replace(r#"formatNumber(total, "decimal")"#, call)).unwrap_err();
        assert_eq!(e.id, "type-literal-digits", "{call}: {e}");
        assert!(
            e.message.contains(given) && !e.message.contains("USD"),
            "{call}: {e}"
        );
    }
    let e = contract::compile("component A\n  view\n    text formatNumber(1)\n").unwrap_err();
    assert_eq!(e.id, "type-arity", "{e}");
    assert!(
        e.message.contains(
            r#"formatNumber(number, "compact" | "decimal" | "currency" | "percent" | "file", "USD" | "EUR" | … | 0..=100?)"#
        ),
        "{e}"
    );
}
