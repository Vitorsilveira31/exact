//! Device settings for session and collection clocks (LLP 1027.000.000).
#[cfg(any(target_vendor = "apple", test))]
use alloc::string::String;

#[cfg(any(exact_wall_clock, test))]
pub(crate) fn apply(
    facts: &mut exact_core_plan::host_facts::HostFacts,
    (zone, identifier, weekday): (&str, &str, isize),
) {
    // Match the length and character limits of the origin's Place. Only locale
    // identifiers use underscores as separators. A zone like St_Johns keeps its name.
    if !zone.is_empty()
        && zone.len() <= 64
        && zone
            .bytes()
            .all(|b| b.is_ascii_alphanumeric() || matches!(b, b'/' | b'_' | b'+' | b'-'))
    {
        facts.time_zone = zone.into();
    }
    if let Some((locale, format)) = locales(identifier, weekday) {
        facts.format_locale = format;
        facts.resolved_locale = locale.clone();
        facts.locale = locale;
    }
    #[cfg(all(exact_localized, target_vendor = "apple"))]
    {
        facts.preferred_languages = cf::languages();
    }
}

/// The display tag and the regional format, which names the hours and the week that a person
/// chose where the region has others.
#[cfg(any(exact_wall_clock, exact_localized, test))]
fn locales(identifier: &str, weekday: isize) -> Option<(String, String)> {
    let (locale, format) = regional(identifier)?;
    if exact_core_plan::FIRST_DAY {
        let day = chosen_day(weekday, identifier);
        let format = exact_plan::strings::with_first_day(&format, day);
        return Some((locale, format));
    }
    Some((locale, format))
}

/// The first day of the week, 1 for Monday to 7 for Sunday, where a person chose another than
/// the region of the device has. Otherwise 0. `weekday` is 1 for Sunday, as Core Foundation counts.
#[cfg(any(exact_wall_clock, exact_localized, test))]
fn chosen_day(weekday: isize, device: &str) -> u8 {
    let day = match weekday {
        1 => 7,
        2..=7 => weekday as u8 - 1,
        _ => return 0,
    };
    let region = device.split('@').next().unwrap_or("").replace('_', "-");
    if exact_plan::strings::first_day_of_week(&region) == day {
        0
    } else {
        day
    }
}

#[cfg(any(exact_wall_clock, exact_localized, test))]
fn regional(identifier: &str) -> Option<(String, String)> {
    #[cfg(all(exact_host_appkit, exact_localized))]
    if let Some(pair) = mac_locale() {
        return Some(pair);
    }
    let tag = identifier.split('@').next()?;
    valid_tag(tag).then(|| {
        let locale = tag.replace('_', "-");
        #[cfg(all(exact_localized, target_os = "ios"))]
        if exact_core_plan::FORMAT_HOURS {
            if let Some(format) = hours::forced(hours::current(), &locale) {
                return (locale, format);
            }
        }
        (locale.clone(), locale)
    })
}

#[cfg(all(target_vendor = "apple", not(exact_core_product)))]
pub fn collection_place() -> (String, Option<(String, String, Vec<String>)>) {
    let (zone, _identifier) = device();
    #[cfg(exact_localized)]
    let pair = {
        let languages = cf::languages();
        locales(&_identifier, first_weekday())
            .or_else(|| Some((languages.first()?.clone(), String::new())))
            .map(|(tag, format)| (tag, format, languages))
    };
    #[cfg(not(exact_localized))]
    let pair = None;
    (zone, pair)
}

#[cfg(any(exact_wall_clock, exact_localized, test))]
fn valid_tag(tag: &str) -> bool {
    let mut parts = tag.split(['_', '-']);
    let language = parts.next().unwrap_or_default();
    tag.len() <= 64
        && (2..=8).contains(&language.len())
        && language.bytes().all(|b| b.is_ascii_alphabetic())
        && parts.all(|s| (1..=8).contains(&s.len()) && s.bytes().all(|b| b.is_ascii_alphanumeric()))
}

#[cfg(target_vendor = "apple")]
pub use cf::device;
#[cfg(all(target_vendor = "apple", any(exact_wall_clock, exact_localized, test)))]
pub(super) use cf::first_weekday;

#[cfg(target_vendor = "apple")]
mod cf {
    use alloc::string::String;
    use core::ffi::{c_char, c_void, CStr};

    pub(super) type Ref = *const c_void;
    #[link(name = "CoreFoundation", kind = "framework")]
    unsafe extern "C" {
        fn CFTimeZoneCopyDefault() -> Ref;
        fn CFTimeZoneGetName(zone: Ref) -> Ref;
        pub(super) fn CFLocaleCopyCurrent() -> Ref;
        fn CFLocaleGetIdentifier(locale: Ref) -> Ref;
        fn CFStringGetLength(text: Ref) -> isize;
        fn CFStringGetCString(text: Ref, dst: *mut c_char, size: isize, encoding: u32) -> u8;
        pub(super) fn CFRelease(object: Ref);
        #[cfg(any(exact_wall_clock, exact_localized, test))]
        fn CFCalendarCopyCurrent() -> Ref;
        #[cfg(any(exact_wall_clock, exact_localized, test))]
        fn CFCalendarGetFirstWeekday(calendar: Ref) -> isize;
        #[cfg(exact_localized)]
        fn CFLocaleCopyPreferredLanguages() -> Ref;
        #[cfg(exact_localized)]
        fn CFArrayGetCount(array: Ref) -> isize;
        #[cfg(exact_localized)]
        fn CFArrayGetValueAtIndex(array: Ref, index: isize) -> Ref;
    }

    unsafe fn read(owner: Ref, get: unsafe extern "C" fn(Ref) -> Ref) -> Option<String> {
        if owner.is_null() {
            return None;
        }
        // SAFETY: the accessor borrows from the owned reference until release.
        unsafe {
            let name = string(get(owner));
            CFRelease(owner);
            name
        }
    }

    #[cfg(any(exact_wall_clock, exact_localized, test))]
    /// The day that starts the person's week, 1 for Sunday to 7 for Saturday, or 0 without a
    /// calendar or in an app that does not read it.
    pub fn first_weekday() -> isize {
        if !exact_core_plan::FIRST_DAY {
            return 0;
        }
        // SAFETY: a Copy function returns a retained calendar or null, released once.
        unsafe {
            let calendar = CFCalendarCopyCurrent();
            if calendar.is_null() {
                return 0;
            }
            let day = CFCalendarGetFirstWeekday(calendar);
            CFRelease(calendar);
            day
        }
    }

    pub(super) const UTF8: u32 = 0x0800_0100;

    pub(super) unsafe fn string(text: Ref) -> Option<String> {
        let mut bytes = [0u8; 256];
        // SAFETY: text is a borrowed CFString and the buffer is writable for its full length.
        let length = unsafe {
            if text.is_null()
                || CFStringGetCString(text, bytes.as_mut_ptr().cast(), bytes.len() as isize, UTF8)
                    == 0
            {
                return None;
            }
            CFStringGetLength(text)
        };
        let name = CStr::from_bytes_until_nul(&bytes).ok()?.to_str().ok()?;
        // A C string ending at an embedded NUL is only a prefix of the identifier.
        (name.encode_utf16().count() == length as usize).then(|| name.into())
    }

    #[cfg(exact_localized)]
    pub(super) fn languages() -> alloc::vec::Vec<String> {
        let mut tags = alloc::vec::Vec::new();
        // SAFETY: the copied array owns its language strings through the last read.
        unsafe {
            let list = CFLocaleCopyPreferredLanguages();
            if !list.is_null() {
                for i in 0..CFArrayGetCount(list) {
                    if let Some(tag) =
                        string(CFArrayGetValueAtIndex(list, i)).filter(|s| super::valid_tag(s))
                    {
                        tags.push(tag.replace('_', "-"));
                    }
                }
                CFRelease(list);
            }
        }
        tags
    }

    pub fn device() -> (String, String) {
        // SAFETY: each owned reference is paired with its own type's borrowing accessor.
        unsafe {
            (
                read(CFTimeZoneCopyDefault(), CFTimeZoneGetName).unwrap_or_default(),
                read(CFLocaleCopyCurrent(), CFLocaleGetIdentifier).unwrap_or_default(),
            )
        }
    }
}

/// The 24-Hour Time setting, where it gives a region other hours than its own.
#[cfg(any(
    all(exact_localized, target_os = "ios"),
    all(test, target_vendor = "apple")
))]
mod hours {
    use super::cf::{string, CFRelease, Ref, UTF8};
    use super::*;

    #[link(name = "CoreFoundation", kind = "framework")]
    unsafe extern "C" {
        fn CFLocaleCreate(allocator: Ref, identifier: Ref) -> Ref;
        fn CFStringCreateWithBytes(
            allocator: Ref,
            bytes: *const u8,
            length: isize,
            encoding: u32,
            external: u8,
        ) -> Ref;
        fn CFDateFormatterCreateDateFormatFromTemplate(
            allocator: Ref,
            template: Ref,
            options: usize,
            locale: Ref,
        ) -> Ref;
    }

    /// An owned Core Foundation object, or null.
    pub struct Owned(Ref);

    impl Drop for Owned {
        fn drop(&mut self) {
            if !self.0.is_null() {
                // SAFETY: a Create or Copy function returned this reference.
                unsafe { CFRelease(self.0) }
            }
        }
    }

    #[cfg(target_os = "ios")]
    pub fn current() -> Owned {
        // SAFETY: the function takes no argument.
        Owned(unsafe { super::cf::CFLocaleCopyCurrent() })
    }

    fn text(s: &str) -> Owned {
        // SAFETY: the bytes are valid for their length during the call, which copies them.
        Owned(unsafe {
            CFStringCreateWithBytes(core::ptr::null(), s.as_ptr(), s.len() as isize, UTF8, 0)
        })
    }

    pub fn locale(tag: &str) -> Owned {
        let tag = text(tag);
        // SAFETY: the identifier lives through the call.
        Owned(unsafe { CFLocaleCreate(core::ptr::null(), tag.0) })
    }

    /// The `j` template asks for the hours that a locale prefers.
    fn whole_day(locale: &Owned) -> Option<bool> {
        if locale.0.is_null() {
            return None;
        }
        let template = text("j");
        // SAFETY: the template and the locale live through the call, and the format through
        // the read.
        let hours = unsafe {
            let format = Owned(CFDateFormatterCreateDateFormatFromTemplate(
                core::ptr::null(),
                template.0,
                0,
                locale.0,
            ));
            string(format.0)
        };
        hours.map(|hours| hours.contains(['H', 'k']))
    }

    /// The format tag of `region` with the hours of `device`, unless they are the region's own.
    pub fn forced(device: Owned, region: &str) -> Option<String> {
        let chosen = whole_day(&device)?;
        let cycle = if chosen { "h23" } else { "h12" };
        (whole_day(&locale(region))? != chosen).then(|| alloc::format!("{region}-u-hc-{cycle}"))
    }
}

#[cfg(any(all(exact_host_appkit, exact_localized), test))]
fn locale_pair(language: &str, format: &str) -> Option<(String, String)> {
    (valid_tag(language) && valid_tag(format))
        .then(|| (language.replace('_', "-"), format.replace('_', "-")))
}

#[cfg(all(exact_host_appkit, exact_localized))]
fn mac_locale() -> Option<(String, String)> {
    use core::ffi::{c_char, CStr};
    unsafe extern "C" {
        fn exact_mac_locale(language: *mut c_char, format: *mut c_char, size: usize) -> bool;
    }
    let mut language = [0u8; 65];
    let mut format = [0u8; 65];
    // SAFETY: the generated function borrows two equal buffers for this call.
    // A failed or overlong sample leaves the Core Foundation settings in place.
    let ok = unsafe {
        exact_mac_locale(
            language.as_mut_ptr().cast(),
            format.as_mut_ptr().cast(),
            language.len(),
        )
    };
    if !ok {
        return None;
    }
    let tag = |bytes| CStr::from_bytes_until_nul(bytes).ok()?.to_str().ok();
    locale_pair(tag(&language)?, tag(&format)?)
}

#[cfg(test)]
#[path = "clock_place_tests.rs"]
mod tests;
