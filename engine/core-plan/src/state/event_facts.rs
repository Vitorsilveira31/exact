//! The fields of an event record that only an app that reads them has
//! ([`Plan::optional_fields`]), in the order of its type.
use super::*;
use exact_core::scene_delta::StringProperty;

/// The lock keys in the flags of a press, after four modifiers and two bits for the pointer.
pub const CAPS_LOCK: u8 = 64;
pub const NUM_LOCK: u8 = 128;

/// Adds the optional fields to a record of the fields that every app has.
pub fn with_facts(record: Value, facts: Vec<Value>) -> Value {
    match record {
        Value::Record(fields) if !facts.is_empty() => {
            Value::record(fields.iter().cloned().chain(facts).collect())
        }
        record => record,
    }
}

fn locked(field: &str, locks: u8) -> Value {
    let mask = match field {
        r#"getModifierState("CapsLock")"# => CAPS_LOCK,
        r#"getModifierState("NumLock")"# => NUM_LOCK,
        _ => 0,
    };
    Value::Bool(locks & mask != 0)
}

impl<const DATA: bool, const SELECT: u32> Session<DATA, SELECT> {
    fn facts(&self, record: &str, value: impl FnMut(&str) -> Value) -> Vec<Value> {
        self.plan.optional_fields(record).map(value).collect()
    }

    fn authored_id(&self, slot: SlotId) -> Option<String> {
        let row = self.reader().get(slot)?;
        let id = row.properties.owned(StringProperty::Id).ok()??;
        // The build names some of its own elements.
        (!id.is_empty() && !id.starts_with("_exact_")).then_some(id)
    }

    /// The id of the nearest element, from `inner` out, that has one.
    fn nearest_id(&self, inner: SlotId) -> Value {
        let mut id = None;
        self.reader().ancestor(inner, |slot| {
            id = self.authored_id(slot);
            id.is_some()
        });
        Value::str(id.as_deref().unwrap_or(""))
    }

    /// `inner` is the innermost element under the pointer. A key or an assistive tool sends no
    /// `flags`, and then it is the element that was pressed.
    pub fn press_facts(&self, inner: SlotId, flags: Option<u8>) -> Vec<Value> {
        self.facts("MouseEvent", |field| match field {
            "target" => self.nearest_id(inner),
            "pointerType" => Value::str(match flags.map(|flags| flags >> 4 & 3) {
                None => "",
                Some(1) => "touch",
                Some(2) => "pen",
                Some(_) => "mouse",
            }),
            "defaultPrevented" => Value::Bool(self.default_prevented()),
            field => locked(field, flags.unwrap_or(0)),
        })
    }

    pub fn key_facts(&self, focused: Option<SlotId>, locks: u8) -> Vec<Value> {
        self.facts("KeyboardEvent", |field| match field {
            "target" => {
                let id = focused.and_then(|slot| self.authored_id(slot));
                Value::str(id.as_deref().unwrap_or(""))
            }
            "defaultPrevented" => Value::Bool(self.default_prevented()),
            field => locked(field, locks),
        })
    }

    /// A pointer that touches at one point, `moved` from its last event. `flags` has the lock keys.
    #[cfg(not(exact_core_product))]
    pub fn pointer_facts(
        &self,
        inner: impl Fn() -> Option<SlotId>,
        moved: [f64; 2],
        [x, y]: [f64; 2],
        flags: u8,
    ) -> Vec<Value> {
        self.facts("PointerEvent", |field| match field {
            "isPrimary" => Value::Bool(true),
            "characterRange" => Value::NONE,
            "samples" => Value::list(vec![Value::record(
                [x, y, self.now()].map(Value::Number).into(),
            )]),
            _ => self.pointer_field(field, &inner, moved, flags),
        })
    }

    /// Hit testing is needed only for a handler that reads the target.
    pub fn pointer_field(
        &self,
        field: &str,
        inner: impl FnOnce() -> Option<SlotId>,
        [dx, dy]: [f64; 2],
        flags: u8,
    ) -> Value {
        match field {
            "target" => inner().map_or_else(|| Value::str(""), |slot| self.nearest_id(slot)),
            "width" | "height" => Value::Number(1.),
            "movementX" => Value::Number(dx),
            "movementY" => Value::Number(dy),
            field => locked(field, flags),
        }
    }

    pub fn default_prevented(&self) -> bool {
        self.commands()
            .iter()
            .any(|(name, _)| name == "preventDefault")
    }

    /// Tells the next action that hears a key whether an earlier one called `preventDefault()`.
    pub fn mark_prevented(&self, record: Value) -> Value {
        let (Value::Record(fields), true) = (&record, self.default_prevented()) else {
            return record;
        };
        let mut names = self.plan.optional_fields("KeyboardEvent");
        let Some(at) = names.position(|field| field == "defaultPrevented") else {
            return record;
        };
        let always = fields.len() - self.plan.optional_fields("KeyboardEvent").count();
        let mut fields = fields.to_vec();
        fields[always + at] = Value::Bool(true);
        Value::record(fields)
    }
}
