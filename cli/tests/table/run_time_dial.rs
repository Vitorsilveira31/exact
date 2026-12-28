//! Run-time dials on the hosts that show them (LLP 1172.020 E3).

use super::{run, Files};

const DESIGN: &[u8] = b"forma harbour

dials
  hue: number = 295  in 0..360  step=1  runtime

theme
  bg.page = light-dark(oklch(0.985 0.005 hue), oklch(0.17 0.015 hue))
  text.page = light-dark(oklch(0.25 0.03 hue), #ffffff)  pair=bg.page
  AccentColor = light-dark(oklch(0.5 0.1 hue), oklch(0.8 0.1 hue))
";
const APP: &[u8] = br#"component App:
  action pick(value: number):
    setDial("hue", value)
  view:
    column background-color="bg.page" color="text.page":
      input type="range" min=0 max=360 step=1 value=dial("hue") input=pick aria-label="Hue"
      text `Hue ${dial("hue")}`
"#;
const MANIFEST: &[u8] =
    br#"{"app": {"id": "dev.exact.fixture.harbour", "name": "Harbour", "version": "1"}}"#;

#[test]
fn the_preview_and_native_hosts_admit_a_run_time_dial() {
    let files: Files = &[
        ("app.contract", APP),
        ("app.forma", DESIGN),
        ("app.json", MANIFEST),
    ];
    for host in [
        "web", "linux", "android", "windows", "ios", "macos", "--strict",
    ] {
        let command = &format!("exact check {host}");
        let (out, _scratch) = run(command, files);
        assert_eq!(out.exit_code, 0, "{command}: {:?}", out.findings);
    }
}

#[test]
fn native_atoms_refuse_a_dial_by_token_name() {
    let app = br#"atom chip link="chip:" color="text.page"
component App:
  view:
    text "[A](chip:a)" markup="markdown" atoms="chip" atomFaces=[]
"#;
    let files: Files = &[
        ("app.contract", app),
        ("app.forma", DESIGN),
        ("app.json", MANIFEST),
    ];
    for host in ["android", "ios", "macos"] {
        let (out, _scratch) = run(&format!("exact check {host}"), files);
        assert_ne!(out.exit_code, 0);
        assert!(
            out.findings
                .iter()
                .any(|d| d.message.contains("`text.page` follows a dial")),
            "{host}: {:?}",
            out.findings
        );
    }
}
