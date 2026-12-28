//! The rule for the address of `writeUrl`, on every host. The web module implements it too, and
//! both answer `vectors/link.json`.
use crate::sanitize::{check_cap, escape_into, sanitize_html};

/// The formatted form of an address: a link that shows `title`. None without a title, or when
/// formatted text can hold no link with this scheme. An address without a scheme, or with a
/// space or a control character, is refused.
pub fn link_html(url: &str, title: Option<&str>) -> Result<Option<String>, &'static str> {
    let absolute = url.split_once(':').is_some_and(|(scheme, rest)| {
        scheme.starts_with(|c: char| c.is_ascii_alphabetic())
            && (scheme.bytes()).all(|b| b.is_ascii_alphanumeric() || b"+-.".contains(&b))
            && !rest.is_empty()
    });
    if !absolute || url.bytes().any(|b| b <= b' ' || b == 0x7f) {
        return Err("INVALID_URL");
    }
    check_cap(url.len()).map_err(|e| e.code())?;
    let Some(title) = title.filter(|title| !title.is_empty()) else {
        return Ok(None);
    };
    let mut html = String::from("<a href=\"");
    escape_into(&mut html, url);
    html.push_str("\">");
    escape_into(&mut html, title);
    html.push_str("</a>");
    let clean = sanitize_html(&html).map_err(|e| e.code())?;
    Ok(clean.starts_with("<a href=").then_some(clean))
}
