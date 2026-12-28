//! An app that chooses the uniform renderer gets Exact's one look for a button that has none of
//! its own (LLP 1172.023.007 D7).

use crate::exact_runner::{DataError, DataSource, Kernel, Runner, Value};
use exact_core_plan::BindingKey;
use exact_kernel_style::{generated::PropId, Dimension, NodeType, StyleId, StyleProps};
use exact_plan::BindingsRow;
use std::path::PathBuf;

struct NoData;

impl DataSource for NoData {
    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(source.into()))
    }
}

struct App(PathBuf);

impl App {
    fn new(name: &str, renderer: &str, column: &str) -> Self {
        let dir = std::env::temp_dir().join(format!("exact-drawn-{name}-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let manifest = format!(
            r#"{{"name": "A", "app": {{"id": "com.example.a", "name": "A"}}, "renderer": "{renderer}"}}"#
        );
        std::fs::write(dir.join("app.json"), manifest).unwrap();
        let source = format!(
            "style Wide:\n  padding-left=40\n\ncomponent App:\n  view:\n    column:\n{column}"
        );
        std::fs::write(dir.join("app.contract"), source).unwrap();
        Self(dir)
    }

    fn page(&self) -> PathBuf {
        self.0.join("app.contract")
    }

    /// The node with the test id `at`.
    fn at(&self) -> (NodeType, StyleProps) {
        let plan = contract::compile_path(&self.page()).unwrap();
        let kernel = Kernel::with_monospace();
        let runner = Runner::boot(plan, NoData, kernel, Default::default(), "/").unwrap();
        let kernel = runner.kernel();
        let node = kernel.node_by_key(kernel.find_by_test_id("at")[0]).unwrap();
        (node.node_type, node.style.clone())
    }
}

impl Drop for App {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

fn button(attrs: &str) -> String {
    format!("      button testId=\"at\" {attrs}:\n        text \"Save\"\n")
}

#[test]
fn an_unstyled_button_is_a_box_with_the_one_look() {
    let app = App::new("platform", "platform", &button("width=90"));
    assert_eq!(app.at().0, NodeType::Control);
    let app = App::new("uniform", "uniform", &button("width=90"));
    let (kind, style) = app.at();
    assert_eq!(kind, NodeType::Pressable);
    assert_eq!(style.width, Dimension::Points(90.));
    assert_eq!(style.padding_left, Dimension::Points(14.));
    let filled = App::new("filled", "uniform", &button("buttonStyle=\"filled\""));
    let (kind, prominent) = filled.at();
    assert_eq!(kind, NodeType::Pressable);
    assert_ne!(prominent.background_color, style.background_color);
}

#[test]
fn what_the_author_says_wins() {
    let app = App::new("class", "uniform", &button("class=Wide margin-top=3"));
    let style = app.at().1;
    assert_eq!(style.padding_left, Dimension::Points(40.));
    assert_eq!(style.padding_right, Dimension::Points(14.));
    let app = App::new("bare", "uniform", &button("appearance=\"none\""));
    assert_eq!(app.at().1.padding_left, Dimension::Points(0.));
}

#[test]
fn a_heading_and_a_buttons_label_are_titles() {
    let page = r#"
      header:
        text "Bar" role="heading"
      text "Heading" role="heading"
      text "Other font" role="heading" font-family="serif"
      text "Text"
      button appearance="none":
        text "Label"
        view:
          text "3"
      button appearance="none":
        if 1 < 2:
          text "Add"
        else:
          text "Added"
      button appearance="none":
        text "Card"
        text "Price"
      button appearance="none":
        column:
          text "Row"
"#;
    let titles = |renderer| {
        let app = App::new(&format!("titles-{renderer}"), renderer, page);
        let plan = contract::compile_path(&app.page()).unwrap();
        let bindings = |node: &exact_plan::NodesRow| {
            let ids = node.bindings.iter();
            ids.map(|id| plan.binding(id)).collect::<Vec<_>>()
        };
        let title = |b: &BindingsRow| {
            b.is_style(StyleId::FontFamily) && b.direct_text(&plan) == Some("-exact-title")
        };
        let nodes = plan.nodes.iter().map(|node| bindings(&node));
        let titles = nodes.filter(|rows| rows.iter().any(title));
        let content = |rows: Vec<BindingsRow>| {
            let mut rows = rows.iter().filter(|b| b.is_prop(PropId::Text));
            rows.find_map(|b| b.direct_text(&plan)).unwrap().to_owned()
        };
        titles.map(content).collect::<Vec<_>>()
    };
    assert_eq!(titles("uniform"), ["Heading", "Label", "Add", "Added"]);
    assert_eq!(titles("platform"), [""; 0]);
}

#[test]
fn an_alerts_buttons_stay_the_platforms() {
    let alert = "      dialog(id=\"ask\", role=\"alertdialog\", aria-label=\"Sure?\"):\n        text \"It goes.\"\n        button(commandfor=\"ask\", command=\"close\", testId=\"at\"):\n          text \"OK\"\n";
    let app = App::new("alert", "uniform", alert);
    assert_eq!(app.at().0, NodeType::Control);
}

#[test]
fn a_host_that_cannot_draw_it_refuses_the_app() {
    let app = App::new("host", "uniform", &button(""));
    let compiled = |host| contract::compile_path_ported_for_target(&app.page(), host);
    for host in ["android", "ios", "macos"] {
        assert!(compiled(host).is_ok(), "{host}");
    }
    for host in ["linux", "windows"] {
        let refused = compiled(host).err().unwrap();
        assert!(
            refused[0].message.contains("`renderer`"),
            "{host}: {refused:?}"
        );
    }
}

#[test]
fn renderer_checks_follow_the_selected_host() {
    let app = App::new("check", "uniform", &button(""));
    let path = app.page();
    let source = std::fs::read_to_string(&path).unwrap();
    let mut session = contract::CompileSession::new();
    let mut check = |host| session.check_path_source_for_target(&path, &source, host);
    for host in [Some("android"), Some("macos"), Some("ios"), None] {
        let report = check(host);
        assert!(report.ok, "{host:?}: {:?}", report.diagnostics);
    }
    for host in ["web", "linux", "windows"] {
        let report = check(Some(host));
        assert!(
            !report.ok
                && report
                    .diagnostics
                    .iter()
                    .any(|d| d.error.message.contains("`renderer`")),
            "{host}: {:?}",
            report.diagnostics
        );
    }
}
