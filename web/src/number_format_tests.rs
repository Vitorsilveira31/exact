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
let compared = 0, sizes = 0, lengths = 0;
for (const [locale, f, [n, style, code], expected] of rows) {{
    if (locale === "en" && f === "formatDuration") {{
        const before = created;
        const shown = $duration(n === "-0" ? -0 : n, style, code);
        if (shown !== expected) throw Error(`formatDuration(${{n}}, ${{style}}, ${{code}}): ${{shown}}, the runner ${{expected}}`);
        created = before;
        lengths++;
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
if (created !== formats.size) throw Error(created + " formatters for " + formats.size + " formats");"#
    );
    crate::tests::run_js(&probe);
}
