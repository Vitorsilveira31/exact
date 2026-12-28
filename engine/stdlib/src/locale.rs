//! Language tags, by the grammar of ECMA-402's `Intl.getCanonicalLocales`.
use alloc::{string::String, vec::Vec};

/// `tag` in the order and case of RFC 5646 section 4.5, or `None` when it is no language tag.
/// It is what `Intl.getCanonicalLocales` answers, except that an outdated code keeps its
/// spelling: replacing one needs the alias table of CLDR.
pub fn canonical(tag: &str) -> Option<String> {
    let lower = tag.to_ascii_lowercase();
    let parts: Vec<&str> = lower.split('-').collect();
    let subtag =
        |p: &&str| (1..=8).contains(&p.len()) && p.bytes().all(|b| b.is_ascii_alphanumeric());
    if !parts.iter().all(subtag) {
        return None;
    }
    // What follows `x` is the writer's own. It stays last and as it is.
    let own = parts.iter().position(|p| *p == "x").unwrap_or(parts.len());
    let (parts, private) = parts.split_at(own);
    if private.len() == 1 {
        return None;
    }
    let end = parts.iter().position(|p| p.len() == 1);
    let (name, rest) = parts.split_at(end.unwrap_or(parts.len()));
    let (name, script, region) = language(name)?;
    let mut extensions = runs(rest, |p| p.len() == 1);
    extensions.sort_by_key(|run| run[0]);
    if extensions.windows(2).any(|pair| pair[0][0] == pair[1][0]) {
        return None;
    }

    let mut out = String::with_capacity(tag.len());
    for (i, part) in name.into_iter().enumerate() {
        if i > 0 {
            out.push('-');
        }
        if Some(i) == region {
            out.push_str(&part.to_ascii_uppercase());
        } else if Some(i) == script {
            out.push_str(&part[..1].to_ascii_uppercase());
            out.push_str(&part[1..]);
        } else {
            out.push_str(part);
        }
    }
    for run in extensions {
        let (&kind, body) = run.split_first()?;
        if body.is_empty() {
            return None;
        }
        let body = match kind {
            "u" => unicode(body)?,
            "t" => transformed(body)?,
            _ => body.to_vec(),
        };
        append(&mut out, &[kind]);
        append(&mut out, &body);
    }
    append(&mut out, private);
    Some(out)
}

fn append(out: &mut String, parts: &[&str]) {
    for part in parts {
        out.push('-');
        out.push_str(part);
    }
}

/// `parts` cut before each one that `starts`. What precedes the first is left out.
fn runs<'a>(parts: &[&'a str], starts: impl Fn(&str) -> bool) -> Vec<Vec<&'a str>> {
    let mut out: Vec<Vec<&str>> = Vec::new();
    for &part in parts {
        if starts(part) {
            out.push(Vec::new());
        }
        if let Some(run) = out.last_mut() {
            run.push(part);
        }
    }
    out
}

fn letters(part: &str) -> bool {
    part.bytes().all(|b| b.is_ascii_alphabetic())
}

/// Language, script, region and sorted variants, and where the script and the region stand.
type Language<'a> = (Vec<&'a str>, Option<usize>, Option<usize>);

fn language<'a>(parts: &[&'a str]) -> Option<Language<'a>> {
    let first = parts.first()?;
    if !letters(first) || matches!(first.len(), 1 | 4) {
        return None;
    }
    let mut at = 1;
    let mut take = |fits: fn(&str) -> bool| {
        let found = parts.get(at).is_some_and(|part| fits(part)).then_some(at);
        at += usize::from(found.is_some());
        found
    };
    let script = take(|p| p.len() == 4 && letters(p));
    let region = take(|p| match p.len() {
        2 => letters(p),
        3 => p.bytes().all(|b| b.is_ascii_digit()),
        _ => false,
    });
    let variant = |p: &&str| p.len() > 4 || p.len() == 4 && p.as_bytes()[0].is_ascii_digit();
    let mut out = parts.to_vec();
    let variants = &mut out[at..];
    variants.sort_unstable();
    let repeated = variants.windows(2).any(|pair| pair[0] == pair[1]);
    if repeated || !variants.iter().all(variant) {
        return None;
    }
    Some((out, script, region))
}

/// The body of `u`: attributes, then keywords by key. A second keyword of the same key says
/// nothing, and the value `true` is left out.
fn unicode<'a>(body: &[&'a str]) -> Option<Vec<&'a str>> {
    let end = body.iter().position(|p| p.len() == 2);
    let (attributes, keywords) = body.split_at(end.unwrap_or(body.len()));
    let mut out = attributes.to_vec();
    out.sort_unstable();
    out.dedup();
    let mut keywords = runs(keywords, |p| p.len() == 2);
    keywords.sort_by_key(|run| run[0]);
    keywords.dedup_by_key(|run| run[0]);
    for run in &keywords {
        if !run[0].as_bytes()[1].is_ascii_alphabetic() {
            return None;
        }
        out.extend(if run[1..] == ["true"] { &run[..1] } else { run });
    }
    Some(out)
}

/// The body of `t`: a language, then fields by key, each with a value.
fn transformed<'a>(body: &[&'a str]) -> Option<Vec<&'a str>> {
    let key = |p: &str| {
        let bytes = p.as_bytes();
        bytes.len() == 2 && bytes[0].is_ascii_alphabetic() && bytes[1].is_ascii_digit()
    };
    let end = body.iter().position(|p| key(p)).unwrap_or(body.len());
    let mut out = match &body[..end] {
        [] => Vec::new(),
        parts => language(parts)?.0,
    };
    let mut fields = runs(&body[end..], key);
    fields.sort_by_key(|run| run[0]);
    for run in &fields {
        if run.len() == 1 || run[1..].iter().any(|value| value.len() < 3) {
            return None;
        }
        out.extend(run);
    }
    Some(out)
}
