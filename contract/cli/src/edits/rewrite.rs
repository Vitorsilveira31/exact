//! Readings and rewrites of source text that a fix edits.

use super::*;

pub(super) fn ident_at(text: &str, start: usize, end: usize) -> (usize, usize, &str) {
    let bytes = text.as_bytes();
    let is_id = |b: u8| b.is_ascii_alphanumeric() || b == b'_' || b == b'-';
    let mut s = start.min(bytes.len());
    let mut e = end.max(s).min(bytes.len());
    if s == e || !bytes[s..e].iter().all(|&b| is_id(b)) {
        while s < bytes.len() && !is_id(bytes[s]) {
            s += 1;
        }
        e = s;
        while e < bytes.len() && is_id(bytes[e]) {
            e += 1;
        }
    }
    (s, e, &text[s..e])
}

fn find_matching_paren(text: &str, open: usize) -> Option<usize> {
    let bytes = text.as_bytes();
    if bytes.get(open) != Some(&b'(') {
        return None;
    }
    let mut depth = 0usize;
    let mut in_str = false;
    let mut esc = false;
    let mut i = open;
    while i < bytes.len() {
        let b = bytes[i];
        if in_str {
            if esc {
                esc = false;
            } else if b == b'\\' {
                esc = true;
            } else if b == b'"' {
                in_str = false;
            }
        } else {
            match b {
                b'"' => in_str = true,
                b'(' => depth += 1,
                b')' => {
                    depth = depth.saturating_sub(1);
                    if depth == 0 {
                        return Some(i);
                    }
                }
                _ => {}
            }
        }
        i += 1;
    }
    None
}

fn split_args_top(s: &str) -> Vec<&str> {
    let mut out = Vec::new();
    let mut depth = 0usize;
    let mut in_str = false;
    let mut esc = false;
    let mut start = 0usize;
    for (i, b) in s.bytes().enumerate() {
        if in_str {
            if esc {
                esc = false;
            } else if b == b'\\' {
                esc = true;
            } else if b == b'"' {
                in_str = false;
            }
        } else {
            match b {
                b'"' => in_str = true,
                b'(' | b'[' | b'{' => depth += 1,
                b')' | b']' | b'}' => depth = depth.saturating_sub(1),
                b',' if depth == 0 => {
                    out.push(s[start..i].trim());
                    start = i + 1;
                }
                _ => {}
            }
        }
    }
    let tail = s[start..].trim();
    if !tail.is_empty() {
        out.push(tail);
    }
    out
}

pub(super) fn rewrite_method_form_call(text: &str, start: usize) -> Option<(usize, String)> {
    let (_, name_end, name) = ident_at(text, start, start);
    let mut call = text[name_end..].trim_start();
    while let Some(comment) = call.strip_prefix("//") {
        call = comment.split_once('\n')?.1.trim_start();
    }
    let open = text.len() - call.len();
    let trivia = &text[name_end..open];
    let close = find_matching_paren(text, open)?;
    let args = split_args_top(&text[open + 1..close]);
    let recv = *args.first()?;
    let needs_parens = recv.contains(' ') && !(recv.starts_with('(') && recv.ends_with(')'));
    let recv_fmt = if !trivia.trim().is_empty() {
        format!("({trivia}{recv})")
    } else if needs_parens {
        format!("({recv})")
    } else {
        recv.to_string()
    };
    let rep = if name == "length" && args.len() == 1 {
        format!("{recv_fmt}.length")
    } else if contract_syntax::idioms::is_method(name) {
        let rest = args[1..].join(", ");
        format!("{recv_fmt}.{name}({rest})")
    } else {
        return None;
    };
    Some((close + 1, rep))
}

pub(super) fn rewrite_brace_call_parens(
    text: &str,
    start: usize,
) -> Option<(usize, usize, String)> {
    let line_end = text[start..].find('\n').map_or(text.len(), |r| start + r);
    // Find tag identifier start on the line (backing up to the tag name before `start`).
    let line_start = text[..start].rfind('\n').map_or(0, |i| i + 1);
    let mut tag_start = line_start;
    while tag_start < line_end && text.as_bytes()[tag_start].is_ascii_whitespace() {
        tag_start += 1;
    }
    let (_, tag_end, _) = ident_at(text, tag_start, tag_start);
    if tag_end >= line_end {
        return None;
    }
    let mut args_end = line_end;
    // Strip trailing `{` or `// comment`.
    let tail = &text[tag_end..line_end];
    let mut in_str = false;
    let mut esc = false;
    let tb = tail.as_bytes();
    let mut suffix = String::new();
    for i in 0..tb.len() {
        let b = tb[i];
        if in_str {
            if esc {
                esc = false;
            } else if b == b'\\' {
                esc = true;
            } else if b == b'"' {
                in_str = false;
            }
        } else if b == b'"' {
            in_str = true;
        } else if b == b'{' || (b == b'/' && tb.get(i + 1) == Some(&b'/')) {
            args_end = tag_end + i;
            suffix = format!(" {}", tail[i..].trim_end());
            break;
        }
    }
    let raw_args = text[tag_end..args_end].trim();
    if raw_args.is_empty() {
        return None;
    }
    // Insert commas between space-separated top-level arguments (`text "hi" testId="x"` -> `text("hi", testId="x")`).
    let comma_args = split_space_attrs(raw_args).join(", ");
    Some((tag_end, line_end, format!("({comma_args}){suffix}")))
}

fn split_space_attrs(s: &str) -> Vec<&str> {
    let mut out = Vec::new();
    let mut depth = 0usize;
    let mut in_str = false;
    let mut in_tpl = false;
    let mut esc = false;
    let mut start = None;
    for (i, b) in s.bytes().enumerate() {
        if in_str || in_tpl {
            if esc {
                esc = false;
            } else if b == b'\\' {
                esc = true;
            } else if (in_str && b == b'"') || (in_tpl && b == b'`') {
                in_str = false;
                in_tpl = false;
            }
            continue;
        }
        match b {
            b'"' => {
                in_str = true;
                start.get_or_insert(i);
            }
            b'`' => {
                in_tpl = true;
                start.get_or_insert(i);
            }
            b'(' | b'[' | b'{' => {
                depth += 1;
                start.get_or_insert(i);
            }
            b')' | b']' | b'}' => {
                depth = depth.saturating_sub(1);
            }
            b' ' | b'\t' if depth == 0 => {
                if let Some(st) = start.take() {
                    out.push(&s[st..i]);
                }
            }
            _ => {
                start.get_or_insert(i);
            }
        }
    }
    if let Some(st) = start {
        out.push(&s[st..]);
    }
    out
}

pub(super) fn rewrite_exact_idiom(
    text: &str,
    start: usize,
    end: usize,
) -> Option<(usize, usize, String, String)> {
    // Only rename the diagnosed call. A name elsewhere on the line may
    // belong to an argument or a string. An optional call needs a match.
    let receiver = text[..start].strip_suffix('.')?;
    if receiver.ends_with('?') || !text[end..].starts_with('(') {
        return None;
    }
    let name = &text[start..end];
    if matches!(name, "floor" | "ceil" | "round") {
        let prefix = receiver.strip_suffix("Math")?;
        if prefix.ends_with(|c: char| c.is_ascii_alphanumeric() || matches!(c, '_' | '-'))
            || prefix.trim_end().ends_with('.')
        {
            return None;
        }
        return Some((
            prefix.len(),
            end,
            name.into(),
            format!("Replace `Math.{name}` with `{name}`"),
        ));
    }
    let new = contract_syntax::idioms::method_replacement(name)?;
    Some((
        start,
        end,
        new.into(),
        format!("Replace `.{name}` with `.{new}`"),
    ))
}

pub(super) fn needs_argument_comma(prefix: &str) -> bool {
    use contract_syntax::lex_raw::scan_raw;

    // A line comment can hide the delimiter only across a line break.
    let prev = prefix.trim_end_matches([' ', '\t']);
    if !prev.ends_with(['\n', '\r']) {
        return prev.ends_with([',', '(']);
    }
    scan_raw(prefix)
        .into_iter()
        .rfind(|t| !t.is_trivia())
        .is_some_and(|t| matches!(t.text(prefix), "," | "("))
}

pub(super) fn insert_virtualized_attr(
    text: &str,
    start: usize,
    end: usize,
) -> Option<(usize, String)> {
    let line_end = text[start..].find('\n').map_or(text.len(), |r| start + r);
    let slice = &text[start..line_end];
    if let Some(open) = slice.find('(') {
        let abs_open = start + open;
        if let Some(close) = find_matching_paren(text, abs_open) {
            let inside = text[abs_open + 1..close].trim();
            let sep = if inside.is_empty() { "" } else { ", " };
            return Some((close, format!("{sep}virtualized=true")));
        }
    }
    let (_, tag_end, _) = ident_at(text, start, end);
    Some((tag_end, "(virtualized=true)".to_string()))
}

pub(super) fn parse_refinement_bounds(msg: &str) -> Option<(String, String)> {
    let rest = msg.split("satisfies `").nth(1)?;
    let range = rest.split('`').next()?;
    let (lo, hi) = range.split_once("..")?;
    Some((lo.to_string(), hi.to_string()))
}

pub(super) fn extract_backticked_after(msg: &str, prefix: &str) -> Option<String> {
    let rest = msg.split(prefix).nth(1)?;
    let tok = rest.split('`').next()?;
    (!tok.is_empty()).then(|| tok.to_string())
}

/// Extract all backticked missing arm names after `"): "` from `type-match-nonexhaustive`
/// messages (`missing outcome arm(s): \`Failed\`, \`Pending\``, `missing variant(s): \`Done\``,
/// `missing value(s): \`"b"\``).
pub(super) fn extract_missing_match_arms(msg: &str) -> Vec<String> {
    let Some(rest) = msg.split("): ").nth(1) else {
        return Vec::new();
    };
    let mut arms = Vec::new();
    let mut parts = rest.split('`');
    let _ = parts.next();
    while let Some(arm) = parts.next() {
        if !arm.is_empty() {
            arms.push(arm.to_string());
        }
        let _ = parts.next();
    }
    arms
}

pub(super) fn find_app_uses_close_bracket(text: &str) -> Option<usize> {
    let uses_pos = text.find("uses [")?;
    let open = uses_pos + 5;
    let rel_close = text[open..].find(']')?;
    Some(open + rel_close)
}

/// Locate the insertion byte offset for a missing `match` arm, supporting both braced
/// inline `match x { ... }` expressions and Slate indented `match x:` blocks (`LLP 1248`).
pub(super) fn find_match_insert_point(text: &str, start: usize) -> Option<(usize, bool)> {
    let line_end = text[start..].find('\n').map_or(text.len(), |r| start + r);
    let head = &text[start..line_end];
    if let Some(rel) = head.find('{') {
        let open = start + rel;
        let mut depth = 0usize;
        for (off, b) in text[open..].bytes().enumerate() {
            match b {
                b'{' => depth += 1,
                b'}' => {
                    depth = depth.saturating_sub(1);
                    if depth == 0 {
                        return Some((open + off, true));
                    }
                }
                _ => {}
            }
        }
        return None;
    }
    let line_start = text[..start].rfind('\n').map_or(0, |i| i + 1);
    let base_indent = text[line_start..start]
        .chars()
        .take_while(|c| *c == ' ')
        .count();
    let mut pos = (line_end + 1).min(text.len());
    let mut last_end = pos;
    while pos < text.len() {
        let next_nl = text[pos..].find('\n').map_or(text.len(), |r| pos + r);
        let line = &text[pos..next_nl];
        let trimmed = line.trim();
        if !trimmed.is_empty() {
            let ind = line.chars().take_while(|c| *c == ' ').count();
            if ind <= base_indent {
                break;
            }
            last_end = if next_nl < text.len() {
                next_nl + 1
            } else {
                next_nl
            };
        }
        if next_nl >= text.len() {
            break;
        }
        pos = next_nl + 1;
    }
    Some((last_end, false))
}

/// When a symbol is unresolved (`type-unknown-component`, `type-unknown-type`, etc.)
/// and uniquely declared in a sibling `*.contract` file in the same directory, harvest a
/// `MachineApplicable` `use <Name> from "./<sibling.contract>"` edit.
pub(super) fn sibling_use_fix(
    mut policy: Option<&mut crate::workspace_policy::ActivePolicy>,
    error: &CompileError,
    file_path: &Path,
    file_display: &str,
    text: &str,
    cache: &FileFixCache,
) -> Option<DiagnosticFix> {
    let want_kind = match error.id.as_str() {
        "type-unknown-component" => "component",
        "type-unknown-type" | "type-unknown-shape" => "type",
        "type-unknown-style" | "lower-unknown-style" => "style",
        // A style's row takes a parameter, which no `use` line brings.
        "type-unknown-name" if error.message.contains("` in `style ") => return None,
        "type-unknown-fn" | "type-unknown-call" | "type-unknown-ident" | "type-unknown-name" => {
            "any"
        }
        _ => return None,
    };
    let sym = extract_backticked_after(&error.message, "unknown component `")
        .or_else(|| extract_backticked_after(&error.message, "unknown type `"))
        .or_else(|| extract_backticked_after(&error.message, "unknown shape `"))
        .or_else(|| extract_backticked_after(&error.message, "unknown style `"))
        .or_else(|| extract_backticked_after(&error.message, "unknown function `"))
        .or_else(|| extract_backticked_after(&error.message, "unknown name `"))
        .or_else(|| extract_backticked_after(&error.message, "`"))?;
    let dir = file_path.parent()?;
    if let Some(pr) = policy.as_ref().map(|p| p.root.as_path()) {
        let Ok(canon_dir) = dir.canonicalize() else {
            return None;
        };
        if !canon_dir.starts_with(pr) {
            return None;
        }
    }
    let self_name = file_path.file_name()?.to_string_lossy().to_string();
    let mut matches: Vec<String> = Vec::new();
    for entry in std::fs::read_dir(dir).ok()?.flatten() {
        let p = entry.path();
        if !p.is_file() {
            continue;
        }
        let Some(fname) = p.file_name().and_then(|n| n.to_str()) else {
            continue;
        };
        if fname == self_name || !fname.ends_with(".contract") || fname.ends_with(".test.contract")
        {
            continue;
        }
        let Some(sib_text) =
            crate::workspace_policy::read_for_diagnostics(policy.as_deref_mut(), &p)
        else {
            continue;
        };
        let Ok(sib_file) = contract_syntax::parse(&sib_text) else {
            continue;
        };
        // Avoid introducing a direct `use` cycle.
        if sib_file.uses.iter().any(|u| u.path.ends_with(&self_name)) {
            continue;
        }
        let declares = match want_kind {
            "component" => sib_file.components.iter().any(|c| c.name == sym),
            "type" => {
                sib_file.shapes.iter().any(|s| s.name == sym)
                    || sib_file.enums.iter().any(|e| e.name == sym)
                    || sib_file
                        .vnext()
                        .is_some_and(|vn| vn.enum_vocabs.contains_key(&sym))
            }
            "style" => sib_file.styles.iter().any(|s| s.name == sym),
            _ => {
                sib_file.fns.iter().any(|f| f.name == sym)
                    || sib_file.components.iter().any(|c| c.name == sym)
                    || sib_file.shapes.iter().any(|s| s.name == sym)
                    || sib_file.enums.iter().any(|e| e.name == sym)
                    || sib_file.styles.iter().any(|s| s.name == sym)
                    || sib_file.sources.iter().any(|s| s.name == sym)
            }
        };
        if declares {
            matches.push(fname.to_string());
        }
    }
    if matches.len() != 1 {
        return None;
    }
    let spec = format!("./{}", matches[0]);
    let parsed_self = contract_syntax::parse(text).ok();
    // A name in a `by platform` line must be in each platform's file, so the fix adds none there.
    let use_line = match parsed_self
        .as_ref()
        .and_then(|f| f.uses.iter().find(|u| u.path == spec && !u.by_platform))
    {
        Some(existing) => {
            let mut all: Vec<String> = existing
                .names
                .iter()
                .map(|n| match &n.alias {
                    Some(alias) => format!("{} as {alias}", n.name),
                    None => n.name.clone(),
                })
                .collect();
            if !all.iter().any(|n| n == &sym) {
                all.push(sym);
            }
            crate::sources::UseLine {
                line: Some(existing.span.line),
                text: format!("use {} from \"{spec}\"", all.join(", ")),
            }
        }
        None => crate::sources::UseLine {
            line: None,
            text: format!("use {sym} from \"{spec}\""),
        },
    };
    use_fix_to_diagnostic_fix(file_display, text, &[use_line], cache)
}
