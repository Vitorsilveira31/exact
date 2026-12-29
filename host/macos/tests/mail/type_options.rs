#[test]
#[ignore = "draws small capitals, filled symbols and tightened lines in an AppKit window"]
fn type_options_on_appkit() {
    super::exercise_list_fixture(
        false,
        "TypeOptions",
        r##"component App:
  state mode = "off"
  action set(value: string):
    mode = value
  view:
    column width="100%" height="100%" align-items="flex-start":
      input value=mode input=set aria-label="Mode" testId="mode" width=200 height=24
      text "Read Later 読む" font-size=20 testId="plain"
      text "Read Later 読む" font-size=20 font-variant-caps=(mode == "on" ? "small-caps" : "normal") testId="bound"
      column font-variant-caps="small-caps" align-items="flex-start":
        text "Read Later 読む" font-size=20 user-select="text" testId="small"
        text "Read Later 12" font-size=20 font-variant-caps="all-small-caps" font-variant-numeric="tabular-nums" testId="all"
        text "Read Later 読む" font-size=20 font-variant-caps="normal" testId="reset"
        text font-size=20 testId="runs":
          text "Read "
          text "Later" font-variant-caps="normal"
      button "Show" commandfor="test" command="show-modal" testId="show"
      dialog id="test" role="alertdialog" aria-label="Test" testId="alert" -exact-symbol-variant="fill":
        image "symbol:star" alt="Favourite"
        text "Saved"
        button "Close" command="close" commandfor="test"
      button "Ask" commandfor="ask" command="show-modal" testId="ask"
      dialog id="ask" role="alertdialog" aria-label="Confirm" testId="prompt":
        input value=mode input=set aria-label="Confirm" testId="confirm"
        button "Close" press=set("closed") disabled=(mode == "off") command="close" commandfor="ask"
        button "Cancel" command="close" commandfor="ask"
      row -exact-symbol-variant=(mode == "on" ? "fill" : "none"):
        image "symbol:star" alt="Picture" font-size=24 color="#ff0000" testId="star"
        image "symbol:sf/folder.badge.plus" alt="Picture" font-size=24 color="#ff0000" testId="badge"
        image "symbol:sf/wifi" alt="Picture" font-size=24 color="#ff0000" testId="wifi"
        image "symbol:star" alt="Picture" font-size=24 color="#ff0000" -exact-symbol-variant="none" testId="opted"
        button buttonStyle="bordered" testId="button":
          image "symbol:star"
          text "Keep"
      row:
        image "symbol:star-fill" alt="Picture" font-size=24 color="#ff0000" testId="star-fill"
        image "symbol:sf/folder.fill.badge.plus" alt="Picture" font-size=24 color="#ff0000" testId="badge-fill"
      text "Wednesday" font-size=17 white-space="nowrap" testId="word"
      text "Wednesday" user-select="text" width=87.5 font-size=17 white-space="nowrap" overflow="hidden" text-overflow="ellipsis" testId="reader" -exact-allows-tightening=(mode == "on" ? "false" : "true")
      text user-select="text" width=88 white-space="nowrap" overflow="hidden" text-overflow="ellipsis" testId="tracked":
        text "Wed"
        text "nesday" letter-spacing=1
      Cut(name="auto", tighten="auto", spacing=0)
      Cut(name="no", tighten="false", spacing=0)
      Cut(name="yes", tighten="true", spacing=0)
      Cut(name="spaced", tighten="auto", spacing=0.5)
      Cut(name="spaced-yes", tighten="true", spacing=0.5)
      Cut(name="live", tighten=(mode == "on" ? "false" : "auto"), spacing=0)
component Cut(name: string, tighten: string, spacing: number):
  view:
    text "Wednesday" font-size=17 width=(87.5 + 10 * spacing) letter-spacing=spacing white-space="nowrap" overflow="hidden" text-overflow="ellipsis" -exact-allows-tightening=(tighten == "true" ? "true" : tighten == "false" ? "false" : "auto") testId=name
"##,
        include_str!("TypeOptionsWindow.swift"),
    );
}
