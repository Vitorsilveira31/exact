//! Which designs with axes each native host takes.
use super::run;

const HOSTS: [&str; 5] = ["ios", "macos", "android", "linux", "windows"];

fn check(host: &str, theme: &str, view: &str) -> exact_op::Envelope {
    let design = format!(
        "forma modes\n\naxes\n  dark-style = black | dim  under scheme=dark\n  density = roomy | compact\n\ntheme\n{theme}"
    );
    let source = format!(
        r#"component App:
  action dim:
    setMode("dark-style", "dim")
  view:
    column background-color="surface.page"{view}:
      button "Dim" press=dim
"#
    );
    run(
        &format!("exact check {host}"),
        &[
            ("app.contract", source.as_bytes()),
            ("app.forma", design.as_bytes()),
        ],
    )
    .0
}

const COLOUR: &str = "  surface.page = light-dark(#ffffff, #000000)
    when dark-style=dim: light-dark(#ffffff, #15202b)
";

#[test]
fn every_native_host_takes_an_axis_that_changes_colours() {
    let pin = " -exact-mode=\"dark-style=dim\"";
    let cases = HOSTS.into_iter().flat_map(|host| [(host, ""), (host, pin)]);
    let refused: Vec<_> = cases
        .map(|(host, view)| (host, view, check(host, COLOUR, view)))
        .filter(|(_, _, report)| report.exit_code != 0)
        .collect();
    assert!(refused.is_empty(), "{refused:#?}");
}

/// A fixed token that names a tint role is refused too.
#[test]
fn a_native_host_names_a_tint_role_that_a_mode_gives_a_token() {
    for (role, theme) in [
        (
            "`AccentColor` in `surface.page`",
            "  surface.page = AccentColor\n    when density=compact: #112233\n",
        ),
        (
            "`-exact-link` in `surface.page`",
            "  surface.page = #112233\n    when density=compact: -exact-link\n",
        ),
    ] {
        for host in HOSTS {
            let report = check(host, theme, "");
            assert_eq!(report.exit_code, 1, "{host}: {role}");
            let named = |f: &exact_diag::Diagnostic| {
                f.message.contains(role) && f.message.contains("its own colour in every mode")
            };
            assert!(
                report.findings.iter().any(named),
                "{host}: {:?}",
                report.findings
            );
        }
    }
    let label = "  surface.page = -exact-label\n    when density=compact: #112233\n";
    for host in HOSTS {
        let report = check(host, label, "");
        assert_eq!(report.exit_code, 0, "{host}: {:?}", report.findings);
    }
}

#[test]
fn a_native_host_names_each_other_token_that_an_axis_changes() {
    let theme = format!(
        "{COLOUR}  space.inset = 8px
    when density=compact: 4px
  shadow.card: box-shadow = 0 1px 2px #000000
    when density=compact: none
"
    );
    for host in HOSTS {
        // Windows draws no `box-shadow`.
        let (view, tokens) = match host {
            "windows" => ("", "`space.inset`"),
            _ => (
                " box-shadow=\"shadow.card\"",
                "`space.inset`, `shadow.card`",
            ),
        };
        let report = check(host, &theme, &format!(" padding=\"space.inset\"{view}"));
        assert_eq!(report.exit_code, 1, "{host}");
        let named = |f: &exact_diag::Diagnostic| {
            f.message.contains(tokens) && f.message.contains("a mode changes only colours")
        };
        assert!(
            report.findings.iter().any(named),
            "{host}: {:?}",
            report.findings
        );
    }
}
