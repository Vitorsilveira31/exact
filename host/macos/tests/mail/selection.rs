#[test]
#[ignore = "checks multiline input records on both session owners"]
fn multiline_input_on_appkit() {
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "MultilineInput",
            include_str!("multiline-input.contract"),
            include_str!("MultilineInput.swift"),
        );
    }
}

#[test]
#[ignore = "builds the AppKit editor and reader on both session owners"]
fn selection_commands_on_appkit() {
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "Replacement",
            include_str!("replacement.contract"),
            include_str!("ReplacementWindow.swift"),
        );
        super::exercise_list_fixture(
            worker,
            "Blocks",
            include_str!("blocks.contract"),
            include_str!("BlocksWindow.swift"),
        );
        super::exercise_list_fixture(
            worker,
            "Selection",
            include_str!("selection.contract"),
            include_str!("SelectionWindow.swift"),
        );
    }
}

#[test]
#[ignore = "opens the selection menus of AppKit editors on both session owners"]
fn app_actions_join_the_appkit_selection_menu() {
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "SelectionMenu",
            &with_list(include_str!(
                "../../../../apple/tool/tests/fields/selection-menu.contract"
            )),
            include_str!("SelectionMenuWindow.swift"),
        );
    }
}

/// Only a plan with a virtual list can run its engine on the worker.
fn with_list(app: &str) -> String {
    let end = app.find("component Word").unwrap_or(app.len());
    let (app, rest) = app.split_at(end);
    format!(
        "{app}      list virtualized=true height=20 estimated-item-height=20:\n        \
         for row in [\"row\"] key=row:\n          text row\n{rest}"
    )
}

#[test]
#[ignore = "replaces text ranges in AppKit editors on both session owners"]
fn a_text_range_ends_with_the_text_it_was_taken_from() {
    let app = include_str!("../../../../apple/tool/tests/fields/text-ranges.contract");
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "TextRanges",
            &with_list(app),
            include_str!("RangeWindow.swift"),
        );
    }
}

#[test]
#[ignore = "measures the text of AppKit fields on both session owners"]
fn fields_and_scrollers_answer_where_they_are() {
    let app = include_str!("../../../../apple/tool/tests/fields/measured.contract");
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "Measured",
            &with_list(app),
            include_str!("MeasuredWindow.swift"),
        );
    }
}

#[test]
#[ignore = "asks AppKit editors for a selection on both session owners"]
fn a_selection_answers_the_action_that_asked_for_it() {
    let app = include_str!("../../../../apple/tool/tests/fields/selection-answers.contract");
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "SelectionAnswers",
            &with_list(app),
            include_str!("SelectionAnswerWindow.swift"),
        );
    }
}

#[test]
#[ignore = "compares a native clip and authored padding on both delivery paths"]
fn editor_insets_on_appkit() {
    for worker in [true, false] {
        super::exercise_list_fixture(
            worker,
            "EditorInset",
            include_str!("editor-inset.contract"),
            include_str!("EditorInsetWindow.swift"),
        );
    }
}

#[test]
#[ignore = "opens a reader window with direct and worker sessions"]
fn selectable_paragraph_menus_on_appkit() {
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "ParagraphMenus",
            include_str!("paragraph-menus.contract"),
            include_str!("ParagraphMenusWindow.swift"),
        );
    }
}

#[test]
#[ignore = "checks native editor keys and selection delivery on both session owners"]
fn editor_events_on_appkit() {
    for worker in [true, false] {
        super::exercise_list_fixture(
            worker,
            "EditorEvents",
            r#"component App:
  state rows = range(40)
  state draft = ""
  state name = ""
  state last = ""
  state keys = ""
  state expanded = false
  action select(e: InputEvent):
    last = `${e.selectionStart}:${e.selectionEnd}:${e.value}`
  action key(k: string, e: KeyboardEvent):
    if k != "Home":
      keys = keys + k
    if k == "ArrowUp" || k == "Tab" || k == "Home":
      preventDefault()
    if k == "Enter" && !e.shiftKey && !e.ctrlKey && !e.altKey && !e.metaKey:
      expanded = true
    if k == "Escape":
      expanded = false
    if k == "o":
      expanded = false
      showModal("reply")
    if k == "p":
      expanded = true
      showPopover("picker")
  view:
    column:
      textarea testId="edit" aria-label="Draft" bind=draft keydown=key selectionchange=select enterkeyhint="send" aria-expanded=expanded width=220 height=60
      input testId="line" aria-label="Name" bind=name keydown=key selectionchange=select width=220
      input testId="plain" aria-label="Plain" value="abc" width=220
      text last testId="last"
      text keys testId="keys"
      text `${expanded}` testId="open"
      column id="picker" popover="auto" width=260 height=120:
        textarea testId="query" aria-label="Query" keydown=key aria-expanded=expanded width=220 height=60
      dialog id="reply" aria-label="Reply":
        textarea testId="answer" aria-label="Answer" keydown=key aria-expanded=expanded width=220 height=60
      list id="messages" virtualized=true listStyle="none" width=320 height=180 estimated-item-height=40:
        for i in rows key=i:
          text `Row ${i}` height=40
"#,
            include_str!("EditorEvents.swift"),
        );
    }
}

#[test]
#[ignore = "right-clicks characters in a window with direct and worker sessions"]
fn character_ranges_on_appkit() {
    // One balanced text and the engine shapes the text of the whole app.
    let shaped = include_str!("character-ranges.contract").replace(
        "testId=\"plain\"",
        "text-wrap-style=\"balance\" testId=\"plain\"",
    );
    let source = include_str!("character-ranges.contract");
    let (system, own) = ("nil", "(view as? MacGlyphTextView)?.selectedRange");
    for (worker, case, contract, selection) in [
        (false, "ShapedRanges", shaped.as_str(), own),
        (false, "CharacterRanges", source, system),
        (true, "CharacterRanges", source, system),
    ] {
        let window = format!(
            "{}\n@MainActor func shapedSelection(_ view: NSView) -> Range<Int>? {{ {selection} }}\n",
            include_str!("CharacterRangesWindow.swift")
        );
        super::exercise_list_fixture(worker, case, contract, &window);
    }
}

#[test]
#[ignore = "measures, draws and copies inline atoms on both session owners"]
fn inline_atoms_on_appkit() {
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "Atoms",
            include_str!("atoms.contract"),
            include_str!("AtomsWindow.swift"),
        );
    }
}

#[test]
#[ignore = "presses inline atoms on both session owners"]
fn atom_presses_on_appkit() {
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "PressAtoms",
            include_str!("press-atoms.contract"),
            include_str!("PressAtomsWindow.swift"),
        );
    }
}

#[test]
#[ignore = "edits the inline atoms of an AppKit Markdown field"]
fn field_atoms_on_appkit() {
    super::exercise_list_fixture(
        false,
        "FieldAtoms",
        include_str!("field-atoms.contract"),
        include_str!("FieldAtomsWindow.swift"),
    );
}

#[test]
#[ignore = "reads the pixels of paragraphs in an offscreen window"]
fn inline_pills_on_appkit() {
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "Pills",
            include_str!("pills.contract"),
            include_str!("PillsWindow.swift"),
        );
    }
}

#[test]
#[ignore = "composes text in AppKit editors that hear its start on both owners"]
fn a_composition_tells_appkit_its_start_once() {
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "CompositionStart",
            include_str!("../../../../apple/tool/tests/fields/composition-start.contract"),
            include_str!("CompositionStartWindow.swift"),
        );
    }
}

#[test]
#[ignore = "disables a toolbar search from the start of a composition on both owners"]
fn a_search_that_its_start_disables_tells_the_end() {
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "SearchStart",
            include_str!("search-start.contract"),
            include_str!("SearchStartWindow.swift"),
        );
    }
}

#[test]
#[ignore = "draws and reads texts whose language changes in an AppKit window on both owners"]
fn a_text_is_drawn_and_spoken_in_its_language() {
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "Languages",
            include_str!("../../../../apple/tool/tests/fields/languages.contract"),
            include_str!("LanguagesWindow.swift"),
        );
    }
}

#[test]
#[ignore = "draws shrunk paragraphs in an AppKit window on both session owners"]
fn a_text_that_wraps_is_drawn_at_the_largest_size_that_fits() {
    let app = include_str!("../../../../apple/tool/tests/fields/fitting.contract");
    for worker in [false, true] {
        super::exercise_list_fixture(
            worker,
            "Fitting",
            &with_list(app),
            include_str!("FittingWindow.swift"),
        );
    }
}

#[test]
#[ignore = "reads the colours of a shaped line in both appearances in an AppKit window"]
fn a_shaped_line_draws_each_run_in_its_own_light_and_dark_ink() {
    super::exercise_list_fixture(
        false,
        "Inks",
        include_str!("../../../../apple/tool/tests/appearance/glyph-inks.contract"),
        include_str!("InksWindow.swift"),
    );
}

#[test]
#[ignore = "clicks a wrapped button inside a shaped paragraph in an AppKit window"]
fn a_shaped_paragraph_keeps_the_button_among_its_words() {
    super::exercise_list_fixture(
        false,
        "ShapedLinks",
        include_str!("shaped-links.contract"),
        include_str!("ShapedLinksWindow.swift"),
    );
}

#[test]
#[ignore = "edits a grouped list while its header and footer change"]
fn marked_input_updates_the_group_footer() {
    super::exercise_list_fixture(
        true,
        "MarkedFooter",
        r#"component App:
  state name = ""
  view:
    list listStyle="inset-grouped":
      section:
        header:
          if name.length > 1:
            text "Deck details" testId="heading"
        row:
          input bind=name aria-label="Deck name" testId="deck"
        footer:
          if name == "":
            text "Enter a deck name" testId="hint"
      section:
        row:
          text "Review settings" testId="settings"
"#,
        include_str!("MarkedFooter.swift"),
    );
}

#[test]
#[ignore = "presses Markdown task boxes in a native AppKit window"]
fn markdown_task_boxes_on_appkit() {
    super::exercise_list_fixture(
        false,
        "Tasks",
        r#"component App:
  state draft = "🌊\n- [ ] Send the notes to everyone who came to the meeting\n- [X] Book **the** [rooms](who:1)\n  continuation"
  state edits = 0
  action edit(value: string):
    draft = value
    edits = edits + 1
  view:
    column width="100%" height="100%":
      textarea testId="draft" value=draft input=edit markup="markdown" aria-label="Page" width=240 height=180
      text edits testId="edits"
"#,
        include_str!("TasksWindow.swift"),
    );
}

#[test]
#[ignore = "edits decorated fields in an AppKit window"]
fn field_decorations_on_appkit() {
    super::exercise_list_fixture(
        false,
        "Decorations",
        concat!(
            include_str!("../../../../apple/tool/tests/fields/decorations.contract"),
            "\n      input testId=\"plainLine\" value=plain input=editPlain aria-label=\"Plain line\"\n"
        ),
        include_str!("DecorationsWindow.swift"),
    );
}
