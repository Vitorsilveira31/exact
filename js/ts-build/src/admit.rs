use crate::{node_module_pkg, AdmitCounts, BuildError};
use exact_js_admit::{Bundle, GrantedCapabilities, ModuleOrigin};
use exact_js_prelude::check_forbidden_globals;

use oxc_allocator::Allocator;
use oxc_ast::ast::{ExportNamedDeclaration, Expression, Statement};
use oxc_parser::Parser;
use oxc_span::SourceType;
use serde::de::{Deserializer, SeqAccess, Visitor};
use serde::Deserialize;
use std::borrow::Cow;
use std::collections::{BTreeMap, HashMap};
use std::fmt;
use std::ops::Range;

fn malformed_map() -> BuildError {
    crate::bundle_error("invalid source map for the immediate bundler inputs")
}

const B64_LUT: [i8; 128] = {
    let mut table = [-1i8; 128];
    let mut i = 0u8;
    while i < 26 {
        table[(b'A' + i) as usize] = i as i8;
        table[(b'a' + i) as usize] = (i + 26) as i8;
        i += 1;
    }
    let mut d = 0u8;
    while d < 10 {
        table[(b'0' + d) as usize] = (d + 52) as i8;
        d += 1;
    }
    table[b'+' as usize] = 62;
    table[b'/' as usize] = 63;
    table
};

fn decode_segment(segment: &str, offsets: &mut [i64; 5]) -> Option<usize> {
    let (mut value, mut shift, mut field) = (0i64, 0, 0);
    for byte in segment.bytes() {
        if byte >= 128 {
            return None;
        }
        let digit = B64_LUT[byte as usize];
        if digit < 0 {
            return None;
        }
        let digit = i64::from(digit);
        if shift > 30 {
            return None;
        }
        value |= (digit & 31) << shift;
        shift += 5;
        if digit & 32 == 0 {
            let n = value >> 1;
            let delta = if value & 1 == 0 { n } else { -n };
            let offset = offsets.get_mut(field)?;
            *offset = offset.checked_add(delta)?;
            if !(0..i64::from(u32::MAX)).contains(offset) || (field == 0 && delta < 0) {
                return None;
            }
            field += 1;
            value = 0;
            shift = 0;
        }
    }
    (shift == 0 && matches!(field, 1 | 4 | 5)).then_some(field)
}

struct StrIgnored;

impl<'de> Deserialize<'de> for StrIgnored {
    fn deserialize<D: Deserializer<'de>>(deserializer: D) -> Result<Self, D::Error> {
        struct StrVisitor;
        impl<'de> Visitor<'de> for StrVisitor {
            type Value = StrIgnored;
            fn expecting(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
                f.write_str("a string")
            }
            fn visit_str<E: serde::de::Error>(self, _: &str) -> Result<Self::Value, E> {
                Ok(StrIgnored)
            }
        }
        deserializer.deserialize_str(StrVisitor)
    }
}

fn deserialize_string_seq_len<'de, D: Deserializer<'de>>(
    deserializer: D,
) -> Result<usize, D::Error> {
    struct LenVisitor;
    impl<'de> Visitor<'de> for LenVisitor {
        type Value = usize;
        fn expecting(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
            f.write_str("a sequence of strings")
        }
        fn visit_seq<A: SeqAccess<'de>>(self, mut seq: A) -> Result<Self::Value, A::Error> {
            let mut count = 0usize;
            while seq.next_element::<StrIgnored>()?.is_some() {
                count += 1;
            }
            Ok(count)
        }
    }
    deserializer.deserialize_seq(LenVisitor)
}

#[derive(Deserialize)]
#[serde(transparent)]
struct SourcePath<'a>(#[serde(borrow)] Cow<'a, str>);

#[derive(Deserialize)]
struct SourceMap<'a> {
    version: u8,
    #[serde(borrow)]
    sources: Vec<SourcePath<'a>>,
    #[serde(
        default,
        rename = "names",
        deserialize_with = "deserialize_string_seq_len"
    )]
    names_len: usize,
    #[serde(borrow)]
    mappings: Cow<'a, str>,
}

struct DecodedOrigins<'a> {
    origins: Vec<ModuleOrigin>,
    sources: Vec<SourcePath<'a>>,
    /// Per-line `(source_idx, line, col)` populated lazily into `Location` only on error.
    locs: Vec<Option<(u32, u32, u32)>>,
}

impl DecodedOrigins<'_> {
    fn location(&self, line_idx: usize) -> Option<crate::Location> {
        let (src_idx, line, col) = (*self.locs.get(line_idx)?)?;
        let file = self.sources.get(src_idx as usize)?;
        Some(crate::Location {
            file: std::path::PathBuf::from(file.0.as_ref()),
            line,
            col,
        })
    }
}

fn decode_line_origins_compact<'a>(
    map: &'a str,
    lines: &[&str],
    inputs: &[&str],
) -> Result<DecodedOrigins<'a>, BuildError> {
    use ModuleOrigin::{AppAuthored, NodeModules};
    let map: SourceMap<'a> = serde_json::from_str(map).map_err(|_| malformed_map())?;
    if map.version != 3 {
        return Err(malformed_map());
    }
    let mut input_map = HashMap::with_capacity(inputs.len());
    for &path in inputs {
        let origin = if node_module_pkg(path).is_some() {
            NodeModules
        } else {
            AppAuthored
        };
        input_map.insert(path, origin);
    }
    let mut origins = Vec::with_capacity(map.sources.len());
    for path in &map.sources {
        origins.push(*input_map.get(path.0.as_ref()).ok_or_else(malformed_map)?);
    }
    let mut hints = vec![None; lines.len()];
    let mut locs: Vec<Option<(u32, u32, u32)>> = vec![None; lines.len()];
    let mut offsets = [0; 5];
    for (line, segments) in map.mappings.split(';').enumerate() {
        if segments.is_empty() {
            continue;
        }
        let hint = hints.get_mut(line).ok_or_else(malformed_map)?;
        offsets[0] = 0;
        for segment in segments.split(',') {
            let fields = decode_segment(segment, &mut offsets).ok_or_else(malformed_map)?;
            let origin = if fields == 1 {
                AppAuthored
            } else {
                *origins.get(offsets[1] as usize).ok_or_else(malformed_map)?
            };
            if fields == 5 && (offsets[4] as usize) >= map.names_len {
                return Err(malformed_map());
            }
            if *hint != Some(AppAuthored) {
                *hint = Some(origin);
            }
            if fields >= 4 && locs[line].is_none() {
                locs[line] = Some((
                    offsets[1] as u32,
                    (offsets[2] as u32) + 1,
                    (offsets[3] as u32) + 1,
                ));
            }
        }
    }
    let mut resolved = Vec::with_capacity(lines.len());
    let mut prev = AppAuthored;
    let mut idx = 0;
    while idx < lines.len() {
        if let Some(origin) = hints[idx] {
            prev = origin;
            resolved.push(prev);
            idx += 1;
        } else if !lines[idx].trim().is_empty() || prev != NodeModules {
            prev = AppAuthored;
            resolved.push(AppAuthored);
            idx += 1;
        } else {
            let mut j = idx + 1;
            while j < lines.len() && hints[j].is_none() && lines[j].trim().is_empty() {
                j += 1;
            }
            let next_origin = if j < lines.len() {
                hints[j].unwrap_or(AppAuthored)
            } else {
                AppAuthored
            };
            prev = next_origin;
            resolved.resize(j, next_origin);
            idx = j;
        }
    }
    Ok(DecodedOrigins {
        origins: resolved,
        sources: map.sources,
        locs,
    })
}

#[cfg(test)]
fn decode_line_origins(
    map: &str,
    lines: &[&str],
    inputs: &[&str],
) -> Result<(Vec<ModuleOrigin>, Vec<Option<crate::Location>>), BuildError> {
    let decoded = decode_line_origins_compact(map, lines, inputs)?;
    let locs = (0..decoded.locs.len())
        .map(|i| decoded.location(i))
        .collect();
    Ok((decoded.origins, locs))
}

pub fn admit_bundle_with_origins(
    raw: &str,
    map: &str,
    inputs: &[&str],
    grants: GrantedCapabilities,
) -> Result<(String, bool, AdmitCounts), BuildError> {
    let (text, intl, counts) = admit(raw, map, inputs, grants, &Default::default(), false)?;
    Ok((text, intl.used, counts))
}

// The bundler emits its helpers before the first mapped line. Only name a
// helper when its declaration encloses the refusal in that unmapped prefix.
fn generated_helper(prefix: &str, byte: usize) -> Option<String> {
    if byte >= prefix.len() {
        return None;
    }
    let arena = Allocator::default();
    let parsed = Parser::new(&arena, prefix, SourceType::mjs()).parse();
    if !parsed.diagnostics.is_empty() {
        return None;
    }
    for stmt in &parsed.program.body {
        let Statement::VariableDeclaration(vars) = stmt else {
            continue;
        };
        for decl in &vars.declarations {
            if (decl.span.start as usize..decl.span.end as usize).contains(&byte)
                && decl.init.as_ref().is_some_and(Expression::is_function)
            {
                let name = &decl.id.get_binding_identifier()?.name;
                return Some(format!("generated helper `{name}`"));
            }
        }
    }
    None
}

struct Analysis {
    runtime_keys: BTreeMap<String, usize>,
    used: bool,
    native_error: Option<BuildError>,
    secret_sites: BTreeMap<String, crate::Location>,
}

/// Where each literal secret name is first passed, in the app's own source. The
/// reserved names are checked later, after the source map is gone. Bundling can join
/// statements onto one line, so each call takes the mapping at its own column.
fn secret_sites(
    bundle_mjs: &str,
    sourcemap_json: &str,
    decoded: &DecodedOrigins<'_>,
    mounts: &crate::snapshot::SourceMounts,
) -> BTreeMap<String, crate::Location> {
    use exact_js_admit::secrets::Links;
    let mut sites = BTreeMap::new();
    if !bundle_mjs.contains(exact_js_admit::secrets::IMPORT) {
        return sites;
    }
    let arena = Allocator::default();
    let parsed = Parser::new(&arena, bundle_mjs, SourceType::mjs()).parse();
    let program = arena.alloc(parsed.program);
    let mut wanted = BTreeMap::<usize, Vec<(i64, String)>>::new();
    // The bundler has joined the local modules into this one file.
    let links = Links {
        files: &BTreeMap::new(),
        modules: &[exact_js_admit::secrets::functions()],
    };
    for (name, span) in exact_js_admit::secrets::calls(program, &links) {
        let before = &bundle_mjs[..span.start as usize];
        let line = before.matches('\n').count();
        let start = before.rfind('\n').map_or(0, |i| i + 1);
        let column = bundle_mjs[start..span.start as usize]
            .encode_utf16()
            .count() as i64;
        wanted.entry(line).or_default().push((column, name));
    }
    let mut found = segment_locations(sourcemap_json, &wanted, decoded).unwrap_or_default();
    for (line, calls) in wanted {
        for (_, name) in calls {
            let location = found.remove(&name).or_else(|| decoded.location(line));
            if let Some(mut location) = location {
                name_mounted(mounts, &mut location);
                sites.entry(name).or_insert(location);
            }
        }
    }
    sites
}

/// Give a place in a folder of `typescript.sources` its own file, with the column in bytes.
fn name_mounted(mounts: &crate::snapshot::SourceMounts, at: &mut crate::Location) {
    if let Some((path, _)) = mounts.resolve(&at.file) {
        at.file = path;
        crate::check::column_in_bytes(at);
    }
}

/// The source position of the last mapping at or before each wanted column.
fn segment_locations(
    sourcemap_json: &str,
    wanted: &BTreeMap<usize, Vec<(i64, String)>>,
    decoded: &DecodedOrigins<'_>,
) -> Option<BTreeMap<String, crate::Location>> {
    let map: SourceMap<'_> = serde_json::from_str(sourcemap_json).ok()?;
    let mut found = BTreeMap::new();
    let mut offsets = [0; 5];
    for (line, segments) in map.mappings.split(';').enumerate() {
        offsets[0] = 0;
        let calls = wanted.get(&line);
        let mut best = vec![None; calls.map_or(0, Vec::len)];
        for segment in segments.split(',').filter(|s| !s.is_empty()) {
            let fields = decode_segment(segment, &mut offsets)?;
            let Some(calls) = calls.filter(|_| fields >= 4) else {
                continue;
            };
            for (slot, (column, _)) in best.iter_mut().zip(calls) {
                if offsets[0] <= *column {
                    *slot = Some((offsets[1], offsets[2], offsets[3]));
                }
            }
        }
        for (slot, (_, name)) in best.into_iter().zip(calls.into_iter().flatten()) {
            let Some((source, line, col)) = slot else {
                continue;
            };
            let file = decoded.sources.get(source as usize)?;
            found.entry(name.clone()).or_insert(crate::Location {
                file: std::path::PathBuf::from(file.0.as_ref()),
                line: line as u32 + 1,
                col: col as u32 + 1,
            });
        }
    }
    Some(found)
}

fn admit(
    bundle_mjs: &str,
    sourcemap_json: &str,
    immediate_inputs: &[&str],
    grants: GrantedCapabilities,
    mounts: &crate::snapshot::SourceMounts,
    confined: bool,
) -> Result<(String, Analysis, AdmitCounts), BuildError> {
    let lines: Vec<&str> = bundle_mjs.split_inclusive('\n').collect();
    let decoded = decode_line_origins_compact(sourcemap_json, &lines, immediate_inputs)?;
    let origins = &decoded.origins;
    let mut counts = AdmitCounts {
        sourcemap_lines: lines.len(),
        ..Default::default()
    };
    let mut out = String::with_capacity(bundle_mjs.len());
    let mut runtime_keys = BTreeMap::new();
    let bundle = if confined && origins.contains(&ModuleOrigin::NodeModules) {
        Bundle::confined_stateless(bundle_mjs)
            .map_err(|why| BuildError::new("contract-ts-admission", why))?
    } else {
        Bundle::new(bundle_mjs)
    };
    let (mut i, mut byte_off) = (0, 0);
    let raw_fail = |origin,
                    f: &exact_js_admit::Finding,
                    base: usize,
                    exact: Option<crate::Location>| {
        let l = base + f.line.max(1);
        let mut loc = decoded.location(l.saturating_sub(1));
        if loc.is_some() {
            loc = exact.or(loc);
        }
        let helper = if base == 0 && loc.is_none() {
            let end = lines
                .iter()
                .zip(&decoded.locs)
                .take_while(|(_, loc)| loc.is_none())
                .map(|(line, _)| line.len())
                .sum::<usize>();
            generated_helper(&bundle_mjs[..end], f.byte_start)
        } else {
            None
        };
        if helper.is_some() {
            if let Some(call) = bundle.unproved_input(f.byte_end) {
                let line = bundle_mjs[..call].bytes().filter(|&b| b == b'\n').count();
                loc = decoded.location(line);
            }
        }
        if let Some(src) = &mut loc {
            name_mounted(mounts, src);
        }
        let where_str = match &loc {
            Some(src) if helper.is_some() => format!(
                "bundle line {l}, called from {}:{}:{}",
                src.file.display(),
                src.line,
                src.col
            ),
            Some(src) => format!(
                "{}:{}:{} (bundle line {l})",
                src.file.display(),
                src.line,
                src.col
            ),
            None => format!("bundle line {l}"),
        };
        let hint = if f.symbol == "[<dynamic>]" && helper.is_none() {
            ". If the key is a number, write `list[+i]`, for a read or a write and also on a typed array. For a text key, use a finite `switch` or `Map.get(k)`."
        } else {
            ""
        };
        let tag = match origin {
            ModuleOrigin::NodeModules => loc
                .as_ref()
                .and_then(|src| node_module_pkg(src.file.to_str()?))
                .map_or_else(|| "node_modules".into(), |pkg| format!("package `{pkg}`")),
            ModuleOrigin::AppAuthored => helper.unwrap_or_else(|| "app".into()),
        };
        let msg = format!(
            "JS admission refused `{}` in {tag} at {where_str}: {}{hint}",
            f.symbol, f.reason
        );
        let mut err = BuildError::new("contract-ts-admission", msg);
        err.location = loc;
        (format!("{tag} {} {}", f.symbol, f.reason), err)
    };
    let mut refused = vec![];
    while i < lines.len() {
        let (origin, start_line, start_byte) = (origins[i], i, byte_off);
        while i < lines.len() && origins[i] == origin {
            byte_off += lines[i].len();
            i += 1;
        }
        counts.admit_segments += 1;
        counts.admit_bytes += byte_off - start_byte;
        let segment = bundle.admit_segment(start_byte..byte_off, origin, grants);
        let (admitted, report) = match segment {
            Ok(admitted) => admitted,
            Err(report) => {
                let findings = report.findings.into_iter();
                refused.extend(findings.map(|f| (origin, f, start_line, start_byte)));
                continue;
            }
        };
        for line in report.runtime_keys {
            let (source, _, _) = decoded.locs[start_line + line - 1].ok_or_else(malformed_map)?;
            let package =
                node_module_pkg(&decoded.sources[source as usize].0).ok_or_else(malformed_map)?;
            *runtime_keys
                .entry(format!("node_modules/{package}"))
                .or_default() += 1;
        }
        out.push_str(&admitted);
    }
    let (used, required) = bundle.intl();
    let native = required.map(|f| raw_fail(origins[f.line - 1], f, 0, None));
    if !refused.is_empty() {
        // Bundling can join statements onto one line, so each takes the mapping at its column.
        let mut wanted = BTreeMap::<usize, Vec<(i64, String)>>::new();
        for (_, f, line, byte) in &refused {
            let at = byte + f.byte_start;
            let start = bundle_mjs[..at].rfind('\n').map_or(0, |i| i + 1);
            let column = bundle_mjs[start..at].encode_utf16().count() as i64;
            let line = line + f.line.max(1) - 1;
            wanted
                .entry(line)
                .or_default()
                .push((column, at.to_string()));
        }
        let mut exact = segment_locations(sourcemap_json, &wanted, &decoded).unwrap_or_default();
        // One refusal for each global or package, with every place that needs it.
        let mut refusals = Vec::<(String, BuildError, Vec<String>)>::new();
        let mut refuse = |(kind, error): (String, BuildError)| {
            let Some((_, first, also)) = refusals.iter_mut().find(|(known, ..)| *known == kind)
            else {
                refusals.push((kind, error, vec![]));
                return;
            };
            if let Some(at) = error
                .location
                .filter(|at| first.location.as_ref() != Some(at))
            {
                let place = format!("{}:{}:{}", at.file.display(), at.line, at.col);
                if !also.contains(&place) {
                    also.push(place);
                }
            }
        };
        for (origin, f, line, byte) in &refused {
            let at = exact.remove(&(byte + f.byte_start).to_string());
            refuse(raw_fail(*origin, f, *line, at));
        }
        let reasons = refusals.into_iter().map(|(_, mut error, also)| {
            const PLACES: usize = 8;
            if !also.is_empty() {
                let shown = also[..also.len().min(PLACES)].join(", ");
                error.message += &format!("\n  Also at {shown}");
                if also.len() > PLACES {
                    error.message += &format!(" and {} more", also.len() - PLACES);
                }
            }
            error
        });
        let reasons = reasons.chain(native.map(|(_, error)| error));
        return Err(BuildError::joined(reasons).expect("a refusal"));
    }
    counts.prelude_bytes = out.len();
    check_forbidden_globals(&out)
        .map_err(|f| BuildError::new("contract-ts-admission", format!("bundle refused: {f}")))?;
    counts.intl_bytes = bundle_mjs.len();
    Ok((
        out,
        Analysis {
            used,
            native_error: native.map(|(_, error)| error),
            runtime_keys,
            secret_sites: secret_sites(bundle_mjs, sourcemap_json, &decoded, mounts),
        },
        counts,
    ))
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ExportClause {
    pub range: Range<usize>,
    /// (Exported name, local binding), in clause order.
    pub bindings: Vec<(String, String)>,
}

/// Admitted module bytes and their structurally verified export clause.
///
/// ```compile_fail
/// use exact_js_ts_build::BundleSource;
/// let _ = BundleSource::verify(String::new(), None);
/// ```
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct BundleSource {
    text: String,
    pub(super) runtime_keys: BTreeMap<String, usize>,
    pub(super) native_error: Option<BuildError>,
    pub(super) secret_sites: BTreeMap<String, crate::Location>,
    export: Option<ExportClause>,
}

impl BundleSource {
    /// Verify the byte range accompanying a formatted bundle before lowering it.
    fn verify(text: String, range: Option<Range<usize>>) -> Result<Self, BuildError> {
        let export = read_export(&text)?;
        if export.as_ref().map(|clause| &clause.range) != range.as_ref() {
            return Err(export_range_error());
        }
        Self::from_parsed(text, export)
    }

    fn from_parsed(text: String, export: Option<ExportClause>) -> Result<Self, BuildError> {
        if let Some(clause) = &export {
            let slice = &text[clause.range.clone()];
            let parsed = read_export(slice)?;
            if !parsed.is_some_and(|parsed| {
                parsed.range == (0..slice.len()) && parsed.bindings == clause.bindings
            }) {
                return Err(export_range_error());
            }
        }
        Ok(Self {
            text,
            export,
            runtime_keys: BTreeMap::new(),
            native_error: None,
            secret_sites: BTreeMap::new(),
        })
    }

    pub fn export(&self) -> Option<&ExportClause> {
        self.export.as_ref()
    }
}

impl std::ops::Deref for BundleSource {
    type Target = str;

    fn deref(&self) -> &str {
        &self.text
    }
}

fn export_range_error() -> BuildError {
    crate::bundle_error("export range must name the parsed export clause; rebuild app.ts")
}

fn describe_export(export: &ExportNamedDeclaration<'_>) -> ExportClause {
    ExportClause {
        range: export.span.start as usize..export.span.end as usize,
        bindings: export
            .specifiers
            .iter()
            .map(|spec| (spec.exported.name().into(), spec.local.name().into()))
            .collect(),
    }
}

fn read_export(bundle: &str) -> Result<Option<ExportClause>, BuildError> {
    let arena = Allocator::default();
    let parsed = Parser::new(&arena, bundle, SourceType::mjs()).parse();
    if let Some(error) = parsed.diagnostics.first() {
        return Err(crate::bundle_error(format!(
            "invalid admitted module: {}",
            error.message
        )));
    }
    let mut exports = parsed.program.body.iter().filter_map(|stmt| match stmt {
        Statement::ExportNamedDeclaration(export) => Some(export.as_ref()),
        _ => None,
    });
    let export = exports.next();
    if exports.next().is_some() {
        return Err(export_range_error());
    }
    Ok(export.map(describe_export))
}

// the bundle has already passed origin checks. retain only locations that
// survived admission unchanged, before the reformatted export clause.
pub(super) fn private_map(
    raw: &str,
    bundle: &BundleSource,
    map: &str,
) -> Result<String, BuildError> {
    let body = &bundle[..bundle.export().map_or(bundle.len(), |e| e.range.start)];
    let original = if raw.starts_with(body) {
        body
    } else {
        &raw[..read_export(raw)?.map_or(raw.len(), |e| e.range.start)]
    };
    if original.lines().count() != body.lines().count() {
        return Err(crate::bundle_error(
            "cannot map lines moved during admission; omit --map or --map-detail to build without symbols",
        ));
    }
    let mut map: crate::SourceMap = serde_json::from_str(map).map_err(|_| malformed_map())?;
    let mut mappings = String::with_capacity(map.mappings.len());
    let mut input = [0; 5];
    let mut emitted = [0; 5];
    for (line, ((before, after), segments)) in original
        .lines()
        .zip(body.lines())
        .zip(map.mappings.split(';'))
        .enumerate()
    {
        if line > 0 {
            mappings.push(';');
        }
        // only generated columns reset per line. rebase other deltas after a skipped line.
        input[0] = 0;
        emitted[0] = 0;
        for (i, segment) in segments.split(',').filter(|s| !s.is_empty()).enumerate() {
            let fields = decode_segment(segment, &mut input).ok_or_else(malformed_map)?;
            if before != after {
                continue;
            }
            if i > 0 {
                mappings.push(',');
            }
            for field in 0..fields {
                crate::maps::push_delta(&mut mappings, input[field] - emitted[field]);
                emitted[field] = input[field];
            }
        }
    }
    map.mappings = mappings;
    serde_json::to_string(&map).map_err(|_| malformed_map())
}

fn format_clause(original: &str) -> String {
    let mut clause = String::with_capacity(original.len());
    for (idx, word) in original.split_whitespace().enumerate() {
        if idx > 0 {
            clause.push(' ');
        }
        clause.push_str(word);
    }
    clause
}

pub(super) fn formatted_len(raw: &str) -> Result<usize, BuildError> {
    let Some(export) = read_export(raw)? else {
        return Ok(raw.len());
    };
    let original = &raw[export.range];
    Ok(raw.len() - original.len() + format_clause(original).len())
}

fn format_exports(mut bundle: String) -> Result<BundleSource, BuildError> {
    let Some(export) = read_export(&bundle)? else {
        return BundleSource::from_parsed(bundle, None);
    };
    let original = &bundle[export.range.clone()];
    let clause = format_clause(original);
    if clause == original {
        return BundleSource::from_parsed(bundle, Some(export));
    }
    let start = export.range.start;
    bundle.replace_range(export.range, &clause);
    BundleSource::verify(bundle, Some(start..start + clause.len()))
}

pub(crate) fn admit_and_format(
    raw: &str,
    map: &str,
    inputs: &[&str],
    grants: GrantedCapabilities,
    mounts: &crate::snapshot::SourceMounts,
    confined: bool,
) -> Result<(BundleSource, bool, AdmitCounts), BuildError> {
    let (bundle, intl, counts) = admit(raw, map, inputs, grants, mounts, confined)?;
    let mut source = format_exports(bundle)?;
    source.native_error = intl.native_error;
    source.runtime_keys = intl.runtime_keys;
    source.secret_sites = intl.secret_sites;
    Ok((source, intl.used, counts))
}

#[cfg(test)]
#[path = "admit_tests.rs"]
mod tests;
