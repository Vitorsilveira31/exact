//! Where the page keeps the value of a persisted state.
use crate::regressions_tests::fixture;

/// The key prefix of the persisted states on the page that `source` publishes.
fn prefix(source: &str) -> String {
    let (_temp, request) = fixture(source);
    let site = crate::prepare(&request).unwrap();
    let html = std::str::from_utf8(&site.files["index.html"]).unwrap();
    let (_, rest) = html.split_once("PERSIST_PRE=").unwrap();
    rest.split_once(',').unwrap().0.to_owned()
}

const GAMES: &str = r#"type Cell = {
  letter: string,
  by: option<string>,
}
component App:
  state cells: Cell[2] = [] persist
  state last: option<Cell> = none persist
  action play:
    let cell = Cell(letter="a", by=some("b"))
    cells = cells.concat([cell]).slice(0, 2)
    last = some(cell)
  view:
    column:
      text `${cells.length} ${last?.letter ?? ""}`
      button "Play" press=play
"#;

/// Run `check` beside the persistence helpers of the page that `source` publishes, on a
/// device store that holds `kept`. `settings` goes in its `app.json`. Returns what
/// it prints.
fn on_page(source: &str, settings: &str, kept: &str, check: &str) -> String {
    let (_temp, request) = fixture(source);
    let app = format!(r#"{{"app":{{"id":"dev.exact.test","name":"Test"}}{settings}}}"#);
    std::fs::write(request.app.join("app.json"), app).unwrap();
    let site = crate::prepare(&request).unwrap();
    let html = std::str::from_utf8(&site.files["index.html"]).unwrap();
    let start = html.find("const PERSIST_").unwrap();
    let helpers = &html[start..start + html[start..].find("let s0=").unwrap()];
    let script = format!(
        "const store=new Map({kept});globalThis.addEventListener=()=>{{}};\
         globalThis.localStorage={{getItem:k=>store.get(k)??null,setItem:(k,v)=>store.set(k,v),removeItem:k=>store.delete(k)}};\
         let browserCommands=[];\
         let slots=[];const read=()=>slots;{helpers}\n{check}"
    );
    String::from_utf8(crate::tests::run_js(&script))
        .unwrap()
        .trim()
        .to_owned()
}

#[test]
fn a_page_reads_kept_records_only_under_the_same_fields() {
    let kept = on_page(
        GAMES,
        "",
        "[]",
        "persistHydrate(0,[]);persistHydrate(1,null);\
         slots=[[['a','b'],['c',null]],['a','b']];persistSave();\
         console.log(JSON.stringify([...store]))",
    );
    let read = "console.log(JSON.stringify([persistHydrate(0,[]),persistHydrate(1,null)]))";
    assert_eq!(
        on_page(GAMES, "", &kept, read),
        r#"[[["a","b"],["c",null]],["a","b"]]"#
    );
    let renamed = GAMES.replace("letter", "mark");
    let shorter = GAMES.replace("Cell[2] = []", "Cell[1] = []");
    assert_eq!(on_page(&renamed, "", &kept, read), "[[],null]");
    assert_eq!(on_page(&shorter, "", &kept, read), r#"[[],["a","b"]]"#);
}

#[test]
fn a_shared_setting_keeps_its_records_fields_through_an_import_and_a_binding() {
    let key = "exact:persist:v1:dev.exact.test:last";
    let kept = format!(r#"[["{key}","[\"?{{letter:s,by:?s,}}\",[\"a\",null]]"]]"#);
    let settings = format!(
        r#","web_settings":{{"version":1,"slots":{{"last":{{"from":[{{"key":"{key}"}}]}}}}}}"#
    );
    let bound = GAMES.replace(
        "      button \"Play\" press=play\n",
        "      button \"Play\" press=play\n      Edit(bind=last)\ncomponent Edit(shown: option<Cell>, setShown: action(option<Cell>)):\n  bind shown = setShown\n  view:\n    button \"Clear\" press=setShown(none)\n",
    );
    // The page imports the record, then keeps an edit under the shared key. The next
    // page reads that edit.
    let edit = "const first=persistHydrate(1,null);slots=[[],['z','b']];persistSave();\
                console.log(JSON.stringify([first,persistHydrate(1,null),store.get(PERSIST_SLOTS[1][1])]))";
    assert_eq!(
        on_page(&bound, &settings, &kept, edit),
        r#"[["a",null],["z","b"],"[\"?{letter:s,by:?s,}\",[\"z\",\"b\"]]"]"#
    );
    let renamed = bound.replace("letter", "mark");
    let read = "console.log(JSON.stringify(persistHydrate(1,null)))";
    assert_eq!(on_page(&renamed, &settings, &kept, read), "null");
}

#[test]
fn a_publication_reads_what_the_one_before_it_kept() {
    let before = r#"component App:
  state token = "" persist
  action sign:
    token = "t"
  view:
    button "Sign in" press=sign
"#;
    let after = before.replace("Sign in", "Continue");
    for source in [before, &after] {
        assert_eq!(prefix(source), r#""exact:persist:v1:dev.exact.test:""#);
    }
}

#[test]
fn a_page_says_once_that_a_value_was_not_saved_and_keeps_the_last_one() {
    let source = "component App:\n  state note = \"\" persist\n  action edit(v: string):\n    note = v\n  view:\n    input value=note input=edit aria-label=\"Note\"\n";
    let check = "const said=[];console.warn=m=>said.push(m);persistHydrate(0,'');\
                 const put=v=>{slots=[v];persistSave();return store.get(PERSIST_SLOTS[0][1])};\
                 const kept=[put('a'),put('x'.repeat(65535)),put('x'.repeat(65536)),put('b')];\
                 localStorage.setItem=()=>{throw Error('full')};put('c');put('d');\
                 console.log(JSON.stringify([kept,said]))";
    let key = "exact:persist:v1:dev.exact.test:note was not saved. The next start reads the last saved value.";
    assert_eq!(
        on_page(source, "", "[]", check),
        format!(
            r#"[["\"a\"","\"a\"","\"a\"","\"b\""],["{key} Keep its JSON within 64 KiB.","{key} Error: full"]]"#
        )
    );
}

#[test]
fn a_page_says_why_it_did_not_read_a_kept_value_and_shows_nothing_of_it() {
    let read = "const said=[];console.warn=m=>said.push(m);\
                console.log(JSON.stringify([persistHydrate(0,[]),persistHydrate(1,null),said]))";
    let key = "exact:persist:v1:dev.exact.test:last";
    let kept = |text: &str| format!("[[{key:?},{text:?}]]");
    let why = format!("{key} was not read, so the state starts from its declared value.");
    let other = r#"["?{letter:s,by:?s,seen:n,}",["Private",null,1]]"#;
    for text in [other, "Private"] {
        assert_eq!(
            on_page(GAMES, "", &kept(text), read),
            format!(
                r#"[[],null,["{why} What was saved is too long or does not fit the state's type."]]"#
            )
        );
    }
    assert_eq!(on_page(GAMES, "", "[]", read), "[[],null,[]]");
    let blocked = format!("localStorage.getItem=()=>{{throw Error('blocked')}};{read}");
    let said = on_page(GAMES, "", "[]", &blocked);
    assert!(said.contains(&format!("{why} Error: blocked")), "{said}");
}

/// A page that runs `reset`, whose `units` keeps `"F"` from an earlier visit.
const RESET: &str = r#"component App:
  state units = "C" persist
  action choose:
    units = "F"
  action reset:
    forget units
  view:
    column:
      button units press=choose
      button "Reset" press=reset
"#;

/// What the page does with the command of a turn that forgot slot 0 and left `value` in it.
fn forgets(value: &str) -> String {
    format!(
        "persistHydrate(0,'C');slots=[persistForget(0,'C')];slots=[{value}];persistSave();\
         const during=[...store];const [[run,...args]]=browserCommands;browserCommands=null;\
         run(...args);persistSave();"
    )
}

#[test]
fn a_forgotten_value_leaves_the_store_once_its_turn_stands() {
    let key = "exact:persist:v1:dev.exact.test:units";
    let kept = format!(r#"[["{key}","\"F\""]]"#);
    let said = "console.log(JSON.stringify([during,[...store]]))";
    let run = |value: &str| on_page(RESET, "", &kept, &(forgets(value) + said));
    // Until then the store keeps the earlier choice, which a refused turn leaves there.
    assert_eq!(run("'C'"), format!("[{kept},[]]"));
    // A later assignment in the turn is a choice.
    let chosen = kept.replace("F", "K");
    assert_eq!(run("'K'"), format!("[{kept},{chosen}]"));
}

#[test]
fn a_value_the_browser_does_not_remove_gives_way_to_the_shown_one_on_the_next_turn() {
    let key = "exact:persist:v1:dev.exact.test:units";
    let kept = format!(r#"[["{key}","\"F\""]]"#);
    let refuse = "const remove=localStorage.removeItem;console.warn=()=>{};\
                  localStorage.removeItem=()=>{localStorage.removeItem=remove;throw Error('blocked')};";
    // `forgets` ends with a turn that changes nothing.
    let said = on_page(
        RESET,
        "",
        &kept,
        &format!(
            "{refuse}{}console.log(JSON.stringify([...store]))",
            forgets("'C'")
        ),
    );
    assert_eq!(said, kept.replace('F', "C"));
}

#[test]
fn a_forgotten_setting_does_not_import_its_older_key_again() {
    let settings =
        r#","web_settings":{"version":1,"slots":{"units":{"from":[{"key":"old-units"}]}}}"#;
    let after = "store.set('old-units','\"F\"');\
                 console.log(JSON.stringify([persistHydrate(0,'C'),store.has(PERSIST_SLOTS[0][1])]))";
    let imported = format!("console.log(persistHydrate(0,'C'));{after}");
    let old = r#"[["old-units","\"F\""]]"#;
    assert_eq!(on_page(RESET, settings, old, &imported), "F\n[\"F\",false]");
    assert_eq!(
        on_page(RESET, settings, old, &(forgets("'C'") + after)),
        r#"["C",false]"#
    );
}

#[test]
fn a_page_without_forget_carries_none_of_it() {
    let page = |source: &str| {
        let (_temp, request) = fixture(source);
        let site = crate::prepare(&request).unwrap();
        String::from_utf8(site.files["index.html"].clone()).unwrap()
    };
    let assigned = RESET.replace("forget units", "units = \"C\"");
    assert!(page(RESET).contains("persistForget"));
    for name in ["persistForget", "persistRemove"] {
        assert!(!page(&assigned).contains(name), "{name}");
    }
}
