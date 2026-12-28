//! A list of product cards, drawn by the uniform renderer in a Mac window and scrolled by a
//! script. `README.md` says what it measures. Elsewhere it only says what the page takes.
mod list;
#[path = "../../../painted/tests/support/mod.rs"]
mod support;
#[cfg(target_os = "macos")]
mod tiled;
#[cfg(target_os = "macos")]
mod window;

#[cfg(target_os = "macos")]
fn main() {
    window::main();
}

#[cfg(not(target_os = "macos"))]
fn main() {
    use exact_uniform::{Item, Pictures, Scheme, Vectors, lower};
    let mut pictures = Pictures::default();
    for i in 0..list::CARDS {
        pictures.insert(&i.to_string(), [600, 800]);
    }
    let read = list::read();
    let started = std::time::Instant::now();
    let page = lower(
        &read.display,
        &read.clippers,
        &pictures,
        &Vectors::default(),
        Scheme::Light,
        2.,
    )
    .unwrap();
    println!(
        "{} items and {} clips, lowered in {:?}",
        page.items.len(),
        page.groups.len(),
        started.elapsed()
    );
    let photographs = list::photographs();
    let first = page.items.iter().find_map(|item| match item {
        Item::Image(image) => Some(image.key),
        _ => None,
    });
    let started = std::time::Instant::now();
    for photograph in &photographs {
        first.unwrap().resample(photograph);
    }
    let each = started.elapsed() / photographs.len() as u32;
    println!("a picture resampled in {each:?}");
}
