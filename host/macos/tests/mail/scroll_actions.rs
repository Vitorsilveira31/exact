use super::*;

pub(super) fn exercise_scroll_actions(worker: bool) {
    let app = tempfile::tempdir().unwrap();
    let dir = app.path();
    fs::write(
        dir.join("app.contract"),
        r#"component App
  state count = 80
  state older = 0
  state extra = 0
  action resizeRows
    extra = 18 - extra
  state inset = 0
  state landing = "-"
  state starts = 0
  state moves = 0
  state position = "-"
  state page = "-"
  state pagerAt = 0
  state pagerEnds = 0
  state selected = 50
  state stage = 0
  action advance
    stage = stage + 1
  action step(keyName: string)
    let next = selected + (keyName == "j" ? 1 : -1)
    selected = next
    scrollIntoView("inbox", `r${next}`, block="nearest", behavior="instant")
  action started
    starts = starts + 1
    if older == 15
      older = older + 15
  action prepend
    older = older + 15
  action pad
    inset = inset == 48 ? 0 : inset + 24
  action more(batch: number)
    count = count + batch
  action moved(label: string, x: number, y: number, e: ScrollEvent)
    moves = moves + 1
    let here = `${label}:${x}:${y}:${e.firstVisibleKey ?? "-"}:${e.firstVisibleOffset}`
    position = here
    if older == 30 && landing == "-"
      landing = here
  action seek(rowId: string, place: number)
    if place == 0
      scrollIntoView("inbox", rowId, block="nearest", behavior="instant")
    if place == 1
      scrollIntoView("inbox", rowId, block="center")
    if place == 2
      scrollIntoView("inbox", rowId, block="end")
    if place == 3
      scrollIntoView("inbox", rowId, offset=9)
    if place == 4
      scrollIntoView("inbox", rowId, offset=-7)
  action reveal
    scrollIntoView("page-end", inline="end")
  action nudge
    scrollBy("strip", 200, 0)
    scrollBy("inbox", 0, -16)
    scrollBy("strip", -48, 0)
  action pagerMoved(x: number, y: number, e: ScrollEvent)
    pagerAt = x
  action pagerEnded
    pagerEnds = pagerEnds + 1
  action paged(x: number, y: number, e: ScrollEvent)
    page = `${x}:${y}:${e.scrollLeft}:${e.scrollWidth}:${e.clientWidth}`
  view
    column width="100%" height="100%" keydown=step background-color="blue"
      text `${starts}:${count}:${moves}:${position}` testId="status"
      list id="inbox" virtualized=true listStyle="none" width=320 height=200 flex-shrink=0 box-sizing="border-box" padding-top=inset padding-bottom=(inset == 0 ? 0 : 72 - inset) scroll-padding-top=12 scroll-padding-bottom=28 estimated-item-height=40 testId="rows" reach-margin="40px" reachstart=started reachend=more(10) scroll=moved("row")
        for i in range(count + older) key=`r${i - older}`
          row width="100%" height=(i - older == 49 || i - older == 52 ? 40 + extra : 40)
            text `Row ${i - older}` testId=`item-${i - older}`
      text `${selected}` testId="selection"
      button "Earlier messages" press=prepend testId="prepend"
      text `${older}` testId="older"
      row
        text landing testId="landing"
        button "Resize rows" press=resizeRows testId="resize-rows"
        button "Adjust padding" press=pad testId="pad"
        text `${inset}` testId="inset"
        text position testId="reading"
      text page testId="page"
      scroll id="strip" width=240 height=60 border-radius=12 overflow-x="auto" overflow-y="hidden" scroll=paged testId="strip" scroll-padding-right=20
        background-color=(page == "-" ? "light-dark(#ff0000, #00ff00)" : "transparent")
        row width=720 height=40 flex-shrink=0
          text "Pages" width=540
          column id="page-end" scroll-margin-right=8 width=40 height=40
      row
        button "End" press=seek("r65", 2) testId="end"
        button "Center" press=seek("r33", 1) testId="center"
        button "Visible" press=seek("r34", 0) testId="visible"
        button "Before" press=seek("r12", 0) testId="before"
        button "After" press=seek("r28", 0) testId="after"
        button "Anchor" press=seek("r50", 3) testId="anchor"
        button "Earlier" press=seek("r50", 4) testId="earlier"
        button "Missing" press=seek("absent", 2) testId="missing"
        button "Reveal" press=reveal testId="reveal"
        button "Nudge" press=nudge testId="nudge"
        scroll width=10 height=10 overscroll-behavior-y=(stage == 0 ? "contain" : stage == 1 ? "none" : "auto") testId="edge"
      scroll width=240 height=40 flex-shrink=0 display="flex" overflow-x="auto" overflow-y="auto" flex-direction=(stage == 1 ? "column" : "row") scroll=paged testId="inset-strip"
        background-color=(stage == 0 ? "rgba(255, 0, 0, 0.5)" : "transparent") border-radius=(stage == 0 ? 8 : 0)
        -exact-scroll-content-inset="10px 84px 10px 16px"
        column width=220 height=40 flex-shrink=0
      button "Change targets" press=advance testId="advance"
      text `${stage}` testId="stage"
      scroll width=200 height=40 overflow-x="auto" overflow-y="hidden" scroll-snap-type=(stage == 3 ? "x proximity" : "x mandatory") testId="pages"
        row width=800 height=40 flex-shrink=0
          column width=200 height=40 scroll-snap-align="start"
          column width=200 height=40 scroll-snap-align=(stage == 0 ? "start" : "none")
          if stage < 2
            column width=200 height=40 scroll-snap-align="start"
          else
            column width=200 height=40
          column width=200 height=40 scroll-snap-align="start"
      column width=300 height=0 flex-shrink=0
        scroll width=200 height=40 flex-shrink=0 display="flex" flex-direction="row" gap=12 overflow-x="scroll" overflow-y="hidden" scroll-snap-type="x mandatory" testId="days"
          for name in ["Monday", "Tuesday", "Wednesday"] key=name
            column width="80%" height=40 flex-shrink=0 scroll-snap-align="center" scroll-snap-stop="always"
              text name
        scroll width=(stage == 0 ? 200 : 260) height=40 flex-shrink=0 overflow-x="auto" overflow-y="hidden" scroll-snap-type="x mandatory" scroll=pagerMoved scrollend=pagerEnded testId="pager"
          row height=40
            if stage == 2 || stage == 3
              column width=(stage == 2 ? 0.5 : 40) height=40 flex-shrink=0
            for page in range(4) key=page
              column width=(stage == 0 ? 200 : 260) height=40 flex-shrink=0 scroll-snap-align="start"
        text `${pagerAt}:${pagerEnds}` flex-shrink=0 testId="pager-reports"
        scroll width=200 height=40 flex-shrink=0 overflow-x="auto" overflow-y="hidden" scroll-snap-type="x mandatory" scrollLeft=(stage == 4 ? 100 : 0) testId="last-card"
          row height=40
            column width=(stage == 4 ? 300 : 400) height=40 flex-shrink=0
            column width=150 height=40 flex-shrink=0 scroll-snap-align="start"
            column width=(stage == 0 ? 0 : 200) height=40 flex-shrink=0
      scroll width=200 height=40 overflow-x="auto" overflow-y="hidden" scroll-snap-type="x mandatory" scroll-padding-left=(stage == 0 ? 0 : 5) scroll-padding-right=8 testId="other-pages"
        row width=800 height=40 flex-shrink=0
          column width=(stage == 0 ? 180 : 190) height=40
          column width=(stage == 3 ? 370 : 200) height=40 scroll-margin-left=3 scroll-margin-right=(stage == 2 ? 7 : 2) scroll-snap-align="start"
      scroll width=40 height=60 flex-shrink=0 scroll-snap-type=(stage == 3 ? "y proximity" : "y mandatory") scroll-padding-top="10%" scroll-padding-bottom=2 testId="chapters"
        -exact-scroll-content-inset="-6px 0px -2px"
        -exact-scroll-indicator-adjustment="none"
        column width=40 height=320 flex-shrink=0
          column height=140
          column height=20 scroll-margin-top=3 scroll-margin-bottom=-1 scroll-snap-align=(stage == 0 ? "start" : stage == 1 ? "center" : "end")
"#,
    ).unwrap();
    fs::write(
        dir.join("app.json"),
        serde_json::json!({
            "app":{"name":"ScrollActions","id":"org.example.scrollactions"},
            "host":{"macos":{"workerEngine":worker}}
        })
        .to_string(),
    )
    .unwrap();
    let out = if worker {
        "target/macos-scroll-actions"
    } else {
        "target/macos-scroll-actions-direct"
    };
    let fixture = include_str!("ScrollWindow.swift");
    let _home = exercise_window(
        dir,
        &workspace_root().join(out),
        "ScrollActions",
        &format!("private let expectsWorker = {worker}\n{fixture}"),
        false,
    );
}
