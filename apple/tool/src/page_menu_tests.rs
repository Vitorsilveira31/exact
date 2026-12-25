use super::*;

#[test]
fn page_button_opens_the_menu_beside_it() {
    let source = r#"component App:
  state picked = "First"
  action pick(value: string):
    picked = value
  view:
    main:
      row:
        button popovertarget="picker" aria-haspopup="menu" testId="choose":
          text "Choose"
        column id="picker" popover="auto" role="menu":
          view role="separator"
          for a in ["First", "Second"] key=a:
            button press=pick(a) popovertarget="picker" popovertargetaction="hide" role="menuitemradio" aria-checked=(a == picked) testId=a:
              image "symbol:checkmark"
              text a
              text "Details"
      text picked
"#;
    let (dir, plan) = compile_ios_plan(source);
    admit_ios_plan(&plan, dir.path(), false).unwrap();
    assert!(product_menus(&plan).unwrap());
    for (from, to, legal) in [
        (
            "        button popovertarget=",
            "        button \"More\" popovertarget=\"picker\"\n        button popovertarget=",
            true,
        ),
        // Every row would have a menu of the same name.
        ("      row:", "      for n in [1, 2] key=n:", false),
        ("        column id=", "      row:\n        column id=", true),
    ]
    .into_iter()
    .chain(
        [
            ("\"picker\"", "\"\""),
            ("press=pick(a) ", ""),
            ("action=\"hide\"", "action=\"show\""),
            ("aria-checked=(a == picked) ", ""),
            ("popover=\"auto\"", "popover=\"manual\""),
            (
                "button popovertarget=",
                "button press=pick(\"x\") popovertarget=",
            ),
            ("text a", "text a\n              text a"),
            ("text a", "image \"symbol:star\""),
            (
                "view role=\"separator\"",
                "button \"Bad\" role=\"separator\" press=pick(\"x\")",
            ),
            (
                "      text picked",
                "      column id=\"picker\" popover=\"auto\" role=\"menu\":\n        text \"x\"",
            ),
        ]
        .map(|(from, to)| (from, to, false)),
    ) {
        let (dir, plan) = compile_ios_plan(&source.replace(from, to));
        assert_eq!(
            admit_ios_plan(&plan, dir.path(), false).is_ok(),
            legal,
            "{from} -> {to}"
        );
    }
}

const SHARED: &str = r#"routes nav:
  home "/"
  detail "/detail"
component App:
  state aimed = "none"
  state last = ""
  action aim(item: string):
    aimed = item
  action open:
    last = `open ${aimed}`
  action move(list: string):
    last = `${aimed} to ${list}`
  view:
    main navigationKey=`${top(nav).id}`:
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}`:
          for item in ["First", "Second"] key=item:
            link href="/detail" contextmenu=aim(item) contextPopover="rows" testId=item:
              text item
          row:
            button "More" popovertarget="rows" testId="open"
          text last
          column id="rows" popover="auto" role="menu":
            button "Open" press=open popovertarget="rows" popovertargetaction="hide"
            column role="group" aria-label="Move":
              button "Inbox" press=move("Inbox") popovertarget="rows" popovertargetaction="hide"
              button "Later" press=move("Later") popovertarget="rows" popovertargetaction="hide"
"#;

const KEYED: &str = r#"component App:
  state last = ""
  action open:
    last = "open"
  view:
    main:
      column navigationKey="page":
        row:
          button "More" popovertarget="rows"
        text last
      column navigationKey="aside":
        column id="rows" popover="auto" role="menu":
          button "Open" press=open popovertarget="rows" popovertargetaction="hide"
"#;

/// Move the menu out of the entries, to the end of `main`.
fn around_the_entries(source: &str) -> String {
    let (page, menu) = source.split_at(source.find("          column id=\"rows\"").unwrap());
    let menu: String = menu.lines().map(|s| format!("{}\n", &s[4..])).collect();
    format!("{page}{menu}")
}

#[test]
fn rows_and_a_button_share_a_menu_that_is_mounted_with_them() {
    let link = r#"link href="/detail" contextmenu=aim(item) contextPopover="rows" testId=item:
              text item"#;
    let row = |uses: &str| {
        SHARED.replace(link, uses)
            + r#"component Row:
  props:
    item: string
    aim: action(string)
  view:
    link href="/detail" contextmenu=aim(item) contextPopover="rows":
      text item
"#
    };
    let boxed = "background-color=\"red\" testId=\"open\"";
    let guard = |from: &str, on: &str| {
        let (before, rest) = SHARED.split_once(from).unwrap();
        let end = rest
            .find("\n          text last")
            .or(rest.find("\n          column id"))
            .unwrap_or(rest.len());
        let body = format!("{from}{}", &rest[..end]).replace('\n', "\n  ");
        format!("{before}if {on}:\n            {body}{}", &rest[end..])
    };
    let menu = "column id=\"rows\"";
    let list = "for item in";
    let in_header = |tag: &str| {
        let bar = format!(
            "{tag}:\n            h1 \"Title\"\n            link href=\"/detail\" contextmenu=aim(\"bar\") contextPopover=\"rows\":\n              text \"Detail\"\n          "
        );
        SHARED.replace(list, &format!("{bar}{list}"))
    };
    let other = "column id=\"rows\" popover=\"auto\" role=\"menu\":\n            button \"Other\" press=open popovertarget=\"rows\" popovertargetaction=\"hide\"\n          ";
    let open = other.replacen("\"rows\"", "last", 1);
    let around = around_the_entries(SHARED);
    let (page, rows) = around.split_at(around.find("      column id=\"rows\"").unwrap());
    let rows: String = rows.lines().map(|s| format!("  {s}\n")).collect();
    let beside = format!("{page}      column navigationKey=\"aside\":\n{rows}");
    for (name, source, legal) in [
        ("in the entry", SHARED.to_owned(), true),
        ("around the entries", around.clone(), true),
        (
            "a second button",
            SHARED.replace(
                "button \"More\"",
                "button \"Also\" popovertarget=\"rows\"\n            button \"More\"",
            ),
            true,
        ),
        (
            "a button with its own face",
            SHARED.replace("testId=\"open\"", boxed),
            true,
        ),
        ("rows in a component", row("Row(item=item, aim=aim)"), true),
        (
            "a menu that not every row has",
            guard(menu, "last == \"\""),
            false,
        ),
        ("rows that come and go", guard(list, "last == \"\""), true),
        (
            "two menus of the name",
            SHARED.replace(menu, &format!("{other}{menu}")),
            false,
        ),
        (
            "a menu whose name may be the same",
            SHARED.replace(menu, &format!("{open}{menu}")),
            false,
        ),
        (
            "a text of the name",
            SHARED.replace("text last", "text last id=\"rows\""),
            false,
        ),
        (
            "a text that sometimes has the name",
            SHARED.replace(
                "text last",
                "text last id=(last == \"\" ? \"rows\" : \"last\")",
            ),
            false,
        ),
        (
            "a text with a name from data",
            SHARED.replace("text item", "text item id=`${item}`"),
            true,
        ),
        ("a menu in an entry beside the rows", beside, false),
        (
            "a menu outside the keys without routes",
            KEYED.replace(" navigationKey=\"aside\"", ""),
            true,
        ),
        (
            "a menu under another key without routes",
            KEYED.to_owned(),
            false,
        ),
        (
            "a button in a title bar",
            SHARED.replace(
                list,
                &format!("header:\n            h1 \"Title\"\n            button \"Also\" popovertarget=\"rows\"\n          {list}"),
            ),
            false,
        ),
        (
            "a button in a title bar without routes",
            KEYED
                .replace(" navigationKey=\"aside\"", "")
                .replace("        row:\n", "        header:\n          h1 \"Title\"\n"),
            false,
        ),
        (
            "a menu that is an entry itself",
            around.replace(menu, "column navigationKey=\"own\" id=\"rows\""),
            false,
        ),
        (
            "a component in two entries has the name",
            KEYED
                .replace(" navigationKey=\"aside\"", "")
                .replace("        row:\n", "        Named()\n        row:\n")
                .replace("    main:\n", "    main:\n      column navigationKey=\"other\":\n        Named()\n")
                .replace("        text last\n      column:\n", "        text last\n")
                + "component Named:\n  view:\n    column:\n      text \"Name\" id=\"rows\"\n",
            false,
        ),
        (
            "a component in this entry and a later one has the name",
            KEYED
                .replace(" navigationKey=\"aside\"", "")
                .replace("        row:\n", "        Named()\n        row:\n")
                .replace("        text last\n      column:\n", "        text last\n")
                + "      column navigationKey=\"other\":\n        Named()\ncomponent Named:\n  view:\n    column:\n      text \"Name\" id=\"rows\"\n",
            false,
        ),
        ("a link in a title bar", in_header("header"), false),
        ("a link in a plain row of the page", in_header("row"), true),
        (
            "a name that nothing has",
            SHARED.replace("contextPopover=\"rows\"", "contextPopover=\"others\""),
            false,
        ),
        (
            "a button that also acts",
            SHARED.replace("button \"More\"", "button \"More\" press=open"),
            false,
        ),
        (
            "rows that are no links",
            SHARED.replace("link href=\"/detail\"", "column"),
            false,
        ),
    ] {
        let (dir, plan) = compile_ios_plan(&source);
        let admitted = admit_ios_plan(&plan, dir.path(), false);
        assert_eq!(admitted.is_ok(), legal, "{name}: {admitted:?}\n{source}");
        if let Err(refusals) = admitted {
            let key = "host.ios.unpresented-popover";
            assert!(
                refusals.iter().any(|r| r.key.as_deref() == Some(key)),
                "{name}: {refusals:?}"
            );
        }
    }
}
