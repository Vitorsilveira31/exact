//! One DirectWrite collection for each instance of a packed face. A collection of one font
//! makes the declared weight and slant decide, whatever names the file gives itself.
use super::nearest;
use crate::labels::generic;
use exact_plan::{Plan, StackMemberKind};
use exact_windows_editor::tsf::{Font, FontList};
use std::{
    collections::{BTreeMap, HashMap},
    sync::Mutex,
};
use windows::{
    core::{Interface, Result, BOOL, HSTRING, PCWSTR},
    Win32::{Foundation::DWRITE_E_NOFONT, Graphics::DirectWrite::*},
};

/// The factory owns this registration. Isolate it so that lists and layouts can outlive
/// the set without leaving the app's files registered in the shared factory.
struct Loader {
    factory: IDWriteFactory6,
    files: IDWriteInMemoryFontFileLoader,
}

impl Loader {
    fn new() -> Result<Self> {
        unsafe {
            let factory: IDWriteFactory6 = DWriteCreateFactory(DWRITE_FACTORY_TYPE_ISOLATED)?;
            let files = factory.CreateInMemoryFontFileLoader()?;
            factory.RegisterFontFileLoader(&files)?;
            Ok(Self { factory, files })
        }
    }

    fn open(&self, bytes: &[u8]) -> Result<File> {
        unsafe {
            // Without an owner DirectWrite copies the bytes.
            let (data, size) = (bytes.as_ptr().cast(), bytes.len() as u32);
            let file =
                self.files
                    .CreateInMemoryFontFileReference(&self.factory, data, size, None)?;
            let font = self.factory.CreateFontResource(&file, 0)?;
            let mut axes = Vec::new();
            if font.HasVariations().as_bool() {
                let count = font.GetFontAxisCount() as usize;
                let mut ranges = vec![Default::default(); count];
                let mut values = vec![Default::default(); count];
                font.GetFontAxisRanges(&mut ranges)?;
                font.GetDefaultFontAxisValues(&mut values)?;
                let paired = values.into_iter().filter_map(|v: DWRITE_FONT_AXIS_VALUE| {
                    let mut ranges = ranges.iter();
                    let range = ranges.find(|r: &&DWRITE_FONT_AXIS_RANGE| r.axisTag == v.axisTag);
                    Some((v, *range?))
                });
                axes = paired.collect();
            }
            // Exercise the same collection and name lookup as layout before accepting the file.
            let checked = instance(&self.factory, &file, &[])?;
            checked.font.CreateFontFace()?;
            Ok(File { file, axes })
        }
    }
}

#[derive(Clone)]
struct File {
    file: IDWriteFontFile,
    /// Each axis of a variable font at its default, and its range.
    axes: Vec<(DWRITE_FONT_AXIS_VALUE, DWRITE_FONT_AXIS_RANGE)>,
}

struct Face {
    weights: [u16; 2],
    italic: bool,
    file: File,
}

enum Member {
    Packed(usize),
    System(HSTRING),
}

pub struct Set {
    /// The declared faces of each family of the plan.
    families: Vec<Vec<Face>>,
    stacks: Vec<Vec<Member>>,
    system: IDWriteFontCollection,
    /// A list by its number, weight, slant and, where a font has optical sizes, the size.
    lists: Mutex<HashMap<(u16, u16, bool, u32), FontList>>,
    optical: bool,
    factory: IDWriteFactory6,
}

impl Set {
    pub fn new(
        plan: &Plan,
        files: &BTreeMap<String, Vec<u8>>,
    ) -> std::result::Result<Self, String> {
        let failed = |e: windows::core::Error| format!("Windows cannot open packed fonts: {e}");
        let loader = Loader::new().map_err(failed)?;
        let mut open = BTreeMap::new();
        for face in &plan.faces {
            let source = plan.str(face.source);
            if !open.contains_key(source) {
                let file = loader
                    .open(&files[source])
                    .map_err(|e| format!("Windows cannot read the font `{source}`: {e}"))?;
                open.insert(source, file);
            }
        }
        let faces = |family: &exact_plan::FamiliesRow| {
            let faces = family.faces.iter().map(|id| plan.face(id));
            let face = |face: &exact_plan::FacesRow| Face {
                weights: [face.weight, face.weight_max],
                italic: face.italic,
                file: open[plan.str(face.source)].clone(),
            };
            faces.map(face).collect()
        };
        let member = |id| {
            let member = plan.stack_member(id);
            match member
                .family
                .filter(|_| member.kind == StackMemberKind::Family)
            {
                Some(id) if plan.familie(id).faces.len != 0 => Member::Packed(id.0 as usize),
                Some(id) => Member::System(plan.str(plan.familie(id).name).into()),
                // The plan's first stacks are the generic families in this order.
                None => {
                    let name = generic((member.kind as u16).saturating_sub(1));
                    Member::System(HSTRING::from_wide(unsafe { name.as_wide() }))
                }
            }
        };
        let stacks = plan.stacks.iter();
        let mut system = None;
        let factory = loader.factory.cast::<IDWriteFactory>();
        factory
            .and_then(|f| unsafe { f.GetSystemFontCollection(&mut system, false) })
            .map_err(failed)?;
        Ok(Self {
            families: plan.families.iter().map(faces).collect(),
            stacks: stacks
                .map(|s| s.members.iter().map(member).collect())
                .collect(),
            system: system.ok_or("Windows has no font collection")?,
            lists: Mutex::default(),
            optical: open.values().any(|file| {
                let mut axes = file.axes.iter();
                axes.any(|(value, _)| value.axisTag == DWRITE_FONT_AXIS_TAG_OPTICAL_SIZE)
            }),
            factory: loader.factory,
        })
    }

    pub fn list(&self, stack: u16, weight: u16, italic: bool, size: f32) -> Result<FontList> {
        let sized = if self.optical { size.to_bits() } else { 0 };
        let key = (stack, weight, italic, sized);
        let mut lists = self.lists.lock().unwrap();
        if let Some(list) = lists.get(&key) {
            return Ok(list.clone());
        }
        let mut fonts = Vec::new();
        for member in self.stacks.get(usize::from(stack)).into_iter().flatten() {
            match member {
                Member::Packed(family) => {
                    fonts.push(self.packed(&self.families[*family], weight, italic, size)?);
                }
                Member::System(name) => fonts.extend(self.installed(name, weight, italic)?),
            }
        }
        if fonts.is_empty() {
            let name = HSTRING::from_wide(unsafe { generic(0).as_wide() });
            fonts.extend(self.installed(&name, weight, italic)?);
        }
        let list = FontList::new(fonts).ok_or(DWRITE_E_NOFONT)?;
        // A size that a page animates adds a list each frame.
        if lists.len() == 256 {
            lists.clear();
        }
        lists.insert(key, list.clone());
        Ok(list)
    }

    fn packed(&self, faces: &[Face], weight: u16, italic: bool, size: f32) -> Result<Font> {
        let known = faces.iter().map(|face| (face.weights, face.italic));
        let face = &faces[nearest(known, weight, italic).ok_or(DWRITE_E_NOFONT)?];
        let drawn = weight.clamp(face.weights[0], face.weights[1]);
        let slanted = italic || face.italic;
        let has_italic = face.file.axes.iter().any(|(axis, range)| {
            axis.axisTag == DWRITE_FONT_AXIS_TAG_ITALIC && range.maxValue >= 1.
        });
        let axes = face.file.axes.iter().map(|&(mut value, range)| {
            let wanted = match value.axisTag {
                DWRITE_FONT_AXIS_TAG_WEIGHT => f32::from(drawn),
                DWRITE_FONT_AXIS_TAG_OPTICAL_SIZE => size,
                DWRITE_FONT_AXIS_TAG_ITALIC => f32::from(u8::from(slanted)),
                DWRITE_FONT_AXIS_TAG_SLANT if slanted && !has_italic => -14.,
                _ => value.value,
            };
            value.value = wanted.max(range.minValue).min(range.maxValue);
            value
        });
        let axes: Vec<_> = axes.collect();
        let mut font = instance(&self.factory, &face.file.file, &axes)?;
        // In a collection of one, a face marked bold or oblique can still draw regular
        // glyphs. Ask the layout to simulate only the styles the face cannot supply.
        if weight >= 600 && drawn < 600 {
            font.weight = DWRITE_FONT_WEIGHT_BOLD;
        }
        let tilted = axes
            .iter()
            .any(|v| v.axisTag == DWRITE_FONT_AXIS_TAG_SLANT && v.value != 0.);
        if italic && !face.italic && !has_italic && !tilted {
            font.slant = DWRITE_FONT_STYLE_OBLIQUE;
        }
        Ok(font)
    }

    /// A family of the system, or none if this computer lacks it.
    fn installed(&self, name: &HSTRING, weight: u16, italic: bool) -> Result<Option<Font>> {
        let (mut at, mut exists) = (0, BOOL(0));
        let weight = DWRITE_FONT_WEIGHT(weight.into());
        let slant = match italic {
            true => DWRITE_FONT_STYLE_ITALIC,
            false => DWRITE_FONT_STYLE_NORMAL,
        };
        unsafe {
            self.system
                .FindFamilyName(PCWSTR(name.as_ptr()), &mut at, &mut exists)?;
            if !exists.as_bool() {
                return Ok(None);
            }
            let family = self.system.GetFontFamily(at)?;
            let font = family.GetFirstMatchingFont(weight, DWRITE_FONT_STRETCH_NORMAL, slant)?;
            Ok(Some(Font {
                collection: self.system.clone(),
                family: name.clone(),
                weight,
                slant,
                font,
            }))
        }
    }
}

fn instance(
    factory: &IDWriteFactory6,
    file: &IDWriteFontFile,
    axes: &[DWRITE_FONT_AXIS_VALUE],
) -> Result<Font> {
    unsafe {
        let instance =
            factory.CreateFontFaceReference(file, 0, DWRITE_FONT_SIMULATIONS_NONE, axes)?;
        let fonts = factory.cast::<IDWriteFactory3>()?;
        let builder = fonts.CreateFontSetBuilder()?;
        builder.AddFontFaceReference2(&instance)?;
        let collection = fonts.CreateFontCollectionFromFontSet(&builder.CreateFontSet()?)?;
        let collection: IDWriteFontCollection = collection.cast()?;
        let family = collection.GetFontFamily(0)?;
        let font = family.GetFont(0)?;
        let names = family.GetFamilyNames()?;
        if names.GetCount() == 0 {
            return Err(DWRITE_E_NOFONT.into());
        }
        let mut name = vec![0; names.GetStringLength(0)? as usize + 1];
        names.GetString(0, &mut name)?;
        name.pop();
        Ok(Font {
            family: HSTRING::from_wide(&name),
            weight: font.GetWeight(),
            slant: font.GetStyle(),
            collection,
            font,
        })
    }
}

#[test]
fn seeded_apps_register_their_files_in_distinct_factories() -> Result<()> {
    let first = Loader::new()?;
    let second = Loader::new()?;
    assert_ne!(first.factory, second.factory);
    Ok(())
}
