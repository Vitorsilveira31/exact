//! Each input step in a real browser, over an app that writes the events it receives into `seen`.
use super::{only_the_wrong_lines_fail, run, wrong_lines};

const PICKS: &str = "export const implementation = () => ({pickFiles: files =>
    Array.from(files, f => ({path: f.name, name: f.name, type: f.type, size: f.size}))});";
/// Its browser module may hold state and listen to the document.
const SOURCES: &str = r#"{"app":{"id":"example.test","name":"Test"},"modules":["app-sources"]}"#;
const MANIFEST: &str = r#"{"app":{"id":"example.test","name":"Test"}}"#;

/// The browser reports the lines marked `// wrong`, and no others.
pub(super) fn check(files: super::super::Files, suite: &str) {
    let mut files = files.to_vec();
    files.push(("app.test.contract", suite.as_bytes()));
    let files = &files;
    let (out, _) = run("exact test web", files);
    let lines: Vec<_> = (out.findings.iter())
        .map(|f| (f.id.as_str(), f.range.as_ref().unwrap().line))
        .collect();
    assert_eq!(lines, wrong_lines(suite), "{:#?}", out.findings);
    // A wrong line names what the failure must say.
    for (line, finding) in suite
        .lines()
        .filter(|line| line.contains("// wrong"))
        .zip(&out.findings)
    {
        let says = line.split_once("// wrong: ").map_or("", |(_, says)| says);
        assert!(finding.message.contains(says), "{line}: {finding:#?}");
    }
}

const POINTER: &str = r##"style Lit:
  background-color="#ffffff"
  &:hover:
    background-color="#ff0000"
routes nav:
  tab home "/":
    detail "/detail"
component App:
  state seen = ""
  state size = 1e308
  action pressed(e: MouseEvent):
    seen = seen + `press ${e.offsetX},${e.offsetY} ${e.shiftKey} ${e.metaKey};`
  action key(k: string):
    seen = seen + `key ${k};`
  action twice:
    seen = seen + "twice;"
  action menu:
    seen = seen + "menu;"
  action turned(e: WheelEvent):
    seen = seen + `wheel ${e.deltaX},${e.deltaY};`
  action over(on: bool):
    seen = seen + `hover ${on};`
  action refuse:
    size = size + size
  action go:
    nav = push(nav, "/detail")
  view:
    column width=400:
      text seen testId="seen" height=20
      text `${size}` testId="size"
      text top(nav).name testId="route"
      button "Map" testId="map" press=pressed keydown=key width=100 height=40 appearance="none"
      box testId="spot" width=80 height=30 hover=over class=Lit
      box testId="double" width=80 height=20 gesture="tap(taps=2)" dblclick=twice
      box testId="menu" width=80 height=20 contextmenu=menu
      box testId="wheel" width=80 height=20 wheel=turned
      button "Off" testId="off" press=twice disabled=true
      button "Refuse" testId="refuse" press=refuse
      button "Go" testId="go" press=go
      box position="relative" width=100 height=30:
        button "Under" testId="under" press=twice width=100 height=30
        box testId="cover" position="absolute" inset=0
      box position="relative" width=100 height=30:
        button "Ghost" testId="ghost" press=twice width=100 height=30 pointer-events="none"
      row:
        button "Tip" testId="tip" interestfor="hint" aria-describedby="hint"
        text "Saves the note" id="hint" testId="hint" role="tooltip" popover="hint"
      list testId="feed" virtualized=true height=120 estimated-item-height=40:
        for id in range(200).map(i => `row-${i}`) key=id:
          row height=40:
            text id testId=id
      box height=2000
      button "Far" testId="far" press=twice
"##;

#[test]
#[ignore = "real browser pointer input"]
fn seeded_web_pointer_steps_reach_the_page() {
    let suite = r#"test "a point":
  tap "map" at 20 30
  expect text "seen" == "press 20,30 false false;"
  tap "map" at 20 300 // wrong: takes the pointer
test "held keys":
  tap "map" modifiers "Shift+Meta"
  expect text "seen" == "press 50,20 true true;"
  tap "map"
  expect text "seen" == "press 50,20 true true;press 50,20 false false;"
test "hover":
  remember screenshot "spot" at 10 10 size 8 8 as rest
  tap "spot" hover
  expect text "seen" == "hover true;"
  expect screenshot "spot" at 10 10 size 8 8 matches rest // wrong
test "a hover lasts until the pointer moves":
  tap "spot" hover
  clock +500
  expect text "seen" == "hover true;"
  tap "menu" hover
  expect text "seen" == "hover true;hover false;"
test "a hint":
  expect layout "hint" height >= 1 // wrong: no layout box
test "a hint after its delay":
  tap "tip" hover
  clock +400
  expect layout "hint" height >= 1
test "double":
  tap "double" dblclick
  expect text "seen" == "twice;"
  tap "off" dblclick // wrong: the control is disabled
test "context menu":
  tap "menu" contextmenu
  expect text "seen" == "menu;"
"#;
    check(
        &[
            ("app.json", MANIFEST.as_bytes()),
            ("app.contract", POINTER.as_bytes()),
        ],
        suite,
    );
}

/// A box covers the button that resets the stepper, so only the action can press it.
#[test]
#[ignore = "real browser accessibility tree"]
fn seeded_web_actions_run_by_the_name_that_the_browser_gives() {
    let app = r#"component App:
  state count = 3
  state locked = false
  state size = 1e308
  action adjust(key: string):
    if key == "ArrowUp":
      count = count + 1
  action reset:
    count = 1
  action lock:
    locked = !locked
  action refuse:
    size = size + size
  action start:
    focus("qty")
  view:
    column width=400:
      column role="spinbutton" tabindex=0 keydown=adjust id="qty" aria-label="Quantity" aria-valuenow=count aria-actions="reset broken" testId="qty":
        text `${count}` testId="count"
      box position="relative" width=100 height=40:
        button "Zero" id="reset" aria-label="Reset quantity" testId="reset" press=reset disabled=locked width=100 height=40
        box testId="cover" position="absolute" inset=0
      button "Break" id="broken" press=refuse
      button "Lock" press=lock testId="lock"
      button "Start" press=start testId="start"
      text `${size}`
"#;
    let suite = r#"test "reset":
  tap "start"
  type "qty" key "ArrowUp"
  expect text "count" == "4"
  tap "qty" action "Reset quantity"
  expect text "count" == "1"
  expect focused "qty"
test "the button itself":
  tap "reset" // wrong: cover
test "refusals":
  tap "qty" action "Break" expect refusal
  tap "lock"
  tap "qty" action "Reset quantity" expect refusal
  expect text "count" == "3"
  tap "qty" action "Reset quantity" // wrong: is disabled
test "another name":
  tap "qty" action "Zero" // wrong: It offers "Reset quantity", "Break"
test "a wrong name is no refusal":
  tap "lock" action "Zero" expect refusal // wrong: It offers none now
test "accepted":
  tap "qty" action "Reset quantity" expect refusal // wrong: accepted
test "refused":
  tap "qty" action "Break" // wrong: refused
"#;
    check(
        &[
            ("app.json", MANIFEST.as_bytes()),
            ("app.contract", app.as_bytes()),
        ],
        suite,
    );
}

#[test]
#[ignore = "real browser pointer input"]
fn seeded_web_wheel_and_scroll_steps_move_the_page() {
    let suite = r#"test "wheel":
  tap "wheel" wheel 3 40
  expect text "seen" == "wheel 3,40;"
test "wheel over a list":
  tap "feed" wheel 0 200
  expect layout "row-5" top == layout "feed" top within 0.5
test "a row by its key":
  expect tree missing "row-150"
  tap "feed" into "row-150"
  expect layout "row-150" bottom <= layout "feed" bottom
  expect layout "row-150" top >= layout "feed" top
  tap "feed" into "row-900" // wrong: a row with the key "row-900"
test "below the fold":
  tap "far" at 5 5 // wrong: `scroll`
test "scroll":
  scroll "far"
  tap "far" at 5 5
  expect text "seen" == "twice;"
test "history":
  tap "go"
  expect text "route" == "detail"
  tap "go" history -1
  expect text "route" == "home"
  tap "go" history 1
  expect text "route" == "detail"
  tap "go" history 1 // wrong: no such entry
test "a missing node":
  tap "nothing" hover // wrong: mounted test id
"#;
    check(
        &[
            ("app.json", MANIFEST.as_bytes()),
            ("app.contract", POINTER.as_bytes()),
        ],
        suite,
    );
}

#[test]
#[ignore = "real browser pointer input"]
fn seeded_web_into_finds_a_row_of_a_list_that_opens_later() {
    let app = r#"component App:
  state open = false
  action show:
    open = true
  view:
    column width=400:
      button "Show" testId="show" press=show
      if open:
        list testId="feed" virtualized=true height=120 estimated-item-height=40:
          for id in range(200).map(i => `row-${i}`) key=id:
            row height=40:
              text id testId=id
"#;
    let suite = r#"test "into":
  tap "show"
  tap "feed" into "row-150"
  expect layout "row-150" bottom <= layout "feed" bottom
"#;
    check(
        &[
            ("app.json", MANIFEST.as_bytes()),
            ("app.contract", app.as_bytes()),
        ],
        suite,
    );
}

#[test]
#[ignore = "real browser pointer input"]
fn seeded_web_pointer_steps_hit_what_the_browser_hits() {
    let suite = r#"test "covered":
  tap "under" hover // wrong: "cover" is in front
test "without pointer events":
  tap "ghost" at 5 5 // wrong: `pointer-events: none`
test "refusals":
  tap "refuse" expect refusal
  tap "off" expect refusal
  tap "off" contextmenu expect refusal
  tap "map" expect refusal // wrong: accepted
test "a refused double click":
  tap "refuse" dblclick // wrong: refused
"#;
    check(
        &[
            ("app.json", MANIFEST.as_bytes()),
            ("app.contract", POINTER.as_bytes()),
        ],
        suite,
    );
}

#[test]
#[ignore = "real browser keys and clipboard"]
fn seeded_web_keys_and_clipboard_reach_the_page() {
    let app = r#"component App:
  state seen = ""
  state draft = "tea"
  state locked = "kept"
  state size = 1e308
  mutation copied as shape number then show
  state copies = 0
  action down(k: string, e: KeyboardEvent):
    seen = seen + `down ${k} ${e.code} ${e.shiftKey};`
  action up(k: string):
    seen = seen + `up ${k};`
  action edit(value: string):
    draft = value
  action refuse(value: string):
    draft = value
    size = size + size
  action pasted(e: ClipboardEvent):
    seen = seen + `paste ${e.text};`
  action pressed(e: MouseEvent):
    seen = seen + `press ${e.shiftKey};`
  action ask:
    send copied = copyCount()
  action show:
    copies = match copied { case some(n) => n, case none => 0 }
  view:
    column width=400:
      text seen testId="seen" height=40
      text `${size} ${copies}` testId="size"
      box testId="game" tabindex=0 width=80 height=30 keydown=down keyup=up
      input value=draft input=edit paste=pasted aria-label="Draft" testId="draft"
      textarea value=draft input=edit aria-label="Long" testId="long"
      input value=draft input=refuse aria-label="Refuses" testId="refuses"
      input value=locked readonly=true aria-label="Locked" testId="locked"
      button "Press" press=pressed testId="press"
      button "Ask" press=ask testId="ask"
      box testId="hold" width=80 height=30 gesture="long-press(duration=0.5)" longpress=ask
"#;
    let module = r#"let copies = 0;
document.addEventListener("copy", () => copies++);
document.addEventListener("cut", () => copies += 10);
let since = Infinity;
document.addEventListener("keydown", event => { since = event.timeStamp; }, true);
document.addEventListener("keyup", event => { if (event.timeStamp - since > 190) copies += 100; }, true);
const times = new Set<number>();
document.addEventListener("pointermove", event => {
  if (event.buttons && times.add(Date.now()).size === 5) copies += 1000;
}, true);
export const copyCount = (): number => copies;
"#;
    let keys = r#"test "a key needs the focus":
  type "game" key "Escape" // wrong: does not have the focus
test "keys":
  tap "game" at 5 5
  type "game" key "ArrowLeft"
  type "game" key "j"
  expect text "seen" == "down ArrowLeft ArrowLeft false;up ArrowLeft;down j KeyJ false;up j;"
  type "game" key "Jump" // wrong: DOM key name
test "Enter outside a form":
  type "game" key "Enter" // wrong: does not have the focus
test "Enter on a box":
  tap "game" at 5 5
  type "game" key "Enter"
  expect text "seen" == "down Enter Enter false;up Enter;"
test "half a key":
  tap "game" at 5 5
  type "game" key "Shift" down
  tap "press" at 5 5
  expect text "seen" == "down Shift ShiftLeft true;press true;"
test "a key goes up":
  tap "game" at 5 5
  type "game" key "a" down
  expect text "seen" == "down a KeyA false;"
  type "game" key "a" up
  expect text "seen" == "down a KeyA false;up a;"
test "a held key":
  tap "game" at 5 5
  type "game" key " " for 200
  expect text "seen" == "down   Space false;up  ;"
test "a key is held in real time":
  tap "ask"
  tap "game" at 5 5
  type "game" key "a" for 200
  tap "ask"
  expect text "size" == "1e+308 100"
test "the clock moves with the pointer":
  tap "ask"
  tap "game" drag 40 0 mouse over 200
  tap "ask"
  expect text "size" == "1e+308 1000"
"#;
    let edits = r#"test "append":
  type "draft" " and bread" append
  expect text "draft" == "tea and bread"
  type "long" "!" append
  expect text "long" == "tea and bread!"
test "a refused edit":
  type "refuses" "x" expect refusal
  type "refuses" "x" append expect refusal
  type "locked" "x" expect refusal
  type "draft" "x" expect refusal // wrong: accepted
test "paste":
  type "draft" paste " with milk"
  expect text "seen" == "paste  with milk;"
  expect text "draft" == "tea with milk"
test "copy":
  tap "ask"
  type "draft" copy
  tap "ask"
  expect text "size" == "1e+308 1"
  expect text "draft" == "tea"
test "a timer in a drag gets its reply":
  type "draft" copy
  tap "hold" drag 0 0 mouse over 700
  expect text "size" == "1e+308 1001"
test "copy read text":
  tap "ask"
  type "size" copy
  tap "ask"
  expect text "size" == "1e+308 1"
test "paste at the end":
  type "long" paste "!"
  expect text "long" == "tea!"
test "cut":
  tap "ask"
  type "draft" cut
  expect text "draft" == ""
  tap "ask"
  expect text "size" == "1e+308 10"
"#;
    let run = |suite| {
        check(
            &[
                ("app.json", SOURCES.as_bytes()),
                ("app.contract", app.as_bytes()),
                ("app.ts", module.as_bytes()),
            ],
            suite,
        )
    };
    std::thread::scope(|scope| {
        scope.spawn(|| run(keys));
        run(edits);
    });
}

#[test]
#[ignore = "real browser file picker"]
fn seeded_web_pick_answers_the_file_picker() {
    let app = r#"component App:
  state got = ""
  action one(files: Picked[]):
    got = got + `one ${files.length} ${files.at(0)?.name ?? ""};`
  action many(files: Picked[]):
    got = got + `many ${files.length};`
  view:
    column width=400:
      text got testId="got" height=20
      input type="file" change=one aria-label="One" testId="one"
      input type="file" multiple=true change=many aria-label="Many" testId="many"
      input type="file" disabled=true change=one aria-label="Off" testId="off"
      box testId="box" width=80 height=20
"#;
    let suite = r#"test "pick":
  pick "one" "a.txt"
  expect text "got" == "one 1 a.txt;"
  pick "many" "a.txt" "app.json"
  expect text "got" == "one 1 a.txt;many 2;"
  pick "one" cancel
  expect text "got" == "one 1 a.txt;many 2;"
  pick "one" "a.txt" "app.json" // wrong: `multiple=true`
test "a disabled picker":
  pick "off" "a.txt" // wrong: disabled
test "no picker":
  pick "box" "a.txt" // wrong: opened no file picker
"#;
    check(
        &[
            ("app.json", SOURCES.as_bytes()),
            ("app.contract", app.as_bytes()),
            ("modules/web/index.mjs", PICKS.as_bytes()),
            ("a.txt", b"Tea"),
        ],
        suite,
    );
}

#[test]
#[ignore = "compares a browser publication with the hostless driver"]
fn seeded_web_burst_sends_every_input_before_a_reply() {
    let app = include_str!("../../../../session/tests/fixtures/burst/app.contract");
    let suite = r#"answer call "leave" with true
test "back to back":
  type "search" "abc"
  burst
    type "search" key "Escape"
    type "list" key "j"
  expect state selected == 1
  expect state copied == true
  expect focused "list"
test "no focus":
  burst
    type "list" key "j" // wrong
    type "search" key "Escape"
"#;
    let module = "export const leave = (): boolean => true;";
    only_the_wrong_lines_fail(MANIFEST, app, module, suite);
    // A handler that reads what the reply writes misses the second key.
    let stale = app.replace("&& current", "&& copied");
    let suite = suite.replace("selected == 1", "selected == 1 // wrong");
    only_the_wrong_lines_fail(MANIFEST, &stale, module, &suite);
}

#[test]
#[ignore = "real browser drags"]
fn seeded_web_drags_and_drops_reach_the_page() {
    let app = r#"component App:
  state seen = ""
  state order = ["a", "b", "c", "d"]
  state over = false
  state moves = 0
  action down(e: PointerEvent):
    seen = seen + `down ${e.pointerType} ${e.offsetX},${e.offsetY};`
  action move:
    moves = moves + 1
  action up(e: PointerEvent):
    seen = seen + `up ${e.offsetX},${e.offsetY};`
  action drop(item: string, before: string?):
    seen = seen + item + "/" + (match before { case some(b) => b, case none => "end" }) + ";"
  action held:
    seen = seen + "held;"
  action enter:
    over = true
  action leave:
    over = false
  action receive(e: DragEvent):
    over = false
    seen = seen + `drop ${e.files.length} ${e.types.join("+")};`
  view:
    column width=400:
      text seen testId="seen" height=20
      text `${moves > 3} ${over}` testId="facts"
      box testId="pad" width=200 height=100 touch-action="none" pointerdown=down pointermove=move pointerup=up
      box testId="long" width=200 height=20 gesture="long-press(duration=0.5)" longpress=held
      list id="rows" virtualized=true reorderdrop=drop height=160 estimated-item-height=40:
        for id in order key=id:
          row height=40 testId=`row-${id}`:
            column reorderFor="rows" touch-action="none" testId=id width=32 aria-label=id:
              text id
      column testId="inbox" width=200 height=40 dragenter=enter dragleave=leave drop=receive:
        text "Inbox"
      box testId="plain" width=200 height=20
      box testId="inert" width=200 height=20 inert=true
      link "Home" href="https://example.com/" testId="link"
      button "Go" testId="go" press=held
"#;
    let drags = r#"test "a mouse drag":
  tap "pad" drag 40 20 mouse from 10 10
  expect text "seen" == "down mouse 10,10;up 50,30;"
  expect text "facts" == "true false"
test "a finger":
  tap "pad" drag 40 20 from 10 10
  expect text "seen" == "down touch 10,10;up 50,30;"
test "several moves":
  tap "pad" drag 40 20 mouse from 10 10 over 60 then -20 0 hold 100
  expect text "seen" == "down mouse 10,10;up 30,30;"
test "a press before the move":
  tap "long" drag 0 0 mouse press 600
  expect text "seen" == "held;"
test "a slow move is no long press":
  tap "long" drag 100 0 mouse over 700
  expect text "seen" == ""
"#;
    let rows = r#"test "a row to another":
  tap "c" drag to "row-a" at 16 2 mouse
  expect text "seen" == "c/a;"
test "a row to the end by finger":
  tap "a" drag to "row-d" at 16 38 over 100
  expect text "seen" == "a/end;"
test "a missing end":
  tap "a" drag to "row-z" mouse // wrong: "row-z", which is not mounted
test "a link starts the browser's own drag":
  tap "link" drag to "inbox" mouse
  expect text "seen" == ""
  tap "pad" at 5 5
  expect text "seen" == "down mouse 5,5;up 5,5;"
"#;
    let drops = r#"test "files":
  tap "inbox" dragenter file "a.txt"
  expect text "facts" == "false true"
  tap "inbox" drop file "a.txt" file "app.json"
  expect text "facts" == "false false"
  expect text "seen" == "drop 2 Files;"
test "a drag that leaves":
  tap "inbox" dragenter file "a.txt"
  expect text "facts" == "false true"
  tap "plain" hover
  expect text "facts" == "false false"
test "a press after a drag":
  tap "inbox" dragenter file "a.txt"
  tap "go"
  expect text "facts" == "false false"
test "a declined offer":
  tap "inbox" drop text "Soup" url "https://example.com/" item "x-exact/card" "42" refused
  tap "plain" drop file "a.txt" refused
  tap "inbox" drop file "a.txt" refused // wrong: took the offer
test "a declined offer ends the drag before it":
  tap "inbox" dragenter file "a.txt"
  tap "inert" drop file "a.txt" refused
  expect text "facts" == "false false"
test "an offer nobody takes":
  tap "plain" drop file "a.txt" // wrong: does not take this offer
"#;
    let run = |suite: &str| {
        check(
            &[
                ("app.json", SOURCES.as_bytes()),
                ("app.contract", app.as_bytes()),
                ("modules/web/index.mjs", PICKS.as_bytes()),
                ("a.txt", b"Tea"),
            ],
            suite,
        )
    };
    std::thread::scope(|scope| {
        scope.spawn(|| run(drags));
        scope.spawn(|| run(rows));
        run(drops);
    });
}

#[test]
#[ignore = "real browser drags"]
fn seeded_web_drags_are_checked_before_the_pointer_lifts() {
    let app = r#"type Note = { text: string }
source save() -> Note:
  url "https://api.example.com/note"
  method "POST"
component App:
  state at = ""
  state lifted = false
  state note = ""
  state draft = ""
  state late = false
  mutation saved as shape Note then finish
  action down:
    send saved = save()
  action finish:
    note = match saved { case some(saved) => saved.text, case none => "" }
  action move(e: PointerEvent):
    at = `${e.offsetX},${e.offsetY}`
  action up:
    lifted = true
  action wait:
    late = true
  task waits when note != "" && !lifted:
    after(500, wait)
  view:
    column width=300:
      text at testId="at" height=20
      if lifted:
        text "Lifted" testId="lifted"
      box testId="pad" width=200 height=100 touch-action="none" pointerdown=down pointermove=move pointerup=up
      input bind=draft aria-label="Draft" testId="draft" height=30
      input type="checkbox" aria-label="Agree" testId="agree"
      box testId="talk" width=200 height=200 touch-action="none" pointermove=move pointerup=up
      box testId="below" width=200 height=200
"#;
    let suite = r#"answer fetch "https://api.example.com/note" with 200 {"text":"Tea"}
test "each move":
  tap "pad" drag 40 20 from 10 10 during "expect text \"at\" == \"50,30\"" "expect state note == \"Tea\"" "expect tree missing \"lifted\"" then -20 0
test "each move of a mouse":
  tap "pad" drag 40 20 mouse from 10 10 during "expect state at == \"50,30\"" then -20 0 during "expect state at == \"30,30\""
  expect tree has "lifted"
test "the clock moves under the finger":
  tap "pad" drag 40 20 from 10 10 during "expect state late == false" "clock +500" "expect state late == true"
test "a reply lands before the clock moves":
  tap "pad" drag 40 20 from 10 10 during "clock +500" "expect state late == true"
test "a held reply lands before the clock moves":
  before data
  tap "pad" drag 40 20 from 10 10 during "clock +500" "expect state late == true"
test "a wrong place":
  tap "pad" drag 40 20 from 10 10 during "expect state at == \"30,30\"" then -20 0 // wrong: got "50,30"
  expect state at == "30,30"
  expect tree missing "lifted" // wrong
test "into the keyboard":
  size 300x420
  type "draft" "Soup"
  tap "talk" drag 0 200 over 100 into keyboard during "expect state at == \"100,300\"" "expect state draft == \"Soup\""
  expect focused "draft"
  type "draft" " and bread" append
  expect text "draft" == "Soup and bread"
test "to a place under the keyboard":
  size 300x420
  tap "draft"
  tap "talk" drag to "below" into keyboard during "expect state at == \"100,300\""
  expect tree has "lifted"
test "to a place below the page":
  size 300x420
  tap "draft"
  tap "talk" drag to "below" // wrong: outside the viewport
test "no keyboard":
  tap "talk" drag 0 200 into keyboard // wrong: needs the focus in a text field
test "a checkbox opens no keyboard":
  tap "agree"
  tap "talk" drag 0 200 into keyboard // wrong: needs the focus in a text field
"#;
    check(
        &[
            ("app.json", super::MANIFEST.as_bytes()),
            ("app.contract", app.as_bytes()),
        ],
        suite,
    );
}

#[test]
#[ignore = "real browser pinches"]
fn seeded_web_pinches_use_two_fingers() {
    let app = r#"component App:
  mutation asked as shape string then show
  state fingers = ""
  state scale = 0
  action ask:
    send asked = touched()
  action show:
    fingers = match asked { case some(seen) => seen, case none => "" }
  action scaled(x: number, y: number, s: number, vx: number, vy: number, vs: number):
    scale = round(s * 100)
  view:
    column width=300:
      box testId="pad" width=200 height=100 touch-action="none"
      box testId="photo" width=200 height=100 gesture="photo-transform(min-scale=0.25, max-scale=8); pinch(min-delta=0); simultaneous(0, 1)" transformrelease=scaled
      scroll testId="port" width=300 height=100 -exact-max-zoom=4:
        box testId="sheet" width=300 height=100
      button "Ask" press=ask testId="ask"
      box testId="dot" width=3 height=3
      box testId="tall" width=3 height=80 gesture="photo-transform(min-scale=0.25, max-scale=8); pinch(min-delta=0); simultaneous(0, 1)" transformrelease=scaled
      column width=200 height=40 position="relative":
        box testId="under" width=200 height=40
        box testId="cover" position="absolute" left=130 top=0 width=70 height=40
      button "Off" testId="off" disabled=true width=100 height=40
"#;
    let module = r#"let seen: number[] = [];
for (const type of ["touchstart", "touchend"])
  document.addEventListener(type, event => { seen.push((event as TouchEvent).touches.length); }, true);
export const touched = (): string => seen.join(" ");
"#;
    let suite = r#"test "two fingers":
  tap "ask"
  tap "pad" pinch 2
  tap "ask"
  expect state fingers == "1 2 1 0"
test "spread":
  tap "photo" pinch 2
  expect state scale == 200
test "together":
  tap "photo" pinch 0.5 at 60 50
  expect state scale == 50
test "the content of a scroll grows":
  tap "port" pinch 2
  expect layout "sheet" width >= 590
  expect layout "sheet" width <= 610
test "a wrong scale":
  tap "photo" pinch 3
  expect state scale == 200 // wrong: 300
test "one above the other":
  tap "tall" pinch 2
  expect state scale == 200
test "a covered finger":
  tap "under" pinch 2 // wrong: another element takes one of the two fingers
test "no room":
  tap "dot" pinch 2 // wrong: no room
test "disabled":
  tap "off" pinch 2 expect refusal
  tap "off" pinch 2 // wrong: disabled
"#;
    check(
        &[
            ("app.json", SOURCES.as_bytes()),
            ("app.contract", app.as_bytes()),
            ("app.ts", module.as_bytes()),
        ],
        suite,
    );
}

/// Both runs read the rows that a virtualized list builds as they come into view, and choose the
/// same option of a `select`.
#[test]
#[ignore = "starts a browser"]
fn seeded_a_list_and_a_select_answer_as_in_a_hostless_test() {
    const APP: &str = r##"component App:
  state shape = "line"
  state log = ""
  derive many = range(200)
  action previewed(v: string):
    log = `${log}input ${v};`
  action chosen(v: string):
    shape = v
    log = `${log}change ${v};`
  view:
    column:
      list virtualized=true height=100 estimated-item-height=20:
        for n in many key=n:
          row height=20:
            text `row ${n}` testId=`row-${n}`
      select testId="shape" aria-label="Shape" value=shape input=previewed change=chosen:
        option "Line" value="line"
        option " Two  rows "
        option "Vee" value="vee" disabled=true
      text log testId="log"
"##;
    let suite = r#"test "reads a row":
  expect text "row-1" == "row 1"
  expect text "row-1" == "row 2" // wrong: "row 1"
test "chooses":
  type "shape" "Two rows"
  type "shape" "Two rows"
  expect text "log" == "input Two rows;change Two rows;"
test "refuses a disabled option":
  type "shape" "vee" // wrong: a `select` takes the value of an enabled `option`
"#;
    let files: super::super::Files = &[
        ("app.contract", APP.as_bytes()),
        ("app.json", MANIFEST.as_bytes()),
    ];
    check(files, suite);
    let mut files = files.to_vec();
    files.push(("app.test.contract", suite.as_bytes()));
    let (out, _) = run("exact test", &files);
    let failed: Vec<_> = out.findings.iter().map(|f| f.message.as_str()).collect();
    assert_eq!(failed.len(), 2, "{failed:#?}");
}

/// A `change` task is a timer that is due at once, so replies alone do not run it.
#[test]
#[ignore = "starts a browser"]
fn seeded_a_change_task_waits_for_clock_settle() {
    const APP: &str = r##"component App:
  state key = "a"
  state runs = 0
  task follow key=key:
    change(ran)
  action ran:
    runs = runs + 1
  action pick:
    key = key + "x"
  view:
    column:
      button "Pick" press=pick testId="pick"
      text `${runs}` testId="runs"
"##;
    let suite = r#"test "a change task":
  clock settle
  expect text "runs" == "1"
  tap "pick"
  clock data
  expect text "runs" == "2" // wrong: "1"
test "after settling":
  clock settle
  tap "pick"
  clock settle
  expect text "runs" == "2"
"#;
    only_the_wrong_lines_fail(MANIFEST, APP, "", suite);
}

/// Such a field cancels the browser's edit and makes its own.
#[test]
#[ignore = "launches a browser"]
fn a_field_with_atoms_takes_what_a_step_types() {
    let app = br#"atom mention link="ref:"

component App:
  state draft = ""
  action edited(value: string):
    draft = value
  view:
    column:
      textarea id="note" value=draft input=edited markup="markdown" atoms="mention" aria-label="Note" testId="note"
      textarea id="own" markup="markdown" atoms="mention" aria-label="Own" testId="own"
"#;
    let suite = r#"test "a note is typed" on web:
  size 390x844
  type "note" "Hello"
  expect state draft == "Hello"
  expect text "note" == "Hello"
  type "note" " **you** [Ada](ref:1)" append
  expect state draft == "Hello **you** [Ada](ref:1)"
  type "own" "Its own text"
  expect text "own" == "Its own text"
  expect text "own" == "x" // wrong
  type "note" "Bye"
  expect state draft == "Bye"
  type "note" ""
  expect state draft == ""
  expect state draft == "x" // wrong
"#;
    let files: super::super::Files = &[
        (
            "app.json",
            br#"{"app":{"id":"example.test","name":"Test"}}"#,
        ),
        ("app.contract", app),
        ("app.test.contract", suite.as_bytes()),
    ];
    let (out, _) = run("exact test web", files);
    let lines: Vec<_> = (out.findings.iter())
        .map(|f| (f.id.as_str(), f.range.as_ref().unwrap().line))
        .collect();
    assert_eq!(lines, super::wrong_lines(suite), "{:#?}", out.findings);
}

/// The editor's own `input` stands for a trusted edit only while the browser reports that edit.
#[test]
#[ignore = "launches a browser"]
fn an_input_that_a_script_sends_to_a_field_with_atoms_is_no_edit() {
    let app = br#"atom mention link="ref:"
type Seen = { trusted: string }

component App:
  state reads = 0
  state full = "Hello"
  resource seen = sendInput(reads) as shape Seen
  action read:
    reads = reads + 1
  action edited(value: string):
    full = value
  view:
    column:
      textarea id="note" markup="markdown" atoms="mention" aria-label="Note" testId="note"
      textarea id="full" value=full input=edited maxlength=3 markup="markdown" atoms="mention" aria-label="Full" testId="full"
      button "Send" press=read testId="send"
      text seen.trusted testId="trusted"
"#;
    let module = br#"
const input = (id: string) =>
  document.querySelector(`[data-testid="${id}"]`)!.dispatchEvent(new InputEvent('input', { bubbles: true }));
addEventListener('beforeinput', event => {
  if ((event.target as HTMLElement).dataset.testid === 'full') setTimeout(() => input('full'), 0);
});
export const sendInput = async (reads: number): Promise<{ trusted: string }> => {
  const last = () => String((document.body as any).sessionHost.frame().input.input?.trusted);
  if (!reads) return { trusted: 'none' };
  const typed = last();
  input('note');
  return { trusted: typed + ', then ' + last() };
};
"#;
    let suite = br#"test "after an edit" on web:
  size 390x844
  type "note" "Hello"
  tap "send"
  expect text "trusted" == "true, then false"
test "after an edit that the length limit refuses" on web:
  size 390x844
  type "full" "Hello"
"#;
    let files: super::super::Files = &[
        (
            "app.json",
            br#"{"app":{"id":"example.test","name":"Test"},"modules":["app-sources"]}"#,
        ),
        ("app.contract", app),
        ("app.ts", module),
        ("app.test.contract", suite),
    ];
    let (out, _) = run("exact test web", files);
    let [refused] = &out.findings[..] else {
        panic!("{:#?}", out.findings)
    };
    assert_eq!(refused.range.as_ref().unwrap().line, 8, "{refused:?}");
    assert!(refused.message.contains("no trusted edit"), "{refused:?}");
}
