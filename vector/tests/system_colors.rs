use exact_vector::{bake_appkit, bake_uikit, record::decode_runtime};

fn compile(theme: &str, paint: &str) -> exact_plan::Plan {
    let body = format!("component App:\n  view:\n    svg width=20 height=20:\n      rect width=20 height=20 {paint}\n");
    let theme = if theme.is_empty() { String::new() } else { format!("theme:\n  {theme}\n") };
    contract::compile(&(theme + &body)).unwrap()
}

/// The schema's place of `secondary-grouped-background`, plus one.
const CARD: u8 = 25;

#[test]
fn uikit_records_the_role_of_a_system_colour() {
    let bake = |theme: &str, value: &str| bake_uikit(&compile(theme, &format!("fill=\"{value}\""))).unwrap();
    let direct = bake("", "-exact-secondary-grouped-background");
    assert_eq!(bake_appkit(&compile("", "fill=\"-exact-secondary-grouped-background\"")).unwrap(), direct);
    assert_eq!(direct[12] & 32, 32);
    assert!(direct.windows(2).any(|w| w == [5, CARD]));
    assert_eq!(bake("card=\"-exact-secondary-grouped-background\"", "card"), direct);
    assert_eq!(bake("", "-EXACT-Secondary-Grouped-Background"), direct);
    // The same colours as a pair stay that pair. Its paint takes 9 bytes, and a role takes 2.
    let pair = bake("", "light-dark(#ffffff, #1c1c1e)");
    assert_eq!((pair[12] & 32, pair.len()), (0, direct.len() + 7));
    assert!(decode_runtime(&pair[12..]).is_ok() && decode_runtime(&direct[12..]).is_err());
    for paint in ["stroke=\"Canvas\" stroke-width=2", "color=\"Canvas\" fill=\"currentColor\"", "fill=\"canvas\""] {
        assert_eq!(bake_uikit(&compile("", paint)).unwrap()[12], 32, "{paint}");
    }
}

#[test]
fn a_design_colour_replaces_the_system_colour_of_its_role() {
    let theme = "-exact-label=\"#112233\"\n  ink=\"-exact-label\"";
    let own = bake_uikit(&compile("", "fill=\"#112233\"")).unwrap();
    for value in ["-exact-label", "ink"] {
        let bytes = bake_uikit(&compile(theme, &format!("fill=\"{value}\"")));
        assert_eq!(bytes.unwrap(), own, "{value}");
    }
}

#[test]
fn only_apple_hosts_draw_a_system_colour() {
    let role = compile("", "fill=\"-exact-secondary-grouped-background\"");
    for bake in [exact_vector::bake, exact_vector::bake_android] {
        assert!(bake(&role).unwrap_err().contains("-exact-secondary-grouped-background"));
    }
}

/// The engine gives a role that follows `accent-color` its pair, as it gives a bound paint its colour.
#[test]
fn a_role_that_follows_the_accent_is_a_bound_paint() {
    let drawn = |fill: &str| {
        let source = format!("component App:\n  state tint = \"#112233\"\n  action recolour:\n    tint = \"#445566\"\n  view:\n    column:\n      svg width=20 height=20:\n        rect width=20 height=20 fill={fill}\n      button \"Recolour\" press=recolour\n");
        contract::compile(&source).unwrap()
    };
    let (bound, role) = (drawn("tint"), |name: &str| drawn(&format!("\"{name}\"")));
    for name in ["AccentColor", "Highlight", "-exact-link", "-exact-symbol"] {
        assert_eq!(bake_uikit(&role(name)).unwrap(), bake_uikit(&bound).unwrap(), "{name}");
    }
    assert_eq!(bake_appkit(&role("AccentColor")).unwrap()[12], 32);
    // AppKit draws a link in a colour of its own, and the other renderers know no accent.
    assert_eq!(bake_appkit(&role("-exact-link")).unwrap()[12], 32);
    for bake in [exact_vector::bake, exact_vector::bake_android] {
        assert!(bake(&role("AccentColor")).is_err());
    }
}
