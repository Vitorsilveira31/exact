//! JPEGs of a phone's size. Each quarter has a colour of its own.
#![allow(dead_code)]
use image::{codecs::jpeg::JpegEncoder, ExtendedColorType::Rgb8};

const RED: [u8; 3] = [220, 30, 30];
const GREEN: [u8; 3] = [30, 180, 40];
const BLUE: [u8; 3] = [30, 40, 200];
const YELLOW: [u8; 3] = [230, 220, 40];

/// The upright corners for each value of Orientation (TIFF 6.0, section 8), from the top
/// left in reading order.
pub const TURNED: [[[u8; 3]; 4]; 8] = [
    [RED, GREEN, BLUE, YELLOW],
    [GREEN, RED, YELLOW, BLUE],
    [YELLOW, BLUE, GREEN, RED],
    [BLUE, YELLOW, RED, GREEN],
    [RED, BLUE, GREEN, YELLOW],
    [BLUE, RED, YELLOW, GREEN],
    [YELLOW, GREEN, BLUE, RED],
    [GREEN, YELLOW, RED, BLUE],
];

pub fn jpeg(w: u16, h: u16) -> Vec<u8> {
    let (wide, high) = (usize::from(w), usize::from(h));
    let row = |left: [u8; 3], right: [u8; 3]| {
        let mut row = left.repeat(wide / 2);
        row.extend(right.repeat(wide - wide / 2));
        row
    };
    let mut pixels = row(RED, GREEN).repeat(high / 2);
    pixels.extend(row(BLUE, YELLOW).repeat(high - high / 2));
    encoded(&pixels, w, h)
}

fn encoded(pixels: &[u8], w: u16, h: u16) -> Vec<u8> {
    let mut bytes = Vec::new();
    JpegEncoder::new(&mut bytes)
        .encode(pixels, w.into(), h.into(), Rgb8)
        .unwrap();
    bytes
}

/// Black and white columns, four pixels wide each. They are gray at 1/8.
pub fn striped(w: u16, h: u16) -> Vec<u8> {
    let columns = [[0; 12], [255; 12]].concat();
    encoded(&columns.repeat(usize::from(w / 8) * usize::from(h)), w, h)
}

/// Put an EXIF segment with this orientation before the picture.
pub fn turned(jpeg: &[u8], orientation: u8) -> Vec<u8> {
    let mut bytes = vec![0xff, 0xd8, 0xff, 0xe1, 0, 34];
    bytes.extend(b"Exif\0\0II*\0\x08\0\0\0\x01\0\x12\x01\x03\0\x01\0\0\0");
    bytes.extend([orientation, 0, 0, 0, 0, 0, 0, 0]);
    bytes.extend(&jpeg[2..]);
    bytes
}

/// Put an application segment with a thumbnail before the picture.
pub fn previewed(jpeg: &[u8], thumbnail: &[u8]) -> Vec<u8> {
    let length = (thumbnail.len() as u16 + 2).to_be_bytes();
    [&jpeg[..2], &[0xff, 0xe2], &length, thumbnail, &jpeg[2..]].concat()
}

/// Put comments before the picture until the file has more than `length` bytes.
pub fn padded(jpeg: &[u8], length: usize) -> Vec<u8> {
    let comment = [&[0xff, 0xfe, 0xff, 0xff][..], &[0; 0xfffd]].concat();
    let mut bytes = jpeg[..2].to_vec();
    bytes.extend(comment.repeat(length / comment.len() + 1));
    bytes.extend(&jpeg[2..]);
    bytes
}

/// Give a JPEG another size or kind of frame. Its header is what a reader checks first.
pub fn framed(jpeg: &[u8], marker: u8, w: u16, h: u16) -> Vec<u8> {
    let mut bytes = jpeg.to_vec();
    let at = bytes.windows(2).position(|p| p == [0xff, 0xc0]).unwrap();
    bytes[at + 1] = marker;
    bytes[at + 5..at + 7].copy_from_slice(&h.to_be_bytes());
    bytes[at + 7..at + 9].copy_from_slice(&w.to_be_bytes());
    bytes
}

pub fn near(a: [u8; 3], b: [u8; 3]) -> bool {
    a.iter().zip(b).all(|(a, b)| a.abs_diff(b) < 12)
}
