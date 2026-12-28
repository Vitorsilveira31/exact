//! A JPEG above four megapixels, reduced while it decodes (LLP 1231.000 D3).
#[path = "../../tests/photos/large.rs"]
mod large;
use exact_linux_api::{own_still, raster, still, Still};
use large::*;
use std::alloc::{GlobalAlloc, Layout, System};
use std::sync::atomic::{AtomicUsize, Ordering::Relaxed};
use std::sync::Mutex;

/// Counts the bytes that the decoder and its threads hold.
struct Counted;
static HELD: AtomicUsize = AtomicUsize::new(0);
static PEAK: AtomicUsize = AtomicUsize::new(0);
/// The tests of this file share the counts.
static ONE: Mutex<()> = Mutex::new(());

unsafe impl GlobalAlloc for Counted {
    unsafe fn alloc(&self, layout: Layout) -> *mut u8 {
        PEAK.fetch_max(
            HELD.fetch_add(layout.size(), Relaxed) + layout.size(),
            Relaxed,
        );
        System.alloc(layout)
    }

    unsafe fn dealloc(&self, at: *mut u8, layout: Layout) {
        HELD.fetch_sub(layout.size(), Relaxed);
        System.dealloc(at, layout)
    }
}

#[global_allocator]
static COUNTED: Counted = Counted;

fn peak<T>(run: impl FnOnce() -> T) -> (T, usize) {
    let before = HELD.load(Relaxed);
    PEAK.store(before, Relaxed);
    let result = run();
    (result, PEAK.load(Relaxed) - before)
}

fn size(still: &Still) -> (u32, u32) {
    (still.raster.width, still.raster.height)
}

#[test]
fn seeded_a_large_jpeg_is_upright_and_as_small_as_its_box_allows() {
    let _one = ONE.lock();
    let photo = jpeg(4000, 3000);
    assert!(raster(&photo).is_err());
    for (orientation, corners) in (1..).zip(TURNED) {
        let upright = |(w, h)| if orientation > 4 { (h, w) } else { (w, h) };
        let bytes = turned(&photo, orientation);
        let got = still(&bytes, upright((800, 600))).unwrap();
        assert_eq!(got.natural, upright((4000, 3000)), "{orientation}");
        assert_eq!(size(&got), upright((1000, 750)), "{orientation}");
        assert!(got.more);
        let (w, h) = size(&got);
        let ends = [(0, 0), (w - 1, 0), (0, h - 1), (w - 1, h - 1)];
        for ((x, y), corner) in ends.into_iter().zip(corners) {
            let at = ((y * w + x) * 4) as usize;
            let pixel = [0, 1, 2].map(|i| got.raster.rgba[at + i]);
            assert!(near(pixel, corner), "{orientation} at {x},{y}: {pixel:?}");
        }
    }
    let step = |cover| size(&still(&photo, cover).unwrap());
    assert_eq!(step((500, 375)), (500, 375));
    assert_eq!(step((501, 1)), (1000, 750));
    assert_eq!(step((1, 751)), (2000, 1500));
    let most = still(&photo, (u32::MAX, u32::MAX)).unwrap();
    assert_eq!((size(&most), most.more), ((2000, 1500), false));
    // The app's own picture can still be whole.
    let whole = own_still(&photo, (4000, 3000)).unwrap();
    assert_eq!((size(&whole), whole.more), ((4000, 3000), false));
    assert!(own_still(&photo, (800, 600)).unwrap().more);
}

#[test]
fn seeded_a_reduced_decode_never_holds_the_frame() {
    let _one = ONE.lock();
    const MIB: usize = 1 << 20;
    let photo = jpeg(4000, 3000);
    // In RGBA the whole picture takes 46 MiB.
    let (got, held) = peak(|| still(&photo, (800, 600)).unwrap());
    assert_eq!(size(&got), (1000, 750));
    eprintln!("12 megapixels for 800 x 600: {held} bytes");
    assert!(held < 16 * MIB, "{held}");
    let (refused, held) = peak(|| still(&framed(&photo, 0xc2, 4000, 3000), (1, 1)));
    assert!(refused.is_err());
    assert!(
        held < photo.len() + MIB,
        "a refusal decodes nothing: {held}"
    );
}

#[test]
fn seeded_a_refusal_names_the_limit() {
    let _one = ONE.lock();
    let photo = jpeg(64, 64);
    let reason = |bytes: &[u8]| still(bytes, (1, 1)).err().unwrap();
    let wide = reason(&framed(&photo, 0xc0, 8192, 8193));
    assert!(wide.contains("8192 by 8193") && wide.contains("64 megapixels"));
    let progressive = reason(&framed(&photo, 0xc2, 4000, 3000));
    assert!(progressive.contains("4 megapixels for a progressive"));
    let long = reason(&framed(&photo, 0xc2, 9000, 100));
    assert!(long.contains("9000 by 100") && long.contains("8192 on a side"));
    let heavy = reason(&framed(&padded(&photo, 9 << 20), 0xc2, 64, 64));
    assert!(heavy.contains("8 MiB") && !heavy.contains("megapixels"));
    let own = own_still(&framed(&photo, 0xc2, 6000, 4000), (1, 1)).err();
    assert!(own.unwrap().contains("16 megapixels for a progressive"));
    assert!(reason(&vec![0; (32 << 20) + 1]).contains("32 MiB"));
    let large = jpeg(4000, 3000);
    assert!(still(&large[..large.len() / 2], (1, 1)).is_err());
    // What a phone appends is no damage.
    let mut trailed = large.clone();
    trailed.extend(b"a phone's own records");
    assert!(still(&trailed, (1, 1)).is_ok());
    let own = own_still(&trailed, (4000, 3000)).unwrap();
    assert_eq!(size(&own), (4000, 3000));
}

#[test]
fn seeded_a_small_picture_has_the_same_pixels_as_before() {
    let _one = ONE.lock();
    let photo = turned(&jpeg(400, 300), 6);
    let before = raster(&photo).unwrap();
    let got = still(&photo, (10, 10)).unwrap();
    assert!(got.raster.rgba == before.rgba);
    assert_eq!((got.natural, got.more), ((300, 400), false));
    // A camera appends its records, or a second picture with an end of its own.
    for records in [b"a camera's own records".to_vec(), jpeg(8, 8)] {
        let trailed = [&photo[..], &records].concat();
        assert!(raster(&trailed).unwrap().rgba == before.rgba);
        assert!(own_still(&trailed, (10, 10)).unwrap().raster.rgba == before.rgba);
    }
}

#[test]
fn seeded_the_end_of_a_thumbnail_is_not_the_end_of_the_photo() {
    let _one = ONE.lock();
    for (w, h) in [(400, 300), (4000, 3000)] {
        let photo = previewed(&jpeg(w, h), &jpeg(16, 16));
        assert!(still(&photo, (80, 60)).is_ok());
        for cut in [photo.len() * 2 / 3, photo.len() - 2] {
            let refused = still(&photo[..cut], (80, 60)).err();
            assert_eq!(
                refused.as_deref(),
                Some("the JPEG is incomplete"),
                "{w} {cut}"
            );
        }
    }
}
