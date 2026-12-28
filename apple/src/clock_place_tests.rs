use super::*;

#[cfg(target_vendor = "apple")]
#[test]
fn the_format_tag_names_hours_that_the_region_does_not_have() {
    for (device, region, expected) in [
        ("en_US", "en-US", None),
        ("ja_JP", "ja-JP", None),
        ("en_US@hours=h23", "en-US", Some("en-US-u-hc-h23")),
        ("ja_JP@hours=h12", "ja-JP", Some("ja-JP-u-hc-h12")),
    ] {
        assert_eq!(
            hours::forced(hours::locale(device), region).as_deref(),
            expected
        );
    }
}

#[test]
fn the_format_tag_names_a_week_that_the_region_does_not_have() {
    use exact_plan::strings::with_first_day;
    for (weekday, device, region, expected) in [
        (1, "en_US", "en-US", "en-US"),
        (2, "en_US", "en-US", "en-US-u-fw-mon"),
        (2, "en_US", "en-US-u-hc-h23", "en-US-u-fw-mon-hc-h23"),
        (2, "de_DE@calendar=gregorian", "de-DE", "de-DE"),
        (7, "de_DE", "de-DE", "de-DE-u-fw-sat"),
        (0, "de_DE", "de-DE", "de-DE"),
    ] {
        let day = chosen_day(weekday, device);
        assert_eq!(with_first_day(region, day), expected, "{weekday} {device}");
    }
    let chosen = locales("en_US", 2).unwrap();
    assert_eq!(chosen, ("en-US".into(), "en-US-u-fw-mon".into()));
}

#[test]
fn mac_locale_requires_both_tags() {
    let good = "en-US-u-hc-h23";
    assert_eq!(
        locale_pair("de-AT", good),
        Some(("de-AT".into(), good.into()))
    );
    for bad in ["de--AT", "bad tag", "12-CA", "", "abcdefghijk"] {
        assert_eq!(locale_pair(bad, good), None);
        assert_eq!(locale_pair("de-AT", bad), None);
    }
}

#[cfg(all(target_vendor = "apple", exact_localized))]
#[test]
fn preferred_languages_survive_an_invalid_locale() {
    let mut facts = exact_core_plan::host_facts::HostFacts::default();
    let languages = cf::languages();
    assert!(!languages.is_empty());
    for identifier in ["", "en_JP"] {
        apply(&mut facts, ("UTC", identifier, 0));
        assert_eq!(facts.preferred_languages, languages);
    }
    assert_eq!(facts.locale, "en-JP");
}

#[cfg(unix)]
#[test]
fn formats_use_the_language_and_the_hours_of_the_device() {
    use crate::tests::{presented, Measured};
    use exact_core_plan::host_facts::HostFacts;
    let app = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../semantics/corpus/localized-formats/formats.contract");
    let plan = contract::compile_path_source(
        &app,
        r#"component App:
  derive day = `${formatDate("2026-12-24", 0, "weekday-narrow")} ${formatDate("2026-12-24", 0, "weekday")}`
  derive days = formatDateRange("2026-12-24", "2026-12-26", "medium")
  view:
    text `${day} ${formatTime(46800000, 0, "short")} ${days}`
"#,
    )
    .unwrap()
    .encode();
    type Place = fn(&mut HostFacts) -> Result<(f64, f64), &'static str>;
    fn put(
        facts: &mut HostFacts,
        language: &str,
        format: &str,
    ) -> Result<(f64, f64), &'static str> {
        facts.preferred_languages = vec![language.into()];
        facts.format_locale = format.into();
        Ok((0., 0.))
    }
    let places: [(Place, &str); 3] = [
        (
            |facts| put(facts, "de-DE", "de-DE"),
            "D Donnerstag 13:00 24.–26.12.2026",
        ),
        (
            |facts| put(facts, "de-DE", "de-DE-u-hc-h12"),
            "D Donnerstag 01:00 PM 24.–26.12.2026",
        ),
        (
            |facts| put(facts, "fr-FR", "fr-FR"),
            "J jeudi 13:00 24–26 déc. 2026",
        ),
    ];
    for (place, expected) in places {
        let mut session =
            crate::Session::boot::<false>(&plan, 1, 390., 700., 17., Box::new(Measured)).unwrap();
        let loaded = session.engine().unwrap();
        loaded.engine.set_wall_clock(place);
        assert!(session.open("/"), "{}", session.error);
        assert_eq!(crate::tests::drawn(&presented(&mut session)), expected);
    }
}

#[cfg(unix)]
#[test]
fn an_ordinary_session_projects_the_account_fixture_clock() {
    use crate::{tests::Measured, Session};
    use exact_engine_api::Engine;
    use exact_plan::Value;
    let bytes = contract::compile(
        r#"type Clock = { timeZone: string, locale: string, firstDayOfWeek: number, epochAtZero: number }
component App:
  resource wall = exactTime() as shape Clock
  view:
    text wall.timeZone
"#,
    ).unwrap().encode();
    let mut session =
        Session::boot::<false>(&bytes, 1, 390., 700., 17., Box::new(Measured)).unwrap();
    let loaded = session.engine().unwrap();
    loaded.engine.set_wall_clock(|facts| {
        apply(facts, ("Asia/Tokyo", "en_US", 2));
        Ok((1_700_000_000_000., 540.))
    });
    loaded.open("/").unwrap();
    assert_eq!(
        loaded.engine.resource_by_name("wall"),
        Some(&Value::record(vec![
            Value::str("Asia/Tokyo"),
            Value::str("en-US"),
            Value::Number(1.),
            Value::Number(1_700_000_000_000.),
        ]))
    );
}
