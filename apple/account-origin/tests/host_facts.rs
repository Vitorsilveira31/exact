//! The first answers on either side of a change of login.
#![cfg(all(
    target_vendor = "apple",
    exact_wall_clock,
    exact_bundle_version,
    exact_page
))]
mod support;
use exact_apple_account_origin::Startup;
use exact_plan::Value;
use support::*;

#[test]
fn the_clock_and_bundle_reach_every_mount() {
    let world = World::local().with(true, &[
        ("  epochAtZero: number,", "  timeZone: string,\n  locale: string,\n  firstDayOfWeek: number,\n"),
        ("type Clock =", "type Build = { version: string, buildNumber: string }\n"),
        ("  resource wall =", "  resource binary = exactDelivery() as shape Build\n"),
        ("      if !signedIn && !pending", "      text binary.version + binary.buildNumber + wall.timeZone + wall.locale + wall.firstDayOfWeek.toString()\n"),
    ]);
    {
        let mut device = world.launch(Startup::Active);
        assert!(device.engine().wall_time().epoch_at_zero > 0.);
    }
    let mut launch = world.launching();
    launch.product.prepare = |engine| {
        engine.set_wall_clock(|facts| {
            facts.time_zone = "Asia/Tokyo".into();
            facts.locale = "en-US".into();
            facts.format_locale = "en-US-u-fw-mon".into();
            Ok((1700000000000., 540.))
        })
    };
    launch.product.delivery.version = "2.7.1".into();
    launch.product.delivery.build_number = "427".into();
    let mut host = world.launch_with(Startup::Active, launch);
    for account in [None, Some("acct-a"), Some("acct-b")] {
        if let Some(id) = account {
            host.sign_in(id);
            assert_eq!(host.account().1, id);
        }
        assert_eq!(
            host.engine().resource("binary"),
            Some(&Value::record(vec![Value::str("2.7.1"), Value::str("427")]))
        );
        assert_eq!(
            host.engine().resource("wall"),
            Some(&Value::record(vec![
                Value::str("Asia/Tokyo"),
                Value::str("en-US"),
                Value::Number(1.),
                Value::Number(1700000000000.)
            ]))
        );
        if account.is_some() {
            host.press("sign-out");
        }
    }
}

#[test]
fn a_hidden_account_pauses_live_work() {
    let world = World::new().with(
        false,
        &[
            (
                "type Clock =",
                "type Page = { visibilityState: string, hasFocus: bool }\n",
            ),
            (
                "  resource wall =",
                "  resource page = exactPage() as shape Page\n",
            ),
            ("  header \"Authorization\"", "  live\n"),
            (
                "      if !signedIn && !pending",
                "      text page.visibilityState + page.hasFocus.toString()\n",
            ),
        ],
    );
    let mut launch = world.launching();
    launch.product.prepare = |engine| engine.set_initial_page(|_| (false, true));
    let mut host = world.launch_with(Startup::Active, launch);
    host.sign_in("acct-a");
    assert_eq!(
        host.engine().resource("page"),
        Some(&Value::record(vec![
            Value::str("hidden"),
            Value::Bool(false)
        ]))
    );
    assert_eq!(host.carrier.bearers().len(), 0);
    use exact_apple_account_origin::{
        exact_account_view_free, exact_account_view_window_visibility, AccountOrigin,
    };
    for (focus, hidden, count) in [
        (true, false, 1),
        (false, false, 1),
        (false, true, 1),
        (false, false, 2),
        (true, false, 2),
    ] {
        // The view borrows this mount until freed, before the host pumps again.
        let view = unsafe { AccountOrigin::view(std::ptr::NonNull::from(&mut host.origin)) };
        let send = || unsafe { exact_account_view_window_visibility(view, focus, hidden) };
        assert_eq!(send(), 1);
        assert!(unsafe { exact_apple_account_origin::exact_account_view_wake(view, 0.) });
        assert_eq!(send(), 0);
        unsafe { exact_account_view_free(view) };
        host.settle();
        let state = if hidden { "hidden" } else { "visible" };
        assert_eq!(
            host.engine().resource("page"),
            Some(&Value::record(vec![Value::str(state), Value::Bool(focus)]))
        );
        assert_eq!(host.carrier.bearers().len(), count, "{focus} {hidden}");
    }
}

#[test]
fn the_clock_and_bundle_open_each_partition_in_the_second_language() {
    // Core Foundation reads the process arguments before the first test runs.
    let name = "the_clock_and_bundle_open_each_partition_in_the_second_language";
    if !std::env::args().any(|arg| arg == "-AppleLanguages") {
        let status = std::process::Command::new(std::env::current_exe().unwrap())
            .args([
                "--exact",
                name,
                "--",
                "-AppleLanguages",
                "(ja, de-AT)",
                "-AppleLocale",
                "en_US",
            ])
            .status()
            .unwrap();
        assert!(status.success());
        return;
    }
    let mut world = World::local();
    let text = source(world.port, true).replacen(
        "    column gap=8:",
        "    column gap=8:\n      text t(\"greeting\")",
        1,
    );
    world.app = compile_with_strings(
        world.port,
        text,
        &[
            ("en", r#"{"greeting":"Hello"}"#),
            ("de", r#"{"greeting":"Hallo"}"#),
        ],
    );
    let mut host = world.launch(Startup::Active);
    host.sign_in("acct-a");
    assert_eq!(host.first.len(), 2);
    for view in host.first {
        assert!(
            view.frame.iter().any(|text| text == "Hallo"),
            "{:?}",
            view.frame
        );
    }
}
