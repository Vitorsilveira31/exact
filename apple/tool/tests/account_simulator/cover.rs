//! An app with an account places its page like any other app: in the safe area or, with
//! `viewport-fit="cover"`, on the whole screen, above the keyboard, and with the page's colour
//! behind the bars.
use super::*;

/// Read the document insets and the frame of the visible page or sheet.
const PAGES: &str = r#"routes nav:
  home "/"
  next "/next"

type Screen = { safeAreaTop: number, safeAreaBottom: number }

type Note = { id: string, title: string }
type Account = { state: string, subject: string }
type AuthOutcome = { ok: bool, message: string }

collection notes: Note key id origin:
  order (id asc)
  partition account keep-sealed
component App:
  state place = ""
  state draft = ""
  resource screen = exactViewport() as shape Screen
  resource account = exactAccount() as shape Account
  mutation entry as shape AuthOutcome
  action enter:
    send entry = exactSignIn()
  action look(id: string):
    let box = frame(id)
    place = `${id} from ${box.y} for ${box.height}`
  action type(text: string):
    draft = text
  action push:
    nav = push(nav, path("next"))
  action sheet:
    showModal("sheet")
  view:
    main FIT navigationKey=`${top(nav).id}` width="100%" height="100%" background-color="navy" color="white":
      for e in stack(nav) key=e.id:
        column id=e.name navigationKey=`${e.id}` position="absolute" inset=0 padding-top=160 gap=12:
          text `Safe ${screen.safeAreaTop} ${screen.safeAreaBottom}`
          text `Placed ${place}`
          button `Place ${e.name}` press=look(e.name)
          button "Open next" press=push
          button "Open sheet" press=sheet
          input value=draft input=type aria-label="Draft"
          if account.state == "signed-in":
            text `Signed in as ${account.subject}`
          else:
            button "Sign in" press=enter
      list virtualized=true height=48 estimated-item-height=48:
        for n in notes:
          row height=48:
            text n.title
      dialog id="sheet" aria-label="Sheet":
        column id="box" gap=12 padding=20:
          text `Safe ${screen.safeAreaTop} ${screen.safeAreaBottom}`
          text `Placed ${place}`
          button "Place box" press=look("box")
"#;

/// Keep only the measurements, since the account app also shows sign-in controls.
fn placed(seen: &BTreeMap<String, Vec<Vec<String>>>) -> BTreeMap<&'static str, Vec<String>> {
    ["home", "next", "sheet", "keys", "clock"]
        .into_iter()
        .map(|name| {
            let labels = seen[name].last().unwrap();
            let measurements = labels
                .iter()
                .filter(|label| {
                    label.starts_with("Safe ")
                        || label.starts_with("Placed ")
                        || label.starts_with('#')
                })
                .cloned()
                .collect();
            (name, measurements)
        })
        .collect()
}

#[test]
#[ignore = "drives two account apps on fresh Simulators"]
fn an_account_page_covers_the_screen_only_when_requested() {
    let idp = provider(0, "acct-a");
    let driver = Driver::build();
    let run = |fit: &str| {
        let account = product_of(port(&idp), OPTIONS, |_| PAGES.replace("FIT", fit));
        // Each variant needs an empty Keychain and a fresh sign-in prompt.
        let device = simulator::Simulator::fresh_named("x-ios-account-cover").unwrap();
        device.install(&account).unwrap();
        let drive = |enter: &[&str], restored: &[&str]| {
            let script = [
                &["launch"],
                enter,
                &["tap Place home", "see home", "ink clock"],
                &["tap Open next", "tap Place next", "see next"],
                &["tap Open sheet", "tap Place box", "see sheet"],
                &["launch"],
                restored,
                &["type Draft=a", "tap Place home", "see keys"],
            ];
            placed(&driver.drive(&device, &account.identifier, &script.concat()))
        };
        let first = drive(&[], &[]);
        let signed_in = "wait Signed in as acct-a";
        let enter = ["tap Sign in", "sheet required", signed_in];
        assert_eq!(drive(&enter, &[signed_in]), first, "after sign-in, {fit}");
        for (page, id) in [
            ("home", "home"),
            ("next", "next"),
            ("sheet", "box"),
            ("keys", "home"),
        ] {
            let labels = &first[page];
            assert!(
                labels[1].starts_with(&format!("Placed {id} from ")),
                "{labels:?}"
            );
        }
        first
    };
    let cover = run(r#"viewport-fit="cover""#);
    let automatic = run("");
    let insets = &cover["home"][0];
    let mut edges = insets.strip_prefix("Safe ").unwrap().split_whitespace();
    let top: f32 = edges.next().unwrap().parse().unwrap();
    let bottom: f32 = edges.next().unwrap().parse().unwrap();
    assert!(top > 0. && bottom > 0., "{insets}");
    assert_eq!(cover["clock"][0], "#000080");
    for page in ["home", "next", "sheet"] {
        assert_eq!(&cover[page][0], insets, "{page}");
        assert_eq!(automatic[page][0], "Safe 0 0", "{page}");
    }
    let height = |labels: &[String]| -> f32 {
        labels[1]
            .split_whitespace()
            .last()
            .unwrap()
            .parse()
            .unwrap()
    };
    assert_eq!(
        height(&cover["home"]),
        height(&automatic["home"]) + top + bottom
    );
    assert_eq!(height(&cover["next"]), height(&cover["home"]));
    assert_eq!(height(&cover["keys"]), height(&automatic["keys"]) + top);
    assert!(height(&cover["keys"]) < height(&cover["home"]));
}
