use super::*;
use alloc::rc::Rc;
use exact_plan::Stdlib;

type Rect = [f64; 4];
/// Asks the host where a field draws a range of its text: the field's node and generation,
/// then the range in UTF-16 units. The host reads the control and must not call the engine.
pub type RangeReader = Rc<dyn Fn([u32; 2], [u32; 2]) -> Option<Rect>>;

/// What the open actions can measure, by authored id.
#[derive(Default)]
pub struct Geometry {
    /// Border boxes from layout.
    pub frames: BTreeMap<String, Rect>,
    /// Only boxes whose visible bounds differ from layout need an entry.
    pub transformed: BTreeMap<String, Rect>,
    /// The nearest `lang` on or around each element with an `id`, in the order of the page.
    /// The last element with an `id` answers for it, as in the maps.
    pub langs: Vec<(String, Option<String>)>,
    /// `scrollLeft`, `scrollTop`, `scrollWidth`, `scrollHeight`, `clientWidth`, `clientHeight`.
    #[cfg(any(exact_scroll_metrics, not(exact_core_product)))]
    pub scrollers: BTreeMap<String, [f64; 6]>,
    /// Node and generation of each text field.
    #[cfg(any(exact_range_frames, not(exact_core_product)))]
    pub fields: BTreeMap<String, [u32; 2]>,
    #[cfg(any(exact_range_frames, not(exact_core_product)))]
    pub ranges: Option<RangeReader>,
    /// The boxes that `elementFromPoint` finds.
    #[cfg(any(exact_point_reads, not(exact_core_product)))]
    pub points: Option<exact_scene::points::Points>,
}

impl Geometry {
    pub(in crate::state) fn read(
        &self,
        op: Stdlib,
        args: &[Value],
        pc: usize,
    ) -> Result<Value, Trap> {
        let mismatch = Trap::TypeMismatch {
            pc,
            op: Opcode::Call,
        };
        if let (Stdlib::LangOf, [id, page]) = (op, args) {
            let id = id.as_str().ok_or(mismatch)?;
            let lang = self.langs.iter().rfind(|(name, _)| name == id);
            let lang = lang.and_then(|(_, lang)| lang.as_deref());
            return Ok(lang.map_or_else(|| page.clone(), Value::str));
        }
        let rect = match (op, args) {
            (Stdlib::Frame | Stdlib::Measure, [id]) => {
                let id = id.as_str().ok_or(mismatch)?;
                let visible = matches!(op, Stdlib::Frame).then(|| self.transformed.get(id));
                visible.flatten().or_else(|| self.frames.get(id)).copied()
            }
            #[cfg(any(exact_scroll_metrics, not(exact_core_product)))]
            (Stdlib::ScrollMetrics, [id]) => {
                let numbers = self.scrollers.get(id.as_str().ok_or(mismatch)?);
                let record = |n: &[f64; 6]| Value::record(n.map(Value::Number).to_vec());
                return Ok(Value::Option(numbers.map(|n| Rc::new(record(n)))));
            }
            #[cfg(any(exact_point_reads, not(exact_core_product)))]
            (Stdlib::ElementFromPoint, &[Value::Number(x), Value::Number(y)]) => {
                let front = self.points.as_ref().and_then(|p| p.front([x, y]));
                return Ok(Value::Option(front.map(|id| Rc::new(Value::str(id)))));
            }
            #[cfg(any(exact_point_reads, not(exact_core_product)))]
            (Stdlib::ElementsFromPoint, &[Value::Number(x), Value::Number(y)]) => {
                let all = self.points.iter().flat_map(|p| p.all([x, y]));
                return Ok(Value::list(all.map(Value::str).collect()));
            }
            #[cfg(any(exact_range_frames, not(exact_core_product)))]
            (Stdlib::RangeFrame, [id, Value::Number(start), Value::Number(end)]) => {
                let field = self.fields.get(id.as_str().ok_or(mismatch)?);
                // A fraction counts as the character that it falls in, as in a browser.
                let range = [start, end].map(|n| *n as u32);
                field
                    .zip(self.ranges.as_ref())
                    .filter(|_| *start >= 0. && end >= start && *end < f64::from(u32::MAX))
                    .and_then(|(field, read)| read(*field, range))
            }
            _ => return Err(mismatch),
        };
        Ok(geometry_record(rect))
    }
}

pub fn geometry_record(rect: Option<Rect>) -> Value {
    let [x, y, w, h] = rect.unwrap_or_default().map(Value::Number);
    let unavailable = Value::Bool(rect.is_none());
    Value::record(vec![x, y, w, h, Value::Bool(false), unavailable])
}

#[cfg(test)]
mod tests;
