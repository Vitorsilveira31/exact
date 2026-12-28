//! The fonts packed with an app (LLP 1271.007 D4). Nothing is installed: DirectWrite reads each
//! file from this program's memory.
#[cfg(windows)]
mod set;

use exact_plan::Plan;
use std::collections::BTreeMap;

/// What the declared faces and the plan's `font-family` lists draw with.
pub struct Fonts {
    #[cfg(windows)]
    set: set::Set,
}

impl Fonts {
    /// Whether the plan declares a font file.
    pub fn needed(plan: &Plan) -> bool {
        !plan.faces.is_empty()
    }

    /// Open every declared face of `plan` in `files`, which has them by their source.
    pub fn read(plan: &Plan, files: BTreeMap<String, Vec<u8>>) -> Result<Self, String> {
        for face in &plan.faces {
            let source = plan.str(face.source);
            if !files.contains_key(source) {
                return Err(format!("The app's package has no font `{source}`."));
            }
        }
        Ok(Self {
            #[cfg(windows)]
            set: set::Set::new(plan, &files)?,
        })
    }

    /// The fonts of the list that the plan numbers `stack`, at the size of the text.
    #[cfg(windows)]
    pub(crate) fn list(
        &self,
        stack: u16,
        weight: u16,
        italic: bool,
        size: f32,
    ) -> windows::core::Result<exact_windows_editor::tsf::FontList> {
        self.set.list(stack, weight, italic, size)
    }
}

/// The place of the face that draws a weight and slant, given the weights and slant of each
/// (<https://drafts.csswg.org/css-fonts-4/#font-style-matching>).
#[cfg_attr(not(windows), allow(dead_code))]
fn nearest(
    faces: impl Iterator<Item = ([u16; 2], bool)>,
    weight: u16,
    italic: bool,
) -> Option<usize> {
    let rank = |&(_, ([low, high], slanted)): &(usize, ([u16; 2], bool))| {
        let heavier = low > weight;
        let away = low.saturating_sub(weight) + weight.saturating_sub(high);
        // Above 500 look heavier first, and otherwise lighter. From 400 a weight up to 500
        // comes before both.
        let turn = match away {
            0 => 0,
            _ if heavier && weight >= 400 && low <= 500 => 0,
            _ => 1 + u8::from(heavier != (weight > 500)),
        };
        (slanted != italic, turn, away)
    };
    faces.enumerate().min_by_key(rank).map(|(at, _)| at)
}

#[cfg(test)]
mod tests {
    use super::nearest;

    #[test]
    fn seeded_a_weight_takes_the_face_that_css_picks() {
        let picks = |weight, all: &[u16]| {
            let faces = all.iter().map(|&w| ([w, w], false));
            all[nearest(faces, weight, false).unwrap()]
        };
        assert_eq!(picks(400, &[300, 500]), 500);
        assert_eq!(picks(440, &[400, 500]), 500);
        assert_eq!(picks(400, &[300, 600]), 300);
        assert_eq!(picks(500, &[400, 600]), 400);
        assert_eq!(picks(300, &[200, 310]), 200);
        assert_eq!(picks(350, &[400, 700]), 400);
        assert_eq!(picks(600, &[590, 900]), 900);
        assert_eq!(picks(800, &[400, 700]), 700);
    }

    #[test]
    fn seeded_a_range_covers_its_weights_and_the_slant_comes_first() {
        let faces = [([100, 900], false), ([700, 700], true)];
        let pick = |weight, italic| nearest(faces.into_iter(), weight, italic);
        assert_eq!(pick(650, false), Some(0));
        assert_eq!(pick(400, true), Some(1));
        assert_eq!(nearest([].into_iter(), 400, false), None);
    }
}
