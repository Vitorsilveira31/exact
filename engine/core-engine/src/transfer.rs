//! Shared drag representations and drop event values (LLP 1263.003).
#![cfg(any(exact_native, feature = "typed-drag", feature = "development"))]
use exact_core::scene_delta::{columns::Value, Properties};
use exact_schema::PropId;

#[cfg(any(exact_native, feature = "typed-drag"))]
use exact_core::scene_delta::{columns::Set, Text};

/// HTML's `dropEffect`.
#[cfg(any(exact_native, feature = "typed-drag"))]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DropEffect {
    None,
    Copy,
    #[cfg(any(all(exact_native, any(test, exact_link_drags)), feature = "typed-drag"))]
    Move,
}

#[cfg(any(exact_native, feature = "typed-drag"))]
impl DropEffect {
    pub fn name(self) -> &'static str {
        match self {
            Self::None => "none",
            Self::Copy => "copy",
            #[cfg(any(all(exact_native, any(test, exact_link_drags)), feature = "typed-drag"))]
            Self::Move => "move",
        }
    }
}

/// The operation that a source proposes.
#[cfg(any(all(exact_native, any(test, exact_link_drags)), feature = "typed-drag"))]
pub(super) fn effect(props: &Properties) -> DropEffect {
    let moves = props.carried().is_some_and(|columns| {
        matches!(columns.get(PropId::TransferEffect as u16),
            Some(Value::Str(word)) if word.with_str(|word| word == "move"))
    });
    if moves {
        DropEffect::Move
    } else {
        DropEffect::Copy
    }
}

#[cfg(any(exact_native, feature = "typed-drag"))]
fn policy(columns: &dyn Set) -> Option<(&Text, Option<&Text>)> {
    let Value::Str(kind) = columns.get(PropId::DropAccept as u16)? else {
        return None;
    };
    match columns.get(PropId::DropReject as u16) {
        Some(Value::Str(ids)) => Some((kind, Some(ids))),
        None => Some((kind, None)),
        _ => None,
    }
}

#[cfg(any(exact_native, feature = "typed-drag"))]
pub(super) fn drop_policy(props: &Properties) -> Option<(String, String)> {
    let columns = props.carried()?;
    let (kind, ids) = policy(&*columns)?;
    let rejected = ids
        .map(Text::try_string)
        .transpose()
        .ok()?
        .unwrap_or_default();
    Some((kind.try_string().ok()?, rejected))
}

#[cfg(any(exact_native, feature = "typed-drag"))]
pub(super) fn with_drop_policy<T>(
    props: &Properties,
    read: impl FnOnce(&str, &str) -> T,
) -> Option<T> {
    let columns = props.carried()?;
    let (kind, ids) = policy(&*columns)?;
    Some(kind.with_str(|kind| match ids {
        Some(ids) => ids.with_str(|ids| read(kind, ids)),
        None => read(kind, ""),
    }))
}

#[cfg(exact_native)]
pub(super) fn operation(wire: &str) -> (&str, DropEffect) {
    #[cfg(any(test, exact_link_drags))]
    if let Some(rest) = wire.strip_prefix("move\n") {
        return (rest, DropEffect::Move);
    }
    (wire, DropEffect::Copy)
}

#[cfg(all(exact_native, any(test, exact_drag_results)))]
#[derive(Default)]
pub(super) struct Deliveries(alloc::collections::VecDeque<(u64, DropEffect)>);

#[cfg(all(exact_native, any(test, exact_drag_results)))]
impl Deliveries {
    pub(super) fn record(&mut self, ticket: u64, effect: DropEffect) {
        // A recycled source never sends its end. Bound abandoned receipts even during a long drag.
        if self.0.len() == 32 {
            self.0.pop_front();
        }
        self.0.push_back((ticket, effect));
    }

    pub(super) fn ended(&mut self, wire: &str) -> Option<exact_plan::Value> {
        let drops = &mut self.0;
        let (result, kind) = wire.split_once('\n')?;
        let effect = match result {
            "copy" => DropEffect::Copy,
            "none" => DropEffect::None,
            _ => {
                let ticket = result.parse::<u64>().ok()?;
                drops
                    .iter()
                    .position(|&(id, _)| id == ticket)
                    .and_then(|index| drops.remove(index))
                    .map_or(DropEffect::None, |(_, effect)| effect)
            }
        };
        Some(record(
            kind,
            [0.; 4],
            exact_plan::Value::list(vec![]),
            vec![],
            effect,
        ))
    }
}

// The four coordinates are in viewport and destination space respectively.
// Only the last field can contain arbitrary bytes of UTF-8, including newlines.
#[cfg(exact_native)]
pub(super) fn local_drop(
    props: &Properties,
    wire: &str,
    event: exact_plan::EventKind,
    plan: &exact_plan::Plan,
) -> Option<exact_plan::Value> {
    let (wire, effect) = operation(wire);
    let mut fields = wire.splitn(6, '\n');
    let kind = fields.next()?;
    let mut coordinate = || fields.next()?.parse::<f64>().ok().filter(|v| v.is_finite());
    let (x, y, dx, dy) = (coordinate()?, coordinate()?, coordinate()?, coordinate()?);
    let data = fields.next()?;
    payload(props, kind, data, [x, y, dx, dy], event, effect, plan)
}

#[cfg(any(exact_native, feature = "typed-drag"))]
pub(super) fn accepts<T: AsRef<str>>(
    accepted: &str,
    rejected: &str,
    kind: &str,
    encode: impl FnOnce() -> T,
) -> bool {
    if kind != accepted || rejected.is_empty() {
        return kind == accepted;
    }
    let id = encode();
    !rejected
        .split_terminator('\n')
        .any(|item| item == id.as_ref())
}

#[cfg(any(exact_native, feature = "typed-drag"))]
pub(super) fn payload(
    props: &Properties,
    kind: &str,
    data: &str,
    point: [f64; 4],
    event: exact_plan::EventKind,
    effect: DropEffect,
    #[cfg_attr(not(all(exact_native, exact_mac_file_drops)), allow(unused_variables))]
    plan: &exact_plan::Plan,
) -> Option<exact_plan::Value> {
    use exact_plan::{EventKind, Value};
    let external = cfg!(all(exact_native, exact_mac_file_drops)) && kind == "Files";
    if (!external && (!kind.starts_with("x-exact/") || kind.len() == 8))
        || !point.into_iter().all(f64::is_finite)
    {
        return None;
    }
    // As in the DOM, a leave has no operation.
    let effect = if event == EventKind::Dragleave {
        DropEffect::None
    } else {
        effect
    };
    // A leave closes a preview even if the item just became ineligible.
    if event != EventKind::Dragleave {
        let allowed = with_drop_policy(props, |accepted, rejected| {
            if external {
                return exact_core_plan::file_drop_filter(accepted);
            }
            accepts(accepted, rejected, kind, || {
                exact_route::encode_uri_component(data)
            })
        });
        // Native dispatch has already resolved the live listener. An unfiltered
        // receiver may take a local item, but a file always needs an explicit filter.
        if !allowed.unwrap_or(event != EventKind::Drop || cfg!(exact_native) && !external) {
            return None;
        }
    }
    let files = match (external, event) {
        #[cfg(all(exact_native, exact_mac_file_drops))]
        (true, EventKind::Drop) => {
            crate::input::controls::picked_files(data, true, exact_core_plan::relative_paths(plan))?
        }
        _ => Value::list(vec![]),
    };
    let items = if !external && event == EventKind::Drop {
        vec![Value::record(vec![
            Value::Number(0.),
            Value::str(kind),
            Value::str(data),
        ])]
    } else {
        Vec::new()
    };
    Some(record(kind, point, files, items, effect))
}

/// The fields of `DragEvent` in the order of its type. A `dragend` has only a type and an effect.
#[cfg(any(exact_native, feature = "typed-drag"))]
pub(super) fn record(
    kind: &str,
    point: [f64; 4],
    files: exact_plan::Value,
    items: Vec<exact_plan::Value>,
    effect: DropEffect,
) -> exact_plan::Value {
    use exact_plan::Value;
    let [x, y, dx, dy] = point.map(Value::Number);
    let types = if kind.is_empty() {
        Vec::new()
    } else {
        vec![Value::str(kind)]
    };
    Value::record(vec![
        dx,
        dy,
        files,
        Value::Bool(false),
        Value::Bool(false),
        Value::Bool(false),
        Value::Bool(false),
        x,
        y,
        Value::list(types),
        Value::list(items),
        Value::str(effect.name()),
    ])
}

#[cfg(any(exact_native, feature = "typed-drag"))]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct LiftStyle {
    pub shape: Option<(f32, f32)>,
    pub background: exact_core_plan::native_tables::LiftBackground,
}

#[cfg(any(exact_native, feature = "typed-drag"))]
pub(super) fn lift(props: &Properties) -> Option<LiftStyle> {
    use exact_core_plan::native_tables::LiftBackground;
    let columns = props.carried()?;
    let pixels = |key: PropId| match columns.get(key as u16) {
        Some(Value::Float(bits)) => Some(f64::from_bits(*bits) as f32),
        Some(Value::Int(value)) => Some(*value as f32),
        _ => None,
    };
    let shape = match (pixels(PropId::LiftInset), pixels(PropId::LiftRadius)) {
        (Some(i), Some(r)) if i.is_finite() && r.is_finite() && r >= 0. => Some((i, r)),
        _ => None,
    };
    let background = match columns.get(PropId::LiftBackground as u16) {
        Some(Value::Str(text)) => text.with_str(LiftBackground::parse).unwrap_or_default(),
        _ => LiftBackground::Auto,
    };
    Some(LiftStyle { shape, background })
}

#[derive(Clone, PartialEq, Eq)]
pub(super) struct Offer {
    pub payload: String,
    pub plain_end: u32,
    pub html_end: u32,
    pub type_end: u32,
    pub data_end: u32,
    pub assets_end: u32,
    pub pictures: bool,
    pub files: bool,
}

pub(super) fn offer(props: &Properties) -> Result<Option<Offer>, String> {
    if props.flag(PropId::Draggable as u16) != Some(true) {
        return Ok(None);
    }
    let Some(columns) = props.carried() else {
        return Ok(None);
    };
    let mut payload = String::new();
    let mut append = |prop: PropId| {
        if let Some(Value::Str(text)) = columns.get(prop as u16) {
            text.with_str(|s| payload.push_str(s));
        }
        u32::try_from(payload.len()).map_err(|_| "link transfer exceeds scene capacity")
    };
    let plain_end = append(PropId::TransferText)?;
    let html_end = append(PropId::TransferHtml)?;
    let type_end = append(PropId::TransferType)?;
    let data_end = append(PropId::TransferData)?;
    let files = columns.get(PropId::TransferFiles as u16).is_some();
    // An empty picture list still constrains which images HTML may use.
    let pictures = columns.get(PropId::TransferPictures as u16).is_some();
    let assets_end = append(if files {
        PropId::TransferFiles
    } else {
        PropId::TransferPictures
    })?;
    if files {
        append(PropId::TransferNames)?;
        let assets = &payload[data_end as usize..assets_end as usize];
        let names = &payload[assets_end as usize..];
        if assets.is_empty() || assets.lines().count() != names.lines().count() {
            return Ok(None);
        }
    }
    // Without a text field a typed item is private. An empty text offers nothing.
    let private = type_end > html_end && columns.get(PropId::TransferText as u16).is_none();
    Ok((html_end > 0 || files || private).then_some(Offer {
        payload,
        plain_end,
        html_end,
        type_end,
        data_end,
        assets_end,
        pictures,
        files,
    }))
}
