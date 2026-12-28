use super::is_outside;

#[test]
fn a_literal_file_outside_assets_is_refused_and_urls_and_bundled_paths_are_not() {
    for outside in [
        "public/logo.png",
        "logo.png",
        "./public/logo.png",
        "images/a/b.jpg",
        "assets/../public/logo.png",
        "../logo.png",
        "src/assets/logo.png",
        "public/clip.mp4",
        "assets\\logo.png",
        "assets/..",
    ] {
        assert!(is_outside(outside), "{outside} ships");
    }
    for fine in [
        "assets/logo.png",
        "./assets/logo.png",
        "assets/icons/star.svg",
        "deck/slide.png",
        "https://example.com/logo.png",
        "http://example.com/a.png",
        "symbol:heart",
        "symbol:sf/heart.text.square",
        "data:image/png;base64,iVBORw0",
        "app:/tmp/frame.jpg",
        "blob:abc",
        "/assets/photo.jpg",
        "gear",
        "",
    ] {
        assert!(!is_outside(fine), "{fine} is refused");
    }
}
