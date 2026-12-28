use super::*;
use crate::tests::Measured;
use exact_plan::Value;

fn read(session: &mut Session, names: &str) -> Result<String, i32> {
    let (mut text, mut size) = (std::ptr::null(), 0);
    let raw = std::ptr::from_mut(session).cast();
    let answer = unsafe {
        exact_session_widget_values(
            raw,
            names.as_ptr(),
            names.len(),
            &raw mut text,
            &raw mut size,
        )
    };
    if answer < 1 {
        return Err(answer);
    }
    let text = unsafe { std::slice::from_raw_parts(text, size) };
    Ok(String::from_utf8(text.to_vec()).unwrap())
}

#[test]
fn a_value_waits_for_its_resources_and_is_a_line_for_each_date() {
    let empty = "Entry(date=1, props=Props(title=\"\", at=none))";
    let long = [empty; 101].join(", ");
    let source = r#"type Props = { title: string, at: number? }
type Entry = { date: number, props: Props }
component App:
  state title = "Tea \"1\"\nand 2"
  state cleared: Entry[] = []
  resource feed = exactFetch("https://example.com/entries.json") as shape Entry[]
  resource clock = exactTime()
  derive next = [Entry(date=2, props=Props(title=title, at=none)), Entry(date=1, props=Props(title="", at=some(3)))]
  derive long = [LONG]
  derive wide = [Entry(date=1, props=Props(title="WIDE", at=none))]
  view:
    text "{feed.length} {clock.firstDayOfWeek} {next.length} {long.length} {wide.length} {cleared.length}"
"#;
    let source = source
        .replace("LONG", &long)
        .replace("WIDE", &"w".repeat(exact_plan_observe::PERSIST_LIMIT));
    let plan = contract::compile(&source).unwrap().encode();
    let mut session =
        Session::boot::<false>(&plan, 906, 390., 700., 17., Box::new(Measured)).unwrap();
    assert!(session.open("/"), "{}", session.error);
    let shape = r#"["{title:s,at:?n,}","#;
    let expected = format!("1 {shape}[\"\",3]]\n2 {shape}[\"Tea \\\"1\\\"\\nand 2\",null]]\n");
    assert_eq!(read(&mut session, "next\0clock"), Ok(expected));
    assert_eq!(read(&mut session, "next\0feed"), Err(0));
    assert_eq!(read(&mut session, "feed\0feed"), Err(0));
    assert_eq!(read(&mut session, "long"), Err(-1));
    assert_eq!(read(&mut session, "wide"), Err(-1));
    assert_eq!(read(&mut session, "cleared"), Ok(String::new()));
}

#[test]
fn rows_are_json_with_one_for_each_id() {
    let source = r#"type City = { id: string, title: string, description: string?, within: string? }
component App:
  state emptyCities: City[] = []
  derive cities = [
    City(id="oslo", title="Oslo", description=some("Now 4°"), within=some("no")),
    City(id="a\u0000b", title="Invalid", description=none, within=none),
    City(id="", title="Nowhere", description=none, within=none),
    City(id="oslo", title="Oslo again", description=none, within=none),
    City(id="rome", title="\"Roma\"", description=none, within=none),
  ]
  view:
    text `${cities.length} ${emptyCities.length}`
"#;
    let plan = contract::compile(source).unwrap().encode();
    let mut session =
        Session::boot::<false>(&plan, 909, 390., 700., 17., Box::new(Measured)).unwrap();
    assert!(session.open("/"), "{}", session.error);
    let rows = read(&mut session, "cities").unwrap();
    let rows: serde_json::Value = serde_json::from_str(&rows).unwrap();
    let expected = serde_json::json!([
        {"id": "oslo", "title": "Oslo", "description": "Now 4°", "within": "no"},
        {"id": "rome", "title": "\"Roma\""}
    ]);
    assert_eq!(rows, expected);
    assert_eq!(read(&mut session, "emptyCities"), Ok("[]".into()));
}

#[test]
fn the_placed_widgets_reach_the_resource_of_their_kind() {
    let source = r#"type Placement = { city: string? }
type Placed = { readAt: number?, placements: Placement[] }
component App:
  resource placed = placedWidgets(kind="forecast") as shape Placed
  view:
    text placed.placements.map(p => p.city ?? "none").join(" ")
"#;
    let plan = contract::compile(source).unwrap().encode();
    let mut session =
        Session::boot::<false>(&plan, 910, 390., 700., 17., Box::new(Measured)).unwrap();
    assert!(session.open("/"), "{}", session.error);
    let mut send = |kind: &str, json: &str| {
        let raw = std::ptr::from_mut(&mut session).cast();
        let taken = unsafe {
            exact_session_placed_widgets(raw, kind.as_ptr(), kind.len(), json.as_ptr(), json.len())
        };
        let engine = &session.engine().unwrap().engine;
        let placed = engine.resource_by_name("placed").unwrap().clone();
        (taken, placed)
    };
    let city = |city| Value::record(vec![city]);
    let placed = |cities| Value::record(vec![Value::some(Value::Number(5.)), Value::list(cities)]);
    let json = r#"{"readAt":5,"placements":[{"city":"oslo"},{"city":null}]}"#;
    let shown = placed(vec![
        city(Value::some(Value::str("oslo"))),
        city(Value::NONE),
    ]);
    assert_eq!(send("other", json).0, 0);
    assert_eq!(send("forecast", json), (1, shown.clone()));
    assert_eq!(send("forecast", json), (0, shown));
}
