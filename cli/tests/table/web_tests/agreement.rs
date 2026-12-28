//! What a test reads and does is the same with and without a browser.
use super::{only_the_wrong_lines_fail, MANIFEST};

#[test]
#[ignore = "compares a browser publication with the hostless driver"]
fn a_send_that_reaches_its_limit_counts_as_refused() {
    let app = r#"api store:
  url "https://api.example.com"
  timeout 20000
  source save(title: string) -> string:
    post "/notes"
    body json
component App:
  mutation saved as shape string
  action keep:
    send saved = store.save("a")
  view:
    column:
      text (failed(saved) ? "failed" : pending(saved) ? "saving" : "ready") testId="saved"
      button "Keep" testId="keep" press=keep
"#;
    let suite = r#"test "limit":
  answer fetch "https://api.example.com/notes" with 200 "\"a\""
  defer send saved
  tap "keep"
  clock +19999
  expect text "saved" == "saving"
  expect refusal "saved" // wrong
  clock +1
  expect text "saved" == "failed"
  expect refusal "saved"
  expect refusal "saved" // wrong
"#;
    only_the_wrong_lines_fail(MANIFEST, app, "", suite);
}

#[test]
#[ignore = "compares a browser publication with the hostless driver"]
fn a_plain_text_has_a_baseline() {
    let app = r#"component App:
  view:
    column:
      text "Words" testId="plain"
      text "Words" font-size=16 line-height="20px" testId="words"
      column height=10 testId="box"
"#;
    let suite = r#"test "baseline":
  expect layout "plain" baseline >= layout "plain" top + 5
  expect layout "plain" baseline <= layout "plain" bottom
  expect layout "words" baseline >= layout "words" top + 12
  expect layout "words" baseline <= layout "words" bottom - 2
  remember layout "words" as kept
  expect layout "words" baseline == layout kept baseline
  expect layout "box" baseline == 0 // wrong
"#;
    only_the_wrong_lines_fail(MANIFEST, app, "", suite);
}

#[test]
#[ignore = "compares a browser publication with the hostless driver"]
fn a_disabled_control_takes_no_input() {
    let app = r#"component App:
  state taps = 0
  state draft = "a"
  action press:
    taps = taps + 1
  action edit(value: string):
    draft = value
  view:
    column:
      button "Off" disabled=true press=press testId="off"
      button "Dimmed" aria-disabled=true press=press testId="dimmed"
      column aria-disabled=true:
        button "Under" press=press testId="under"
        input value=draft input=edit aria-label="Draft" testId="draft"
      column aria-disabled=false:
        button "On" press=press testId="on"
"#;
    let suite = r#"test "refusals":
  tap "off" expect refusal
  tap "dimmed" expect refusal
  tap "under" expect refusal
  type "draft" "b" expect refusal
  expect state draft == "a"
  expect state taps == 0
  tap "on"
  expect state taps == 1
test "on takes the tap":
  tap "on" expect refusal // wrong
test "a tap":
  tap "under" // wrong
"#;
    only_the_wrong_lines_fail(MANIFEST, app, "", suite);
}

#[test]
#[ignore = "compares a browser publication with the hostless driver"]
fn a_touch_reaches_the_handlers_around_its_target() {
    let app = r#"component App:
  state said = ""
  state at = ""
  action tell(what: string):
    if !said.endsWith(what):
      said = `${said} ${what}`
  action keep(what: string):
    said = `${said} ${what}`
    stopPropagation()
  action place(event: PointerEvent):
    said = `${said} page+`
    at = `${event.offsetX},${event.offsetY}`
  view:
    column touch-action="none" width=300 padding-top=10 padding-left=20 pointerdown=place pointerup=tell("page-") testId="page":
      column width=100 height=40 pointerdown=tell("tip+") pointerup=tell("tip-") testId="tip"
      column width=100 height=40 pointerdown=keep("shut+") pointerup=keep("shut-") testId="shut"
      column width=100 height=40 pointerup=tell("lift-") testId="lift"
      column width=200 height=80 pointerdown=tell("bar+") pointermove=tell("bar~") pointerup=tell("bar-") testId="bar":
        column width=100 height=40 pointerdown=tell("knob+") pointermove=tell("knob~") pointerup=tell("knob-") testId="knob"
        column width=100 height=40 pointermove=tell("near~") pointerup=tell("near-") testId="near"
      column width=200 height=40 pointerdown=tell("bar+") pointermove=tell("bar~") pointerup=tell("bar-"):
        column width=100 height=40 pointerdown=tell("held+") pointermove=tell("held~") pointercancel=tell("held!") testId="held"
      text said testId="said"
"#;
    let suite = r#"test "around":
  tap "tip" drag 0 2
  expect state said == " tip+ page+ tip- page-"
  expect state at == "70,30"
test "stopped":
  tap "shut" drag 0 2
  expect state said == " shut+ shut-"
test "a lift alone":
  tap "lift" drag 0 2
  expect state said == " page+ page- lift-"
test "a short move":
  tap "near" drag 0 2
  expect state said == " bar+ page+ near~ bar- page- near-"
test "a drag of the box around":
  tap "near" drag 0 30
  expect state said == " bar+ page+ bar~ bar- page-"
test "a drag of the inner box":
  tap "knob" drag 0 30
  expect state said == " knob+ bar+ page+ knob~ knob- bar- page-"
test "a short move over two boxes that hear it":
  tap "knob" drag 0 2
  expect state said == " knob+ bar+ page+ knob~ knob- bar- page-"
test "a drag of a box without a lift":
  tap "held" drag 0 30
  expect state said == " held+ bar+ page+ held~ bar- page-"
"#;
    only_the_wrong_lines_fail(MANIFEST, app, "", suite);
}

#[test]
#[ignore = "compares a browser publication with the hostless driver"]
fn a_list_in_a_row_scrolls_without_the_list_around_it() {
    let app = r#"component App:
  derive lanes = ["a", "b", "c", "d", "e", "f"]
  view:
    column:
      list virtualized=true estimated-item-height=120 width=300 height=200 testId="lanes":
        for lane in lanes key=lane:
          column height=120 testId=`lane-${lane}`:
            list virtualized=true estimated-item-height=30 width=300 height=90 testId=`cards-${lane}`:
              for card in range(40) key=card:
                text `Card ${card}` height=30 testId=`${lane}-${card}`
"#;
    let suite = r#"test "inner":
  expect layout "a-0" top == layout "cards-a" top
  expect tree missing "a-39"
  tap "cards-a" drag 0 -80
  expect layout "a-3" top <= layout "cards-a" top + 60
  expect layout "lane-a" top == layout "lanes" top
  expect layout "b-0" top == layout "cards-b" top
  expect tree has "a-3"
  expect tree missing "a-39"
  expect tree has "a-39" // wrong
"#;
    only_the_wrong_lines_fail(MANIFEST, app, "", suite);
}

#[test]
#[ignore = "compares a browser publication with the hostless driver"]
fn a_diagonal_drag_moves_each_axis_that_scrolls() {
    // A browser keeps the first points of a touch, lets the content glide on and can add the
    // width of a scrollbar to the range. The hostless tests of the session have the exact offsets.
    let app = r#"component App:
  state wide = true
  action narrow:
    wide = false
  view:
    column:
      box overflow="auto" width=100 height=100 testId="both":
        column width=(wide ? 140 : 60) height=300 testId="sheet"
      button "Narrow" press=narrow testId="narrow"
      box overflow-x="hidden" overflow-y="auto" width=100 height=100 testId="down":
        column width=300 height=300 testId="page"
"#;
    let suite = r#"test "both":
  tap "both" drag -90 -90
  expect layout "sheet" left <= layout "both" left - 40
  expect layout "sheet" left >= layout "both" left - 60
  expect layout "sheet" top <= layout "both" top - 20
  expect layout "sheet" top >= layout "both" top - 220
test "content that shrinks":
  tap "both" drag -90 -90
  tap "narrow"
  expect layout "sheet" left == layout "both" left
  expect layout "sheet" top <= layout "both" top - 20
test "down":
  tap "down" drag -90 -90
  expect layout "page" left == layout "down" left
  expect layout "page" top <= layout "down" top - 20
  expect layout "page" top == layout "down" top // wrong
"#;
    only_the_wrong_lines_fail(MANIFEST, app, "", suite);
}
