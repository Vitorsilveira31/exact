use super::inline_observer;
use exact_apple_tool::{
    build::{self, Options},
    simulator::{simctl, Simulator},
    Result,
};

/// A release build without live regions, test identifiers or keyboard shortcuts.
fn plain() -> String {
    let source = include_str!("banner.contract");
    let page = source.split("      dialog id=").next().unwrap();
    [
        " role=\"status\" testId=\"saved\"",
        " aria-keyshortcuts=\"Mod+U\"",
        "  action reset:\n    showPopover(\"reset\")\n",
        "      button \"Settings\" command=\"show-modal\" commandfor=\"settings\"\n",
    ]
    .iter()
    .fold(page.to_owned(), |text, part| text.replacen(part, "", 1))
}

#[test]
#[ignore = "reads the banners of a page and of a dialog through XCTest on a simulator"]
fn a_banner_is_reachable_beside_what_it_covers() -> Result<()> {
    let source = include_str!("banner.contract");
    let plain = plain();
    let token = format!("x-ios-banner-voiceover-{}", std::process::id());
    let mut device = Simulator::named_for_automation(&token)?;
    let result = [("banner", source, true), ("banner-plain", &plain, false)]
        .into_iter()
        .try_for_each(|(name, source, dialogs)| -> Result<()> {
            let out = tempfile::tempdir().map_err(|error| error.to_string())?;
            let entry = out.path().join("app.contract");
            std::fs::write(&entry, source).map_err(|error| error.to_string())?;
            let options = Options {
                simulator: true,
                development: dialogs,
                reference: false,
            };
            let product = build::build_app_core_from(options, name, &entry)?;
            inline_observer::install(&device.id, &product.bundle)?;
            let test = include_str!("Banner.swift")
                .replace("BUNDLE_ID", &product.identifier)
                .replace("LOG_TOKEN", &token)
                .replace("DIALOGS", &dialogs.to_string());
            inline_observer::observe(&device.id, out.path(), &test, "Test Case")?;
            if dialogs {
                assert_eq!(
                    announcements(&device.id, &token)?,
                    [
                        "Card saved",
                        "Settings were reset",
                        "Settings were reset",
                        "Up to date"
                    ]
                );
                assert_eq!(
                    announcements(&device.id, &format!("{token}-repeat"))?,
                    ["Card saved", "Card saved"]
                );
            }
            Ok(())
        });
    let deleted = device.delete();
    result?;
    deleted
}

/// What the app gave VoiceOver to say, in order.
fn announcements(device: &str, token: &str) -> Result<Vec<String>> {
    let post = format!("Exact status {token} post ");
    let log = simctl(&[
        "spawn",
        device,
        "log",
        "show",
        "--last",
        "30m",
        "--style",
        "compact",
        "--predicate",
        &format!("eventMessage BEGINSWITH \"{post}\""),
    ])?;
    Ok(log
        .lines()
        .filter_map(|line| Some(line.split_once(&post)?.1.to_owned()))
        .collect())
}
