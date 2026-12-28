#[test]
#[ignore = "draws every kind of AppKit text with and without font smoothing on the worker"]
fn font_smoothing_on_appkit() {
    exercise_smoothing(true);
}

#[test]
#[ignore = "draws every kind of AppKit text with and without font smoothing on the main thread"]
fn font_smoothing_on_main() {
    exercise_smoothing(false);
}

fn exercise_smoothing(worker: bool) {
    super::exercise_list_fixture(
        worker,
        "Smoothing",
        r##"component App:
  state smooth = "auto"
  state scheme = "light"
  action set(value: string):
    smooth = value
  action paint(value: string):
    scheme = value
  view:
    column width="100%" height="100%":
      input value=smooth input=set aria-label="Smoothing" testId="smooth" width=200 height=24
      input value=scheme input=paint aria-label="Scheme" testId="scheme" width=200 height=24
      row:
        column color-scheme=(scheme == "dark" ? "dark" : "light") -webkit-font-smoothing=(smooth == "antialiased" ? "antialiased" : "auto") testId="page":
          Lines(name="page")
          if smooth == "antialiased":
            text "Hamburgefonstiv is a word" font-size=14 height=18 width=200 testId="mounted"
          column -webkit-font-smoothing="auto":
            Lines(name="reset")
        list virtualized=true width=220 height=120:
          for i in range(40) key=i:
            row height=20 -webkit-font-smoothing=(i < 20 && smooth == "antialiased" ? "antialiased" : "auto"):
              text "Hamburgefonstiv is a word" font-size=14 height=18 width=200 testId=`row${i}`
component Lines(name: string):
  view:
    column:
      text "Hamburgefonstiv is a word" font-size=14 height=18 width=200 testId=`${name}-plain`
      text "Hamburgefonstiv is a word that does not end" font-size=14 height=18 width=200 white-space="nowrap" text-overflow="ellipsis" overflow="hidden" testId=`${name}-cut`
      text "Hamburgefonstiv is a word" font-size=14 height=18 width=200 user-select="text" testId=`${name}-selectable`
      input value="Hamburgefonstiv is a word" readonly=false appearance="none" border-width=0 padding=0 font-size=14 height=18 width=200 aria-label="Value" testId=`${name}-value`
      input placeholder="Hamburgefonstiv is a word" appearance="none" border-width=0 padding=0 font-size=14 height=18 width=200 aria-label="Hint" testId=`${name}-hint`
      input type="password" value="Hamburgefonstiv" readonly=false appearance="none" border-width=0 padding=0 font-size=14 height=18 width=200 aria-label="Secret" testId=`${name}-secret`
      input type="email" multiple=true placeholder="Hamburgefonstiv is a word" appearance="none" border-width=0 padding=0 font-size=14 height=18 width=200 aria-label="Copies" testId=`${name}-copies`
      textarea value="Hamburgefonstiv is a word" readonly=false appearance="none" border-width=0 padding=0 font-size=14 height=18 width=200 aria-label="Note" testId=`${name}-note`
      textarea placeholder="Hamburgefonstiv is a word" appearance="none" border-width=0 padding=0 font-size=14 height=18 width=200 aria-label="Reply" testId=`${name}-reply`
"##,
        include_str!("SmoothingWindow.swift"),
    );
}
