#[test]
#[ignore = "asks AppKit for the names of labels and selectable text on the worker"]
fn text_labels_on_appkit() {
    exercise_labels(true, "TextLabels", "");
}

#[test]
#[ignore = "asks AppKit for the names of shaped text on the main thread"]
fn text_labels_on_main() {
    exercise_labels(false, "ShapedLabels", r#" text-wrap="balance""#);
}

fn exercise_labels(worker: bool, name: &str, shaped: &str) {
    let source = format!(
        r##"component App:
  state spoken = "4.9 of 5 stars"
  state opened = 0
  action say(value: string):
    spoken = value
  action open:
    opened = opened + 1
  view:
    column width="100%" height="100%":
      input value=spoken input=say aria-label="Spoken" testId="spoken" width=200 height=24
      text "★ 4.9" aria-label=spoken testId="named"{shaped}
      text "★ 4.9" testId="bare"{shaped}
      text "★ 4.9" user-select="text" aria-label=spoken testId="copied"
      text "★ 4.9" user-select="text" testId="copied-bare"
      text "★ 4.9" aria-label=spoken aria-hidden=true testId="hidden"{shaped}
      button aria-label="Open the reviews" press=open testId="open":
        text "★ 4.9" aria-label=spoken testId="inside"
      text `${{opened}} opened` testId="opened"
      list virtualized=true width=220 height=120:
        for i in range(40) key=i:
          row height=20:
            if i < 20:
              text "★ 4.9" aria-label=`Row ${{i}}` testId=`row${{i}}`
            else:
              text "★ 4.9" testId=`row${{i}}`
"##
    );
    super::exercise_list_fixture(worker, name, &source, include_str!("TextLabelWindow.swift"));
}
