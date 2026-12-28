//! What a message tells the author to write compiles, without a second message.

fn warnings(source: &str) -> Vec<String> {
    let (result, warnings) = contract::compile_warned(source);
    result.unwrap_or_else(|e| panic!("{e}\n{source}"));
    let bound = |w: &contract::CompileError| w.id == "lower-termination-bound";
    warnings
        .into_iter()
        .filter(bound)
        .map(|w| w.message)
        .collect()
}

#[test]
fn ending_the_text_where_the_warning_says_is_enough_to_split_it() {
    let app = |rows: &str, text: &str| {
        format!(
            r#"type Entry = {{ id: string, detail: string }}
component App:
  state log: Entry[{rows}] = []
  state tag = "note"
  derive counts = log.map(e => e.detail.slice(tag.length + 3){text}.split(" ").length)
  view:
    text counts.length.toString()
"#
        )
    };
    // The rows are bounded, so only the text needs an end, and one that fits the rows.
    for (rows, end) in [("50", 1024), ("200", 256), ("800", 64)] {
        let [message] = &warnings(&app(rows, ""))[..] else {
            panic!("{rows}");
        };
        let edit = format!(".slice(0, {end})");
        let advice = format!("for example `text{edit}.split(separator)`.");
        assert!(message.ends_with(&advice), "{rows}: {message}");
        assert_eq!(warnings(&app(rows, &edit)), [""; 0], "{rows}");
    }
    // An open list needs its own cap, and the end fits the list size that the warning shows.
    let [message] = &warnings(&app("", ""))[..] else {
        panic!("open list");
    };
    for advice in ["text.slice(0, 64).split(separator)", "Item[256]"] {
        assert!(message.contains(advice), "{message}");
    }
    assert_eq!(warnings(&app("256", ".slice(0, 64)")), [""; 0]);
}

#[test]
fn a_text_with_an_end_keeps_it_through_replace_case_and_a_shortcut() {
    let app = |text: &str, key: &str| {
        format!(
            r#"type Tool = {{ id: string, key: string }}
component App:
  state log = ""
  state tool = "place"
  state at = 0
  derive words = {text}.split(" ").length
  action pick(id: string):
    tool = id
  view:
    column:
      text `${{words}}`
      for t in [Tool(id="place", key="P"), Tool(id="brush", key="Mod+B")] key=t.id:
        button t.id press=pick(t.id) aria-keyshortcuts={key}
"#
        )
    };
    for text in [
        "log.slice(0, 1024).toLowerCase()",
        "log.slice(0, 1024).toUpperCase()",
        "log.slice(0, 1024).replaceAll(\"/\", \" \").replaceAll(\":\", \" \")",
        "log.slice(0, 1024).replaceAll(\"/\", \" and \")",
        "`${at} ${log.slice(0, 1024)}`",
    ] {
        assert_eq!(warnings(&app(text, "t.key")), [""; 0], "{text}");
    }
    // An empty pattern puts the replacement beside every character, and an open text has no end.
    for text in [
        "log.slice(0, 1024).replaceAll(\"\", log.slice(0, 1024))",
        "log.replaceAll(\"/\", \" \")",
        "log.toLowerCase()",
        "log.slice(0, 1024).replaceAll(\"/\", log)",
    ] {
        assert_eq!(warnings(&app(text, "t.key")).len(), 1, "{text}");
    }
}

#[test]
fn a_declared_maximum_holds_beside_a_written_out_fallback() {
    let app = |entries: &str| {
        format!(
            r#"type Clue = {{ id: string, cells: number[15] }}
type Puzzle = {{ id: string, entries: {entries} }}
source puzzles() -> Puzzle[60]:
  url "https://puzzles.example/all"
component App:
  resource all = puzzles() as shape Puzzle[60] else empty()
  state id = ""
  derive puzzle = all.find(p => p.id == id) ?? Puzzle(id="", entries=[])
  derive cells = sum(puzzle.entries.map(c => c.cells.length))
  derive found = puzzle.entries.filter(c => c.cells.some(n => n == cells)).length
  action open:
    id = "a"
  view:
    button `${{found}}` press=open
"#
        )
    };
    assert_eq!(warnings(&app("Clue[90]")), [""; 0]);
    let open = warnings(&app("Clue[]"));
    assert!(
        !open.is_empty() && open.iter().all(|w| w.contains("The reply to `all`")),
        "{open:#?}"
    );
}

#[test]
fn a_queue_or_a_task_replaces_a_then_that_sends_its_own_mutation() {
    let app = |mutation: &str, body: &str| {
        format!(
            r#"type Reply = {{ id: string }}
source save(text: string) -> Reply:
  url "https://notes.example/save"
  method "POST"
  body json
component App:
  state waiting: string[20] = []
  mutation {mutation}
{body}
  view:
    button `Save (${{waiting.length}})` press=add
"#
        )
    };
    let next = "  action add:
    waiting = waiting.concat([\"note\"]).slice(-20)
    if !pending(saved):
      send saved = save(\"note\")
  action next:
    let rest = waiting.slice(1)
    waiting = rest
    match rest.at(0):
      case some(text):
        send saved = save(text)
      case none:
        waiting = []";
    let refusal = |mutation: &str| {
        let error = contract::compile(&app(mutation, next)).unwrap_err();
        assert_eq!(error.id, "analyze-then-self-send");
        error.message
    };
    let task = "To repeat while a condition holds, take `next` out of `then` and run it from a root task: \
                `task NAME when COND:`, with `every(1000, next)` on the next indented line";
    assert_eq!(
        refusal("saved as shape Reply then next"),
        format!("`next` cannot send `saved`: `then next` at line 8 runs it when `saved` answers. To send several writes in order, declare `mutation saved … queue then next` and send each write from the action that makes it. The next one goes out when the one before it answers. {task}")
    );
    assert_eq!(
        refusal("saved as shape Reply queue then next"),
        format!("`next` cannot send `saved`: `then next` at line 8 runs it when `saved` answers. `saved` is a `queue`, so send each write from the action that makes it. The next one goes out when the one before it answers. {task}")
    );
    let queued = "  action add:
    waiting = waiting.concat([\"note\"]).slice(-20)
    send saved = save(\"note\")
  action next:
    waiting = waiting.slice(1)";
    contract::compile(&app("saved as shape Reply queue then next", queued)).unwrap();
    let repeated = format!(
        "{next}\n  task drain when waiting.length > 0 && !pending(saved):\n    every(1000, next)"
    );
    contract::compile(&app("saved as shape Reply", &repeated)).unwrap();
}

#[test]
fn a_read_after_an_assignment_in_another_action_says_what_to_pass() {
    let app = |visit: &str, watch: &str, extra: &str| {
        format!(
            r#"component App:
  state section = "home"
  state trail: string[20] = []
  derive open = section != "home"
{visit}
{watch}
{extra}  view:
    button "Watch" press=watch("a")
"#
        )
    };
    let refusal = |source: &str| {
        let error = contract::compile(source).unwrap_err();
        assert_eq!(error.id, "analyze-read-after-assign");
        (error.span.line, error.message)
    };
    let compiles = |source: String| {
        contract::compile(&source).unwrap_or_else(|e| panic!("{e}\n{source}"));
    };

    // The read is two calls below the assignment.
    let place = "  action openPlace(id: string):\n    visit(id)\n";
    let visit = "  action visit(id: string):\n    trail = trail.concat([section, id]).slice(-20)";
    let watch = "  action watch(id: string):\n    section = \"waiting\"\n    openPlace(id)";
    assert_eq!(
        refusal(&app(visit, watch, place)),
        (6, "`section` is read here through action `openPlace` → action `visit` after action `watch` assigns it at line 8. Every read sees the value from before the action. For the new value, write `let next = …` and `section = next` in `watch`, pass `next` to `openPlace` → `visit` as an argument and read the argument here. For the old value, write `let was = section` at the start of `watch`, pass `was` the same way and read the argument here.".to_owned())
    );
    let place = "  action openPlace(id: string, from: string):\n    visit(id, from)\n";
    let visit = "  action visit(id: string, from: string):\n    trail = trail.concat([from, id]).slice(-20)";
    for watch in [
        "    let next = \"waiting\"\n    section = next\n    openPlace(id, next)",
        "    let was = section\n    section = \"waiting\"\n    openPlace(id, was)",
    ] {
        compiles(app(
            visit,
            &format!("  action watch(id: string):\n{watch}"),
            place,
        ));
    }

    // The read is through a derive.
    let visit = "  action visit:\n    if open:\n      trail = []";
    let watch = "  action watch(id: string):\n    section = id\n    visit()";
    assert_eq!(
        refusal(&app(visit, watch, "")),
        (6, "`section` is read here through action `visit` → derive `open` after action `watch` assigns it at line 9. Every read sees the value from before the action. For the new value, write `let next = …` and `section = next` in `watch`, pass `next` to `visit` as an argument and compute `open` from the argument here. For the old value, write `let was = open` at the start of `watch`, pass `was` the same way and read the argument here.".to_owned())
    );
    compiles(app(
        "  action visit(next: string):\n    if next != \"home\":\n      trail = []",
        "  action watch(id: string):\n    let next = id\n    section = next\n    visit(next)",
        "",
    ));
    compiles(app(
        "  action visit(was: bool):\n    if was:\n      trail = []",
        "  action watch(id: string):\n    let was = open\n    section = id\n    visit(was)",
        "",
    ));

    // The called action assigns, and its caller reads.
    let visit = "  action visit(id: string):\n    section = id.trim()";
    let watch = "  action watch(id: string):\n    visit(id)\n    trail = [section]";
    assert_eq!(
        refusal(&app(visit, watch, "")),
        (9, "`section` is read here after action `visit` assigns it at line 6. Every read sees the value from before the action. For the new value, write `let next = …` in `watch` before it calls `visit`, pass `next` to `visit` for `section = next`, and read `next` here. For the old value, write `let was = section` at the start of `watch` and read `was` here.".to_owned())
    );
    compiles(app(
        "  action visit(next: string):\n    section = next",
        "  action watch(id: string):\n    let next = id.trim()\n    visit(next)\n    trail = [next]",
        "",
    ));
    compiles(app(
        visit,
        "  action watch(id: string):\n    let was = section\n    visit(id)\n    trail = [was]",
        "",
    ));

    // One branch assigns, and a line after the branch reads.
    let watch = "  action watch(id: string):\n    if id != \"\":\n      section = id\n    trail = [section]";
    let (_, message) = refusal(&app("", watch, ""));
    assert!(message.contains("write `let next = COND ? … : section` and `section = next` in `watch` above the branch, and read `next` here."), "{message}");
    compiles(app(
        "",
        "  action watch(id: string):\n    let next = id != \"\" ? id : section\n    section = next\n    trail = [next]",
        "",
    ));
}

#[test]
fn a_style_with_parameters_in_class_is_sent_to_style() {
    let app = |choice: &str| {
        format!("style Chip(on: bool):\n  opacity=(on ? 1 : 0.5)\ncomponent App:\n  state active = true\n  view:\n    text \"All\" {choice}\n")
    };
    let error = contract::compile(&app("class=Chip(active)")).unwrap_err();
    assert_eq!(error.id, "type-class-name");
    let advice = "style=[Chip(active)]";
    assert!(error.message.contains(advice), "{}", error.message);
    contract::compile(&app(advice)).unwrap();
}

#[test]
fn a_query_parameter_is_read_as_the_message_writes_it() {
    let app = |read: &str| {
        format!(
            r#"routes nav:
  home "/"
  line "/line/:id"

component App:
  derive entry = top(nav)
  derive line = top(nav).params.id
  view:
    column:
      text line
      text ({read})
      for e in stack(nav) key=e.id:
        text e.url
"#
        )
    };
    for (entry, name) in [("top(nav)", "at"), ("entry", "ids")] {
        let refused = contract::compile(&app(&format!("{entry}.params.{name}"))).unwrap_err();
        assert_eq!(refused.id, "type-unknown-field");
        let advice = format!("searchParam({entry}, \"{name}\")");
        let message = &refused.message;
        assert!(
            message.starts_with(&format!(
                "`Params` has no field `{name}`; available fields: `id`"
            )),
            "{message}"
        );
        assert!(
            message.ends_with(&format!("(for a query parameter, write `{advice}`)")),
            "{message}"
        );
        contract::compile(&app(&advice)).unwrap();
    }
    // An app without routes can have a type of that name.
    let own = "type Params = { id: string }\ntype Entry = { params: Params }\ncomponent App:\n  state entry = Entry(params=Params(id=\"a\"))\n  view:\n    text entry.params.at\n";
    let refused = contract::compile(own).unwrap_err();
    assert_eq!(
        refused.message,
        "`Params` has no field `at`; available fields: `id`"
    );
}
