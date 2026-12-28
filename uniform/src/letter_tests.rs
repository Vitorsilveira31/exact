use super::*;
use crate::{
    Face, Pictures, Scheme, Vectors, lower,
    tests::{run, written},
};
use exact_layout::FontStyle;
use exact_painted::Drawing;

/// "II", 9.3 points apart, as the platform's font 7 has it.
fn lent() -> (Drawing, LetterKey) {
    let mut text = written("II", &FontStyle::default());
    let run = run(&mut text);
    run.face_index = Face::lent(7).index();
    (run.glyphs[0].x, run.glyphs[1].x) = (0., 9.3);
    let key = LetterKey {
        face: run.face_index,
        size: run.size_bits,
        glyph: run.glyphs[0].gid,
    };
    (text, key)
}

fn items(text: Drawing, pictures: &Pictures) -> Result<Vec<Item>, String> {
    let vectors = Vectors::default();
    lower(&[text], &[], pictures, &vectors, Scheme::Light, 2.).map(|page| page.items)
}

#[test]
fn a_form_of_the_platforms_font_is_drawn_from_the_pen() {
    let (text, key) = lent();
    let mut pictures = Pictures::default();
    let square = [(1., -8.), (4., -8.), (4., 0.), (1., 0.)];
    let form = std::iter::once(Seg::Move(1., 0.)).chain(square.map(|(x, y)| Seg::Line(x, y)));
    pictures.letter(key, Letter::Form(form.collect()));
    let items = items(text, &pictures).unwrap();
    let [Item::Outlined(first), Item::Outlined(second)] = &items[..] else {
        panic!("not two outlines: {items:?}")
    };
    let mask = first.outline.rasterize().unwrap();
    assert_eq!(
        (mask.left, mask.top, mask.width, mask.height),
        (2, -16, 6, 16)
    );
    assert!(mask.coverage.iter().all(|&part| part == 255));
    // 9.3 points are 18 and a half device pixels to the nearest quarter, so half of its first
    // column is covered.
    assert_eq!(second.origin[0] - first.origin[0], 18);
    let mask = second.outline.rasterize().unwrap();
    assert_eq!((mask.width, mask.coverage[0]), (7, 128));
    // An outline is known by its glyph and by the part of a pixel that it stands on.
    assert_ne!(first.outline, second.outline);
}

#[test]
fn a_letter_with_colours_is_a_picture_from_a_whole_pixel() {
    let (text, key) = lent();
    let mut pictures = Pictures::default();
    let number = pictures.insert("letter", [48, 48]);
    pictures.letter(key, Letter::Picture(number, [0.2, -14., 16.2, 2.]));
    let items = items(text, &pictures).unwrap();
    let [Item::Image(first), Item::Image(second)] = &items[..] else {
        panic!("not two pictures: {items:?}")
    };
    // One raster serves both.
    assert_eq!((first.key, first.key.size), (second.key, [32, 32]));
    assert_eq!(second.shape.edges[0] - first.shape.edges[0], 18.);
}

#[test]
fn a_letter_without_ink_draws_nothing_and_one_not_given_is_refused() {
    let (text, key) = lent();
    let mut pictures = Pictures::default();
    let why = items(text.clone(), &pictures).unwrap_err();
    assert!(why.contains("a font that the host did not give"), "{why}");
    pictures.letter(key, Letter::Form([].into()));
    assert_eq!(items(text, &pictures).unwrap(), []);
}
