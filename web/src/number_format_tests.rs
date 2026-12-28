use super::{add_format_locales, check_source, fixture, Verdict, DECIMAL_COUNTER};
use crate::expr::Helper;
use crate::expr_tests::{build, days::BUILD_ROUTE};

#[test]
fn live_number_styles_select_only_the_required_formatter() {
    use Helper::{Decimal, FileSize, LocalFileSize, LocalNumber, Styled};
    for route in ["", BUILD_ROUTE] {
        for (style, helper, expected) in [
            (r#""decimal""#, Decimal, "1,234.5"),
            (r#""compact""#, Styled, "1.2K"),
            (r#""percent""#, Styled, "123,450%"),
            (r#""percent", 1"#, Styled, "123,450.0%"),
            (r#""currency", "USD""#, Styled, "$1,234.50"),
            (r#""decimal", 0"#, Styled, "1,235"),
            (r#""file""#, FileSize, "1 KB"),
        ] {
            let source = format!("{route}{}", DECIMAL_COUNTER.replace(r#""decimal""#, style));
            let (_temp, mut request) = fixture(&source);
            let entry = request.app.join("app.contract");
            let findings = check_source(&entry, &source);
            assert!(findings.is_empty(), "{findings:?}");
            let html = build(&source).unwrap();
            assert_eq!(html.matches(helper.source()).count(), 1, "{source}");
            let formatters = 1 + usize::from(matches!(helper, FileSize));
            assert_eq!(
                html.matches("Intl.NumberFormat").count(),
                formatters,
                "{source}"
            );
            if matches!(helper, Decimal) {
                assert!(html.contains(">999<"));
            }

            let fixed = source.replace("  state count", "  state fixed = 1234.5\n  state count");
            for number in ["1234.5", "fixed"] {
                let fixed =
                    fixed.replace("formatNumber(count,", &format!("formatNumber({number},"));
                let html = build(&fixed).unwrap();
                assert!(html.contains(&format!(">{expected}<")), "{fixed}");
                assert!(!html.contains("Intl.NumberFormat"), "{fixed}");
            }

            request.development = false;
            add_format_locales(&request);
            let findings = check_source(&entry, &source);
            assert!(findings.is_empty(), "{findings:?}");
            let result = crate::build(&request);
            assert_eq!(result.verdict, Verdict::Pass, "{:?}", result.findings);
            let html = std::fs::read_to_string(request.out.join("index.html")).unwrap();
            assert!(html.contains(LocalNumber.source()), "{source}");
            let sizes = matches!(helper, FileSize);
            assert_eq!(html.contains(LocalFileSize.source()), sizes, "{source}");
        }
    }
}

#[test]
fn number_helpers_print_the_runners_en_us_formats() {
    let helpers = [
        Helper::Decimal,
        Helper::Styled,
        Helper::Bytes,
        Helper::FileSize,
        Helper::Elapsed,
        Helper::Duration,
        Helper::Relative,
        Helper::RelativeTime,
    ]
    .map(Helper::source)
    .concat();
    let oracle = crate::expr_tests::repository().join("engine/core-eval/tests/format_locales.json");
    let probe = format!(
        r#"let created = 0;
const Intl = {{
    NumberFormat(...args) {{
        created++;
        return globalThis.Intl.NumberFormat(...args);
    }}
}};
{helpers}
const {{rows}} = JSON.parse(await Bun.file({oracle:?}).text());
const formats = new Set();
let compared = 0, sizes = 0, lengths = 0, relative = 0;
for (const [locale, f, [n, style, code], expected] of rows) {{
    if (locale === "en" && f === "formatDuration") {{
        const before = created;
        const shown = $duration(n === "-0" ? -0 : n, style, code);
        if (shown !== expected) throw Error(`formatDuration(${{n}}, ${{style}}, ${{code}}): ${{shown}}, the runner ${{expected}}`);
        created = before;
        lengths++;
    }}
    if (locale === "en" && f === "relativeTime") {{
        const before = created;
        if ($relativeTime(n, style) !== expected) throw Error(`relativeTime(${{n}}, ${{style}}): ${{$relativeTime(n, style)}}, the runner ${{expected}}`);
        created = before;
        relative++;
    }}
    if (locale !== "en" || f !== "formatNumber") continue;
    const value = n === "-0" ? -0 : n;
    if (style === "file") {{
        const before = created;
        if ($fileSize(value) !== expected) throw Error(`${{n}} bytes: ${{$fileSize(value)}}, the runner ${{expected}}`);
        created = before;
        sizes++;
        continue;
    }}
    formats.add(JSON.stringify([style, code]));
    const shown = style === "decimal" && code === "" ? $decimal(value) : $styled(value, style, code);
    if (shown !== expected) throw Error(`formatNumber(${{n}}, ${{style}}, ${{code}}): ${{shown}}, the runner ${{expected}}`);
    compared++;
}}
if ($styled(NaN, "percent", "") !== "") throw Error("NaN");
if (compared !== 244) throw Error("compared " + compared);
if (sizes !== 19 || $fileSize(NaN) !== "") throw Error("sizes " + sizes);
if (lengths !== 78 || $duration(NaN, "short", "") !== "") throw Error("lengths " + lengths);
if (relative !== 33 || $relativeTime(NaN, "") !== "") throw Error("relative " + relative);
if (created !== formats.size) throw Error(created + " formatters for " + formats.size + " formats");"#
    );
    crate::tests::run_js(&probe);
}

#[test]
fn only_an_app_that_calls_relative_time_carries_its_words_and_helpers() {
    let last = contract_lower::formats::FIELDS.len();
    for (call, fields, carried) in [
        (r#"formatDuration(count, "long")"#, last - 1, false),
        ("relativeTime(count)", last, true),
    ] {
        let source = DECIMAL_COUNTER.replace(r#"formatNumber(count, "decimal")"#, call);
        let (_temp, mut request) = fixture(&source);
        request.development = false;
        let strings = request.app.join("strings");
        std::fs::create_dir(&strings).unwrap();
        for locale in ["en", "ja"] {
            std::fs::write(strings.join(format!("{locale}.json")), "{}").unwrap();
        }
        let plan = contract::compile_path(&request.app.join("app.contract")).unwrap();
        let (record, _) = plan.format_data("ja").unwrap();
        assert_eq!(contract_lower::formats::FIELDS[last - 1], "relativeTimes");
        assert_eq!(record.split('\u{1e}').count(), fields, "{call}");
        assert_eq!(record.contains("分後"), carried, "{call}");

        let result = crate::build(&request);
        assert_eq!(result.verdict, Verdict::Pass, "{:?}", result.findings);
        let html = std::fs::read_to_string(request.out.join("index.html")).unwrap();
        for part in ["$relative(", "$localRelativeTime", "分後"] {
            assert_eq!(html.contains(part), carried, "{call}: {part}");
        }
    }
}

#[test]
fn unit_counts_print_the_runners_decimals() {
    const COUNTS: [&str; 11] = [
        "1234",
        "-5",
        "7",
        "-0",
        "-1234567",
        "9007199254740993",
        "1000000000000000000000",
        "-1000000000000000000000",
        "12.5",
        "1 / zero",
        "zero / zero",
    ];
    let (mut source, mut calls, mut ids) = (
        "component App:\n  state zero = 0\n  view:\n    column:\n".to_owned(),
        String::new(),
        Vec::new(),
    );
    for count in COUNTS {
        for digits in [0, 1, 2, 20] {
            let id = format!("c{}", ids.len());
            source.push_str(&format!(
                "      text formatDecimal({count}, {digits}) testId=\"{id}\"\n"
            ));
            calls.push_str(&format!("$units({count}, {digits}),"));
            ids.push(id);
        }
    }
    let labels = crate::expr_tests::engine(&source, &ids);
    let expected: Vec<_> = ids.iter().map(|id| &labels[id]).collect();
    assert_eq!(expected[2], "12.34");
    crate::tests::run_js(&format!(
        r#"const zero = 0;
{}
const shown = [{calls}], expected = {};
for (const [i, text] of expected.entries())
    if (shown[i] !== text) throw Error(`call ${{i}}: ${{shown[i]}}, the runner ${{text}}`);"#,
        Helper::Units.source(),
        serde_json::to_string(&expected).unwrap()
    ));
}
