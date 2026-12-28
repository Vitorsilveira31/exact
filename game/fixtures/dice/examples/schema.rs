//! The shapes the page build reads, and the seed `page.mjs` states.
#[cfg(not(target_os = "android"))]
fn main() {
    exact_game_web::schema::print::<exact_game_dice::Dice>(exact_game_dice::SEED);
}

#[cfg(target_os = "android")]
fn main() {}
