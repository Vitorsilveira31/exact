//! A windowed section whose footer comes and goes takes the space of the full list.
use super::windowed::{extent, frame, send, started};
use super::*;
use exact_engine_api::{Event, ScrollMotion};

// Leave sections outside the scroll buffer even at the compact row height.
const PORT: f32 = 300.;

fn source(list: &str, section: &str, footer: &str) -> String {
    format!(
        r#"component App:
  state selected = 0
  state days = 30
  action choose(day: number):
    selected = day
  action more:
    days = days + 1
  action fewer:
    days = days - 1
  view:
    column width="100%" height="100%":
      button "More" testId="more" press=more
      button "Fewer" testId="fewer" press=fewer
      button "Middle" testId="choose-12" press=choose(12)
      button "Last" testId="choose-29" press=choose(29)
      list {list} height={PORT} testId="days":
        for day in range(days) key=day:
          section {section} testId=`day-${{day}}`:
{footer}
"#
    )
}

const PLAIN: &str = "            row min-height=52:
              text `Day ${day + 1}`
            footer:
              if selected == day:
                text \"Includes new cards\"";
const HEADED: &str = "            header:
              text \"Day\"
            row min-height=52:
              text `Day ${day + 1}`
            footer:
              if selected == day:
                text \"Includes new cards\"";

/// A section with more rows than its list builds at once.
const TALL: &str = "            for r in range(24) key=r:
              row min-height=52:
                text `Row ${r}`
            footer:
              if selected == day:
                text \"Includes new cards\"";

fn open(column: Column, source: &str) -> (CoreEngine, Snapshot) {
    let mut inputs = host(sample_at(390., 800.).viewport());
    inputs.column = column;
    started(CoreEngine::new(&compile(source), 1, inputs).unwrap())
}

fn scroll(window: &mut (CoreEngine, Snapshot), offset: f32) {
    let node = node_id(&mut window.0, "days");
    let scroll = Event::Scroll {
        node,
        motion: ScrollMotion::Offset(offset.into()),
        position: None,
    };
    send(&mut window.0, &mut window.1, scroll);
}

/// Every mounted section stands where the full list has it. A list whose sections have to be
/// measured again keeps the space between the mounted ones, and `moved` allows only that.
fn agree(
    whole: &mut (CoreEngine, Snapshot),
    window: &mut (CoreEngine, Snapshot),
    moved: bool,
    at: &str,
) {
    let mut shift = (!moved).then_some(0.);
    let mut seen = 0;
    for day in 0..32 {
        let test_id = format!("day-{day}");
        let find = Question::Find {
            test_id: test_id.clone(),
        };
        if let Answered::Node(Some(_)) = window.0.sync(find).unwrap() {
            seen += 1;
            let mut actual = frame(&mut window.0, &window.1, &test_id);
            let expected = frame(&mut whole.0, &whole.1, &test_id);
            actual.1 -= *shift.get_or_insert(actual.1 - expected.1);
            assert_eq!(actual, expected, "{at}, {test_id}");
            let row = format!("r-{day}");
            if let Answered::Node(Some(_)) = window
                .0
                .sync(Question::Find {
                    test_id: row.clone(),
                })
                .unwrap()
            {
                let mut actual = frame(&mut window.0, &window.1, &row);
                actual.1 -= shift.unwrap();
                assert_eq!(actual, frame(&mut whole.0, &whole.1, &row), "{at}, {row}");
            }
        }
    }
    assert!((1..29).contains(&seen), "{at}: {seen}");
}

/// Passes the whole list and stops at its end, where the last section stays mounted.
fn compare(whole: &mut (CoreEngine, Snapshot), window: &mut (CoreEngine, Snapshot), at: &str) {
    let total = extent(&mut whole.0, &whole.1);
    let end = total - PORT;
    let mut offset = 0.;
    loop {
        scroll(window, offset);
        agree(whole, window, false, &format!("{at} at {offset}"));
        if offset == end {
            break;
        }
        offset = (offset + 0.6 * PORT).min(end);
    }
    assert_eq!(extent(&mut window.0, &window.1), total, "{at}");
}

#[test]
fn a_windowed_section_with_an_optional_footer_stands_where_the_full_list_puts_it() {
    let every = [Column::Ios, Column::Mac, Column::Web];
    for (columns, style, section, body, estimate) in [
        (&every[..], "inset-grouped", "", PLAIN, 100),
        (&every, "inset-grouped compact", "", PLAIN, 100),
        (&every, "grouped", "", HEADED, 100),
        (&every, "grouped", "margin-top=8", PLAIN, 100),
        (&every[..1], "inset-grouped", "", TALL, 1300),
    ] {
        for &column in columns {
            let list = format!("listStyle=\"{style}\"");
            let windowed = format!("{list} virtualized=true estimated-item-height={estimate}");
            let mut whole = open(column, &source(&list, section, body));
            let mut window = open(column, &source(&windowed, section, body));
            let at = format!(
                "{column:?} {style} {section} {estimate} headed {}",
                body == HEADED
            );
            compare(&mut whole, &mut window, &at);
            // The last section shows its footer, and then another follows it or it leaves.
            for step in ["choose-12", "choose-29", "more", "fewer", "fewer"] {
                for (engine, scene) in [&mut whole, &mut window] {
                    let node = node_id(engine, step);
                    send(engine, scene, Event::Press { node });
                }
                let at = format!("{at} after {step}");
                agree(&mut whole, &mut window, true, &at);
                compare(&mut whole, &mut window, &at);
            }
        }
    }
}

#[test]
fn a_windowed_section_with_an_optional_header_stands_where_the_full_list_puts_it() {
    let body = r#"            header:
              if day == selected:
                text "Today"
            row min-height=52 testId=`r-${day}`:
              text `Day ${day}`"#;
    for style in ["grouped", "inset-grouped"] {
        for column in [Column::Ios, Column::Mac, Column::Web] {
            let list = format!("listStyle=\"{style}\"");
            let windowed = format!("{list} virtualized=true estimated-item-height=100");
            let mut whole = open(column, &source(&list, "", body));
            let source = source(&windowed, "", body);
            if column == Column::Ios {
                let plan = compile(&source);
                let admission = exact_core_link::admit_ios(&plan, false).unwrap();
                assert!(admission.missing.is_empty(), "{:?}", admission.missing);
                exact_core_link::emit_appkit(&plan, false, false, true, false).unwrap();
            }
            let mut window = open(column, &source);
            compare(&mut whole, &mut window, "first");
            for (offset, step) in [(50., "choose-12"), (1050., "choose-29")] {
                scroll(&mut window, offset);
                for (engine, scene) in [&mut whole, &mut window] {
                    let node = node_id(engine, step);
                    send(engine, scene, Event::Press { node });
                }
                compare(&mut whole, &mut window, step);
            }
        }
    }
}
