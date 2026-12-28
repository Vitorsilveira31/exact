use super::*;

#[test]
fn seeded_service_insertion_queries_agree_with_writes() -> Result<()> {
    for (units, replacement, multiline) in [
        (&[13][..], None, false),
        (&[10], None, false),
        (&[0xd83e], None, true),
        (&[0xdd8a], None, false),
        (&[13, 10], Some("\r\n"), true),
        (&[13], Some("\n"), true),
        (&[13, 10], Some("\n"), true),
        (&[0xd83e, 0xdd8a], Some("🦊"), false),
        (&[0xd83e, 0xdd8a, 97], Some("🦊"), true),
        (&[97, 0xd83e, 0xdd8a, 98], Some("a"), false),
        (&[], Some(""), false),
    ] {
        let mut doc = field().with_limit(3);
        doc.select(1..2).unwrap();
        let store = Store::open(HWND::default(), doc, multiline, None);
        if replacement == Some("\n") {
            store.set_typeface(Some(exact_windows_editor::tsf::Typeface {
                family: w!("Segoe UI"),
                list: None,
                size: 16.,
                weight: 400,
                italic: false,
                rtl: false,
                spacing: 0.,
                tabular: false,
                height: 20.,
                baseline: 15.,
                wrap: Some(120.),
            }))?;
        }
        store.enable_history();
        store.insert("Z")?;
        assert!(store.undo()?);
        assert_eq!(store.take_edits().len(), 2);
        let text = store.to_interface::<ITextStoreACP>();
        let sink = listen(&text)?;
        sink.reply.set(Reply::Insert(
            units,
            replacement.map_or(0, |s| s.encode_utf16().count()),
        ));
        let expected = if replacement.is_some() {
            S_OK
        } else {
            E_INVALIDARG
        };
        unsafe {
            assert_eq!(text.RequestLock(TS_LF_READ.0)?, expected, "query {units:?}");
            assert_eq!(store.value()?, "ab");
            assert_eq!(store.selection(), 1..2);
            assert_eq!(store.history_steps(), (false, true));
            assert!(store.take_edits().is_empty());
            assert_eq!(
                text.RequestLock(TS_LF_READWRITE.0)?,
                expected,
                "write {units:?}"
            );
            text.UnadviseSink(&sink.to_interface::<ITextStoreACPSink>())?;
        }
        if let Some(inserted) = replacement {
            assert_eq!(store.value()?, format!("a{inserted}"));
            let end = 1 + inserted.encode_utf16().count();
            assert_eq!(store.selection(), end..end);
            assert_eq!(store.take_edits().len(), 1);
            assert!(store.undo()?);
        } else {
            assert!(store.take_edits().is_empty());
        }
        assert_eq!(store.value()?, "ab");
        assert_eq!(store.selection(), 1..2);
        assert!(!store.undo()?);
        assert!(store.redo()?);
        assert_eq!(store.value()?, format!("a{}", replacement.unwrap_or("Z")));
    }
    Ok(())
}

#[test]
fn a_reused_store_reports_prediction_changes_to_the_keyboard() -> Result<()> {
    use Call::*;
    let store = Store::multiline(HWND::default(), field());
    store.select_span(2..2)?;
    let text = store.to_interface::<ITextStoreACP>();
    let sink = listen(&text)?;
    let prediction = TS_SD_TKBPREDICTIONENABLE;
    let read = TS_LF_SYNC | TS_LF_READ.0;
    store.with_appends(|| {
        store.insert("x")?;
        store.set_writing_suggestions(true)
    })?;
    assert_eq!(
        sink.calls.take(),
        [
            Change(2, 2, 3),
            Selection,
            Status(prediction),
            Grant(read, 3)
        ]
    );
    sink.disable_predictions.set(Some(store.clone()));
    unsafe { text.RequestLock(TS_LF_READ.0)?.ok()? };
    assert_eq!(
        sink.calls.take(),
        [Grant(TS_LF_READ.0, 3), Status(prediction), Grant(read, 3)]
    );
    // Reporting the append lets the sink change its mind during a read.
    sink.reply.set(Reply::Read);
    sink.disable_predictions.set(Some(store.clone()));
    store.with_appends(|| {
        store.insert("y")?;
        store.set_writing_suggestions(true)
    })?;
    assert_eq!(
        sink.calls.take(),
        [Change(3, 3, 4), Grant(read, 4), Selection]
    );
    assert_eq!(unsafe { text.GetStatus()? }.dwDynamicFlags & prediction, 0);
    for enabled in [false, true] {
        store.set_writing_suggestions(enabled)?;
        let status = unsafe { text.GetStatus()? };
        assert_eq!(status.dwDynamicFlags & prediction != 0, enabled);
        assert_eq!(status.dwStaticFlags & TS_SS_TKBPREDICTIONENABLE, 0);
    }
    assert_eq!(sink.calls.take(), [Status(prediction), Grant(read, 4)]);
    unsafe { text.UnadviseSink(&sink.to_interface::<ITextStoreACPSink>()) }
}
