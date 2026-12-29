//! The arguments of a host command, read and refused.
use super::*;

pub(super) fn format_words(args: &[Value]) -> Option<Box<[String; 2]>> {
    let (command, argument) = args.split_first()?;
    let words = [command.as_str()?, optional_word(argument, "")?];
    Some(Box::new(words.map(str::to_owned)))
}

pub(super) fn optional_word<'a>(args: &'a [Value], default: &'a str) -> Option<&'a str> {
    match args {
        [] => Some(default),
        [value] => value.as_str(),
        _ => None,
    }
}

pub(super) fn range_mode(args: &[Value]) -> Option<RangeMode> {
    RangeMode::parse(optional_word(args, "none")?)
}

// Web IDL converts an unsigned long before HTML checks range order.
pub(super) fn selection_offset(value: f64) -> u32 {
    if !cfg!(exact_host_appkit) {
        return value as u32;
    }
    value.trunc().rem_euclid(4_294_967_296.0) as u32
}

pub(super) fn replacement(args: &[Value]) -> Option<Box<TextReplacement>> {
    let (text, rest) = args.split_first()?;
    let (range, mode) = match rest {
        [] => (None, "preserve"),
        [Value::Number(start), Value::Number(end), mode @ ..]
            if start.is_finite() && end.is_finite() && *start >= 0.0 && start <= end =>
        {
            let range = [*start, *end].map(selection_offset);
            if range[0] > range[1] {
                return None;
            }
            (Some(range), optional_word(mode, "preserve")?)
        }
        _ => return None,
    };
    let selection = match mode {
        "preserve" => ReplacementSelection::Preserve,
        "select" => ReplacementSelection::Select,
        "start" => ReplacementSelection::Start,
        "end" => ReplacementSelection::End,
        _ => return None,
    };
    Some(Box::new(TextReplacement {
        text: text.as_str()?.to_owned(),
        range,
        selection,
    }))
}

pub(super) fn page_zoom(value: f64) -> u64 {
    // Preserve an invalid dynamic argument for the issuing window to refuse.
    if !value.is_finite() || value <= 0.0 {
        return f64::NAN.to_bits();
    }
    // An accumulated step around Actual Size must not create fractional overflow (LLP 1021).
    [0.5, 0.75, 0.85, 1., 1.15, 1.25, 1.5, 1.75, 2., 2.5, 3.]
        .into_iter()
        .find(|step| (value - step).abs() <= 1e-9)
        .unwrap_or_else(|| value.clamp(0.25, 5.0))
        .to_bits()
}

#[cfg(any(test, exact_mac_text_export))]
pub(super) fn text_export(args: &[Value]) -> Option<Box<(String, String)>> {
    let [id, Value::Option(None), name, text] = args else {
        return None;
    };
    let (id, name, text) = (id.as_str()?, name.as_str()?, text.as_str()?);
    let (stem, ext) = name.rsplit_once('.')?;
    if name.len() > 255
        || stem.trim().is_empty()
        || name.starts_with('.')
        || name
            .chars()
            .any(|c| c.is_control() || r#"<>:"/\|?*"#.contains(c))
        || !["txt", "md", "tsv", "json"]
            .iter()
            .any(|suffix| ext.eq_ignore_ascii_case(suffix))
        || text.len() > 64 * 1024
        || text.contains('\0')
    {
        return None;
    }
    Some(Box::new(([name, id].join("\0"), text.to_owned())))
}

/// A request names an element as `"#id"`.
pub(super) fn picture(entry: &Value) -> Option<String> {
    let id = entry.as_str()?.strip_prefix('#')?;
    (!id.is_empty()).then(|| id.to_owned())
}

pub(super) fn share(args: &[Value], origin: Option<u32>) -> Option<Box<ShareRequest<String>>> {
    let [title, text, url, files, ..] = args else {
        return None;
    };
    let mut pictures = Vec::new();
    #[cfg(any(test, exact_share_files))]
    let mut paths = Vec::new();
    match files {
        Value::Option(None) => {}
        Value::List(entries) if !entries.is_empty() => {
            for entry in entries.iter() {
                #[cfg(any(test, exact_share_files))]
                if let Some(path) = entry.as_str().filter(|s| s.starts_with("app:/")) {
                    if path.contains('\0') || path.len() > 4096 || paths.len() == 20 {
                        return None;
                    }
                    paths.push((pictures.len(), path.to_owned()));
                    continue;
                }
                pictures.push(picture(entry)?);
            }
        }
        _ => return None,
    }
    Some(Box::new(ShareRequest {
        origin,
        title: title.as_str().unwrap_or_default().to_owned(),
        text: text.as_str().unwrap_or_default().to_owned(),
        url: url.as_str().map(str::to_owned),
        pictures,
        #[cfg(any(test, exact_share_files))]
        paths,
        #[cfg(any(not(exact_core_product), exact_share_html))]
        html: args
            .get(4)
            .and_then(Value::as_str)
            .unwrap_or_default()
            .to_owned(),
        #[cfg(any(not(exact_core_product), exact_share_preview))]
        preview: match args.get(5) {
            Some(named) => Some(picture(named)?),
            None => None,
        },
    }))
}
