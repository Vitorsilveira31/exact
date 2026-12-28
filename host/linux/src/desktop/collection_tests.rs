use super::*;

/// A stale frame, an altered option and a retired account must each fail independently.
#[cfg(feature = "commands")]
#[test]
fn seeded_collection_choices_and_pickers_stay_with_the_account() {
    let source = fixture::NOTES
        .replace(
            "  action add:",
            r#"  action remember(v: string):
    write notes.add(Note(title=v, updatedAt=(wall.epochAtZero + performanceNow())))
  action add:"#,
        )
        .replace(
            r#"button "Add note" press=add"#,
            r#"select value=draft change=remember aria-label="Species":
            option "Tree" value="Ash"
            option "Tree" value="Elm" aria-label="Second tree"
          input type="date" value="2028-02-01" min="2028-02-01" change=remember aria-label="Due"
          button "Add note" press=add"#,
        );
    signed_in(&source, |input, pages, list, retired, store| {
        let send = |action| input.send(action).unwrap();
        let select = list.controls.iter().find(|c| c.choices.is_some()).unwrap();
        let t = select.target;
        let frame = list.receipt.id;
        let choice = &select.choices.as_ref().unwrap().options[1];
        let choose = |target, id, option| send(Action::Choose(target, id, Box::new(option)));
        let mut forged = choice.clone();
        forged.value = "Ash".into();
        choose(t, frame, forged);
        choose(t, frame - 1, choice.clone());
        choose(
            Target {
                visit: retired,
                ..t
            },
            frame,
            choice.clone(),
        );
        send(Action::Size(535, 470));
        let fresh = wait_for(input, pages, |f| f.size == (535, 470));
        assert!(note_ids(&fresh).is_empty());
        send(Action::Presented(fresh.receipt.id));
        choose(t, fresh.receipt.id, choice.clone());
        let saved = wait_for(input, pages, |f| target(f, "Elm").is_some());
        assert_eq!(note_ids(&saved).len(), 1);
        let day = saved.controls.iter().find(|c| c.picker.is_some()).unwrap();
        let picker = day.picker.as_ref().unwrap();
        let pick = |target, value: &str| send(Action::Pick(target, picker.clone(), value.into()));
        store.backend().set_locked(true);
        send(Action::Wake);
        let blank = page(pages);
        assert!(saved.screen.expired());
        assert!(matches!(blank.screen, Screen::Waiting));
        pick(day.target, "2028-02-29");
        let locked = page(pages);
        assert!(target(&locked, "Sign in").is_some());
        assert!(note_ids(&locked).is_empty());
    });
}

#[cfg(feature = "commands")]
#[test]
fn seeded_collection_files_preview_and_retire_with_the_account() {
    let source = fixture::NOTES.replace(
        "  action add:",
        r#"  state selected: Picked[] = []
  action preview(files: Picked[]):
    selected = files
  action remember(files: Picked[]):
    write notes.add(Note(title=selected.slice(0, 2).map(f => f.name).join("+"), updatedAt=1))
  action add:"#,
    ).replace(
        r#"button "Add note" press=add"#,
        r#"input type="file" multiple accept="image/*" input=preview change=remember aria-label="Choose"
          for item in selected key=item.path:
            image item.path width=48 height=48
          button "Add note" press=add"#,
    );
    signed_in(&source, |input, pages, list, _, store| {
        let file = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
            .join("../../apps/apple-images/assets/sample.png");
        let picker = list.controls.iter().find(|c| c.name == "Choose").unwrap();
        let select = |pages: &mut Pages| {
            forms::files::tests::pick(input, picker, vec![file.clone(), file.clone()], Some(pages))
        };
        assert_eq!(select(&mut *pages).unwrap().unwrap(), "2 files selected");
        let saved = wait_for(input, pages, |f| {
            target(f, "sample.png+sample.png").is_some()
                && f.controls
                    .iter()
                    .filter(|c| c.photo.as_ref().is_some_and(raster::Photo::ready))
                    .count()
                    == 2
        });
        store.backend().set_locked(true);
        input.send(Action::Wake).unwrap();
        let blank = page(pages);
        assert!(matches!(blank.screen, Screen::Waiting));
        assert!(saved.screen.expired());
        let locked = page(pages);
        assert!(target(&locked, "Sign in").is_some());
        assert!(locked.controls.iter().all(|c| c.photo.is_none()));
        input.send(Action::Presented(locked.receipt.id)).unwrap();
        assert_eq!(select(pages).unwrap_err(), "retired");
    });
}

#[cfg(feature = "commands")]
#[test]
fn seeded_collection_dialogs_back_reaches_the_account_guard_and_retires_on_lock() {
    let source = fixture::NOTES
        .replace(
            "  action home:",
            r#"  state blocked = false
  action veto:
    blocked = true
    preventDefault()
  action ask:
    showModal("confirm")
  action home:"#,
        )
        .replace(
            "          if !pending(saved):",
            r#"          button "Ask" press=ask
          dialog id="confirm" width=340 height=240 aria-label="Confirm" cancel=veto:
            if blocked:
              text "Changes pending"
            button "Commit" press=save commandfor="confirm" command="close"
          if !pending(saved):"#,
        );
    signed_in(&source, |input, pages, list, _, store| {
        let send = |a| input.send(a).unwrap();
        let editor = open_first(input, pages, &list);
        send(Action::Presented(editor.receipt.id));
        send(Action::Press(target(&editor, "Ask").unwrap()));
        let first = wait_for(input, pages, |f| f.dialog.is_some());
        send(Action::Presented(first.receipt.id));
        send(Action::Back(first.back.unwrap()));
        let guard = wait_for(input, pages, |f| target(f, "Changes pending").is_some());
        let old = target(&guard, "Commit").unwrap();
        assert_eq!(guard.back, first.back);
        store.backend().set_locked(true);
        send(Action::Wake);
        assert!(matches!(page(pages).screen, Screen::Waiting));
        let locked = page(pages);
        assert!(guard.screen.expired());
        assert!(locked.dialog.is_none());
        send(Action::Presented(locked.receipt.id));
        send(Action::Press(old));
        send(Action::Back(first.back.unwrap()));
        send(Action::Size(510, 460));
        let next = wait_for(input, pages, |f| f.size == (510, 460));
        assert!(target(&next, "Sign in").is_some());
    });
}
