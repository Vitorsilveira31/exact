//! The functions through which the Swift code of both hosts reads the language of a text.

pub const HEADER: &str = "\
typedef struct { uint32_t node, tag_offset, tag_count; } ExactTextLanguage;
const ExactTextLanguage *exact_revision_text_languages(const void *, size_t *);
const uint8_t *exact_snapshot_text_language(const void *, uint32_t, size_t *);
";

/// The shared host with images has a scene of another type, whose functions have names of
/// their own.
pub(super) fn emit(images: bool, header: &mut String, swift: &mut String) {
    if !images {
        return header.push_str(HEADER);
    }
    *header += &HEADER.replace(" *exact_", " *exact_images_");
    *swift += "\
let exact_revision_text_languages = exact_images_revision_text_languages
let exact_snapshot_text_language = exact_images_snapshot_text_language
";
}

#[cfg(test)]
mod tests {
    #[test]
    fn a_host_with_images_reads_languages_in_its_own_scene() {
        for images in [false, true] {
            let (mut header, mut swift) = Default::default();
            super::emit(images, &mut header, &mut swift);
            for name in ["revision_text_languages", "snapshot_text_language"] {
                let read = format!("exact_images_{name}");
                assert_eq!(header.contains(&format!("*{read}(")), images, "{header}");
                assert_eq!(
                    header.contains(&format!("*exact_{name}(")),
                    !images,
                    "{header}"
                );
                let shim = format!("let exact_{name} = {read}\n");
                assert_eq!(swift.contains(&shim), images, "{swift}");
            }
        }
    }
}
