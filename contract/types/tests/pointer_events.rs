use contract_types::check;

fn fields(source: &str) -> Result<usize, String> {
    count(source, "PointerEvent")
}

fn count(source: &str, record: &str) -> Result<usize, String> {
    let file = contract_syntax::parse(source).unwrap();
    let checked = check(&file, |_| false).map_err(|error| error.message)?;
    Ok(checked.types.shapes.map[record].len())
}

/// A host sends the fields that the plan's type has, so the type must not grow for other apps.
#[test]
fn a_pointer_event_has_the_optional_fields_that_the_app_reads() {
    let app = |value: &str| {
        format!(
            "component App:\n  state last: PointerEvent? = none\n  state start = -1\n  action inspect(e: PointerEvent):\n    last = some(e)\n    start = {value}\n  view:\n    text \"生\" contextmenu=inspect\n"
        )
    };
    assert_eq!(fields(&app("e.offsetX")), Ok(13));
    assert_eq!(fields(&app("e.characterRange?.start ?? -1")), Ok(14));
    assert_eq!(fields(&app("last?.characterRange?.start ?? -1")), Ok(14));

    assert_eq!(fields(&app("e.isPrimary ? 1 : 0")), Ok(14));
    let both = "e.isPrimary ? e.characterRange?.start ?? -1 : 0";
    assert_eq!(fields(&app(both)), Ok(15));

    let own = "type CharacterRange = { first: number }\n";
    assert_eq!(fields(&(own.to_owned() + &app("e.offsetX"))), Ok(13));
    let error = fields(&(own.to_owned() + &app("e.characterRange?.start ?? -1"))).unwrap_err();
    assert!(error.contains("rename the app's type"), "{error}");

    let own_field = "type Mark = { characterRange: number }\n";
    let mark = "Mark(characterRange=3).characterRange";
    assert_eq!(fields(&(own_field.to_owned() + &app(mark))), Ok(13));
}

#[test]
fn a_key_and_a_press_have_the_optional_fields_that_the_app_reads() {
    for (record, always, handler) in [("KeyboardEvent", 8, "keydown"), ("MouseEvent", 9, "press")] {
        let key = if record == "KeyboardEvent" {
            "key: string, "
        } else {
            ""
        };
        let app = |value: &str| {
            format!(
                "component App:\n  state seen = \"\"\n  action hear({key}e: {record}):\n    seen = `${{{value}}}`\n  view:\n    button \"Go\" {handler}=hear\n"
            )
        };
        let caps = r#"e.getModifierState("CapsLock")"#;
        for (value, more) in [
            ("e.shiftKey".to_owned(), 0),
            (r#"e.getModifierState("Shift")"#.to_owned(), 0),
            ("e.target".to_owned(), 1),
            ("e.defaultPrevented".to_owned(), 1),
            (caps.to_owned(), 1),
            (format!(r#"{caps} != e.getModifierState("NumLock")"#), 2),
        ] {
            assert_eq!(
                count(&app(&value), record),
                Ok(always + more),
                "{record} {value}"
            );
        }
        for key in ["", "\"Caps\"", "e.target", "\"Shift\", \"Alt\""] {
            let source = app(&format!("e.getModifierState({key})"));
            let error = contract_syntax::parse(&source).unwrap_err();
            assert_eq!(error.id, "syntax-method-call");
            assert!(error.message.contains("`\"NumLock\"`"), "{}", error.message);
        }
    }
}

#[test]
fn only_reading_the_batch_adds_samples_to_a_pointer() {
    let app = |read: &str| {
        format!(
            "component App:\n  state count = 0\n  action move(e: PointerEvent):\n    count = {read}\n  view:\n    view pointermove=move\n"
        )
    };
    assert_eq!(fields(&app("e.pointerId")), Ok(13));
    assert_eq!(fields(&app("e.samples.length")), Ok(14));
    let own = "type PointerSample = { x: number }\n";
    assert_eq!(fields(&(own.to_owned() + &app("e.pointerId"))), Ok(13));
    let error = fields(&(own.to_owned() + &app("e.samples.length"))).unwrap_err();
    assert!(error.contains("rename the app's type"), "{error}");
}
