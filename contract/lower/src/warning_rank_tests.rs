use super::one_scheme_line;

const SITE: &str =
    "app.contract:4:9 warning [lower-colour-one-scheme] `#111111` on `color` stays the same";

fn sites(lines: &[u32]) -> Vec<String> {
    lines
        .iter()
        .map(|l| SITE.replace(":4:9", &format!(":{l}:9")))
        .collect()
}

#[test]
fn the_one_line_names_three_sites_and_a_tokens_repair_is_jsons() {
    // As scripts/one-scheme.test.mjs says them: a mixed set's line, and tokens alone.
    let mixed = "app.contract:2:3 warning [lower-colour-one-scheme] these 5 colours stay the same in dark mode: name a role for each literal (each token's line says its own repair) or leave it unsaid.";
    assert_eq!(
        one_scheme_line(mixed, &sites(&[2, 4, 5, 7, 9])),
        "app.contract:2:9 warning [lower-colour-one-scheme] these 5 colours (app.contract:2, app.contract:4, app.contract:5, …) stay the same in dark mode: name a role for each literal (`contract build --json` says each token's repair) or leave it unsaid."
    );
    let tokens = "app.contract:2:3 warning [lower-colour-one-scheme] these 2 tokens are the same colour in light and dark: each line above says how to repair it";
    assert_eq!(
        one_scheme_line(tokens, &sites(&[2, 3])),
        "app.contract:2:9 warning [lower-colour-one-scheme] these 2 tokens (app.contract:2, app.contract:3) are the same colour in light and dark: `contract build --json` says how to repair each"
    );
    let literal = "app.contract:4:9 warning [lower-colour-one-scheme] these 2 literal colours stay the same in dark mode.";
    assert!(one_scheme_line(literal, &sites(&[4, 5])).ends_with(
        "these 2 literal colours (app.contract:4, app.contract:5) stay the same in dark mode. `contract build --json` names each."
    ));
}
