use super::{
    semantics::{button_window, mount},
    *,
};
use gtk4::ffi::{self, GtkAccessibleRelation as Kind};
use gtk4::AccessibleRole as Ar;

fn days(rows: &str, actions: Vec<Action>) -> Vec<Frame> {
    let plan = contract::compile(&format!(
        r#"component App:
  view:
    column width=240 height=300:
{rows}"#
    ))
    .unwrap();
    exact_linux_api::describe(tempfile::tempdir().unwrap().path(), &plan, false).unwrap();
    let host = Host::boot(plan, "/", (), (), (240, 300)).unwrap();
    replies(host, actions)
}

fn facts(frame: &Frame, name: &str) -> exact_core_engine::WidgetFacts {
    let found = frame.controls.iter().find(|c| c.name == name);
    let c = found.unwrap_or_else(|| panic!("missing {name}"));
    c.meta.widget.as_deref().cloned().unwrap_or_default()
}

#[test]
fn an_option_has_its_own_numbers_or_those_of_its_virtualized_row() {
    let frames = days(
        r#"      column role="listbox" aria-label="Days":
        row role="option" aria-label="Day 3" aria-posinset=3 aria-setsize=200 height=20
      list role="listbox" aria-label="Years" virtualized=true estimated-item-height=20 height=200:
        for i in range(500) key=i:
          row role="option" aria-label=`Year ${i}` height=20
      list role="listbox" aria-label="Found" virtualized=true estimated-item-height=20 height=40:
        for i in range(30) key=i:
          row role="option" aria-label=`Found ${i}` aria-setsize=9000 height=20
"#,
        vec![Action::End],
    );
    let day = facts(&frames[0], "Day 3");
    assert_eq!((day.position, day.size), (3, Some(200)));
    let year = facts(&frames[0], "Year 2");
    assert_eq!((year.position, year.size), (3, Some(500)));
    // The server found more than the app has loaded.
    let found = facts(&frames[0], "Found 1");
    assert_eq!((found.position, found.size), (2, Some(9000)));
}

fn relation(widget: &Widget, relation: Kind, value: i32) -> bool {
    // GTK returns the value that differs, or null.
    let wrong: Option<glib::GString> = unsafe {
        glib::translate::from_glib_full(ffi::gtk_test_accessible_check_relation(
            widget.upcast_ref::<gtk4::Accessible>().as_ptr(),
            relation,
            value,
        ))
    };
    wrong.is_none()
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn gtk_has_the_numbers_of_an_own_grid_until_the_app_removes_them() {
    let mut frames = days(
        r#"      column role="grid" aria-label="Month" aria-rowcount=200 aria-colcount=7 aria-multiselectable=true aria-readonly=true aria-roledescription="calendar":
        row role="row" aria-label="Week" aria-rowindex=12 aria-posinset=3 aria-setsize=200:
          text "4" role="gridcell" aria-label="Fourth" aria-colindex=5
      column role="grid" aria-label="Empty" aria-rowcount=0 aria-colcount=-1:
        text "None"
"#,
        vec![Action::End],
    );
    let controls = &mut frames[0].controls;
    let mut check = |name: &str, relations: &[(Kind, gtk4::AccessibleRelation, i32)]| {
        let c = controls.iter_mut().find(|c| c.name == name).unwrap();
        let mut native = mount(c);
        for &(kind, _, value) in relations {
            assert!(relation(&native.widget, kind, value), "{name}: {kind}");
        }
        let properties = [
            gtk4::AccessibleProperty::MultiSelectable,
            gtk4::AccessibleProperty::ReadOnly,
            gtk4::AccessibleProperty::RoleDescription,
        ];
        let has = |native: &Native| {
            properties.map(|p| gtk4::test_accessible_has_property(&native.widget, p))
        };
        assert_eq!(has(&native), [name == "Month"; 3], "{name}");
        c.meta.widget = None;
        native.apply(c, 0, &mut Default::default());
        for &(_, kind, _) in relations {
            let left = gtk4::test_accessible_has_relation(&native.widget, kind);
            assert!(!left, "{name}: {kind:?}");
        }
        assert_eq!(has(&native), [false; 3], "{name}");
    };
    use gtk4::AccessibleRelation as Has;
    check(
        "Month",
        &[
            (ffi::GTK_ACCESSIBLE_RELATION_ROW_COUNT, Has::RowCount, 200),
            (ffi::GTK_ACCESSIBLE_RELATION_COL_COUNT, Has::ColCount, 7),
        ],
    );
    check(
        "Empty",
        &[
            (ffi::GTK_ACCESSIBLE_RELATION_ROW_COUNT, Has::RowCount, 0),
            (ffi::GTK_ACCESSIBLE_RELATION_COL_COUNT, Has::ColCount, -1),
        ],
    );
    check(
        "Week",
        &[
            (ffi::GTK_ACCESSIBLE_RELATION_ROW_INDEX, Has::RowIndex, 12),
            (ffi::GTK_ACCESSIBLE_RELATION_POS_IN_SET, Has::PosInSet, 3),
            (ffi::GTK_ACCESSIBLE_RELATION_SET_SIZE, Has::SetSize, 200),
        ],
    );
    check(
        "Fourth",
        &[(ffi::GTK_ACCESSIBLE_RELATION_COL_INDEX, Has::ColIndex, 5)],
    );
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn numbers_leave_a_widget_with_the_attribute_or_the_row() {
    let plan = contract::compile(
        r#"component App:
  state step = 1
  action advance:
    step = step + 1
  view:
    column width=240 height=300:
      button "Advance" testId="advance" press=advance height=20
      column role="list" aria-label="Rows" height=200:
        if step == 1:
          column role="listitem" aria-posinset=1 height=20
        if step == 3:
          column role="listitem" height=20
      column role="option" aria-label="Kept" aria-posinset=(2 - step) height=20
"#,
    )
    .unwrap();
    let host = Host::boot(plan, "/", (), (), (240, 300)).unwrap();
    let advance = target(&host, "advance");
    let actions = [
        Action::Presented(1),
        Action::Press(advance),
        Action::Presented(2),
        Action::Press(advance),
        Action::End,
    ];
    let mut frames = replies(host, actions).into_iter();
    let mut state = button_window(mpsc::channel().0);
    let mut positioned = |role: Ar| {
        state.present(frames.next().unwrap()).unwrap();
        let shown = state.widgets.values().map(|n| &n.widget);
        let mut of_role = shown.filter(|w| w.accessible_role() == role);
        let position = gtk4::AccessibleRelation::PosInSet;
        of_role
            .next()
            .map(|w| gtk4::test_accessible_has_relation(w, position))
    };
    assert_eq!(positioned(Ar::ListItem), Some(true));
    // 0 is no position.
    assert_eq!(positioned(Ar::Option), Some(false));
    // A new row can take the widget of the one that left.
    assert_eq!(positioned(Ar::ListItem), Some(false));
    state.window.destroy();
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn a_row_leads_to_the_lists_of_its_details() {
    let plan = contract::compile(
        r#"component App:
  state step = 0
  action advance:
    step = step + 1
  view:
    column width=240 height=400:
      button "Advance" testId="advance" press=advance height=20
      list role="list" aria-label="Words" height=300:
        for word in ["cat", "dog"] key=word:
          column role="group" a11y-merge=true aria-details="seen read":
            text word
            if word == "cat" && step < 2:
              dl id="seen" aria-label=(step == 0 ? "Seen" : "Seen again") margin=0:
                dt:
                  text "Seen"
                dd margin=0:
                  text `${step} times`
                  text "Private" aria-hidden=true
            if word == "cat" && step == 0:
              dl id="read" aria-label="Read" margin=0:
                dt:
                  text "Read"
                dd margin=0:
                  text "Twice"
            elif word == "cat" && step == 1:
              dl id="read" aria-label="Read later" margin=0:
                dt:
                  text "Read"
                dd margin=0:
                  text "Once"
"#,
    )
    .unwrap();
    exact_linux_api::describe(tempfile::tempdir().unwrap().path(), &plan, false).unwrap();
    let host = Host::boot(plan, "/", (), (), (240, 400)).unwrap();
    let advance = target(&host, "advance");
    let mut actions = vec![Action::Presented(1)];
    for step in 2..4 {
        actions.extend([Action::Press(advance), Action::Presented(step)]);
    }
    actions.push(Action::End);
    let frames = replies(host, actions);
    assert_eq!(frames.len(), 3);
    let mut state = button_window(mpsc::channel().0);
    for (frame, lists) in
        frames
            .into_iter()
            .zip([&["Seen", "Read"][..], &["Seen again", "Read later"], &[]])
    {
        let hidden = |name: &str| {
            let texts = frame.controls.iter().filter(|c| c.title == name);
            texts.map(|c| c.hidden).collect::<Vec<_>>()
        };
        // The row has its own name, and a reader who follows the relation reads the list.
        assert_eq!(hidden("Seen"), vec![false; lists.len() / 2]);
        assert_eq!(hidden("Private"), vec![true; lists.len() / 2]);
        let mut named = HashMap::new();
        for c in frame.controls.iter().filter(|c| c.group) {
            named.insert(c.name.clone(), c.target);
        }
        state.present(frame).unwrap();
        let widget = |name: &str| state.widgets[&named[name]].widget.clone();
        let details = |name: &str| {
            gtk4::test_accessible_has_relation(&widget(name), gtk4::AccessibleRelation::Details)
        };
        assert_eq!(details("cat"), !lists.is_empty());
        assert!(!details("dog"), "a row without lists offers another row's");
        if let [first, second] = lists {
            let (first, second) = (widget(first), widget(second));
            // SAFETY: GTK reads accessibles up to the null and returns null when they match.
            let wrong: Option<glib::GString> = unsafe {
                glib::translate::from_glib_full(ffi::gtk_test_accessible_check_relation(
                    widget("cat").upcast_ref::<gtk4::Accessible>().as_ptr(),
                    ffi::GTK_ACCESSIBLE_RELATION_DETAILS,
                    first.as_ptr(),
                    second.as_ptr(),
                    std::ptr::null::<u8>(),
                ))
            };
            assert_eq!(wrong, None);
        }
    }
    state.window.destroy();
}

#[test]
fn details_show_a_button_with_a_picture_and_a_list_in_a_box_with_a_name() {
    let source = r#"component App:
  state step = 0
  action act:
    step = step + 1
  view:
    column width=240 height=300:
      column role="group" a11y-merge=true aria-details="seen named":
        text "Cat"
        dl id="seen" aria-label="Seen" margin=0:
          dt:
            text "Seen"
          dd margin=0:
            button testId="drawn" aria-label=(step == 9 ? "Draw" : "") press=act width=20 height=20:
              svg viewBox="0 0 10 10" width=10 height=10:
                path d="M0 0H10V10Z" fill="red"
        column aria-label="Facts":
          dl id="named" aria-label="Named" margin=0:
            dt:
              text "Named"
            dd margin=0:
              text "Never"
"#;
    let (_, catalogue) = vector::tests::open(source);
    let plan = contract::compile(source).unwrap();
    let host = Host::boot(plan, "/", (), (), (240, 300)).unwrap();
    let drawn = target(&host, "drawn");
    let actions = [Action::Presented(1), Action::End];
    let frames = worker_frames(Options::default(), actions, |channels| {
        drive::<false, _>(
            host,
            Interactions::default(),
            catalogue,
            api::Images::default(),
            16.,
            Instant::now(),
            channels,
            #[cfg(feature = "signed-live")]
            None,
        )
    });
    let frame = &frames.unwrap()[0];
    let hidden = |name: &str| {
        let mut texts = frame.controls.iter();
        texts.find(|c| c.title == name).unwrap().hidden
    };
    assert!(!hidden("Seen"));
    assert!(!hidden("Named"), "a list in a box with a name");
    let drawn = frame.controls.iter().find(|c| c.target == drawn).unwrap();
    assert!(drawn.graphic.is_some() && drawn.name.is_empty());
    assert!(!drawn.hidden, "a button that a person can press");
    assert_eq!(frame.details.len(), 1);
    assert_eq!(frame.details[0].1.len(), 2);
}
