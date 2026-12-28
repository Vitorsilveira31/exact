use super::{bytes, ByteArgs, DoorError, Json, ModuleSchema, SchemaIndex};
use exact_module_schema::{OperationDecl, TypeRef};
use std::collections::BTreeMap;

pub(super) fn validate_operation_args(
    schema: &ModuleSchema,
    index: Option<&SchemaIndex>,
    op: &OperationDecl,
    args: &BTreeMap<String, Json>,
    bytes: &ByteArgs,
) -> Result<(), DoorError> {
    bytes::validate_byte_args(op, args, bytes)?;
    for field in op
        .args
        .iter()
        .filter(|f| !bytes.iter().any(|(n, _)| *n == f.name))
    {
        let Some(val) = args.get(&field.name) else {
            if field.optional {
                continue;
            }
            return Err(DoorError::InvalidArgument {
                field: field.name.clone(),
                reason: "missing required argument".into(),
            });
        };
        if val.is_null() && field.optional {
            continue;
        }
        validate_json_value_with_index(schema, index, &field.name, &field.ty, val)?;
    }
    Ok(())
}

#[derive(Clone, Copy)]
enum FieldPath<'a> {
    Root(&'a str),
    Nested(&'a FieldPath<'a>, &'a str),
}

impl std::fmt::Display for FieldPath<'_> {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            Self::Root(name) => f.write_str(name),
            Self::Nested(parent, name) => write!(f, "{parent}.{name}"),
        }
    }
}

/// Check a view payload against the same wire types as an operation.
pub fn validate_json_value(
    schema: &ModuleSchema,
    field: &str,
    ty: &TypeRef,
    val: &Json,
) -> Result<(), DoorError> {
    validate_json_value_with_index(schema, None, field, ty, val)
}

pub(super) fn validate_json_value_with_index(
    schema: &ModuleSchema,
    index: Option<&SchemaIndex>,
    field: &str,
    ty: &TypeRef,
    val: &Json,
) -> Result<(), DoorError> {
    validate_json_value_at(schema, index, FieldPath::Root(field), ty, val)
}

fn validate_json_value_at(
    schema: &ModuleSchema,
    index: Option<&SchemaIndex>,
    field: FieldPath<'_>,
    ty: &TypeRef,
    val: &Json,
) -> Result<(), DoorError> {
    match ty {
        TypeRef::Unit => Ok(()),
        TypeRef::Bool => val
            .as_bool()
            .map(|_| ())
            .ok_or_else(|| DoorError::InvalidArgument {
                field: field.to_string(),
                reason: "expected bool".into(),
            }),
        TypeRef::Int { min, max } => {
            let n = val.as_i64().ok_or_else(|| DoorError::InvalidArgument {
                field: field.to_string(),
                reason: "expected integer".into(),
            })?;
            if let Some(lo) = min {
                if n < *lo {
                    return Err(DoorError::InvalidArgument {
                        field: field.to_string(),
                        reason: format!("{n} is below minimum {lo}"),
                    });
                }
            }
            if let Some(hi) = max {
                if n > *hi {
                    return Err(DoorError::InvalidArgument {
                        field: field.to_string(),
                        reason: format!("{n} is above maximum {hi}"),
                    });
                }
            }
            Ok(())
        }
        TypeRef::Float { min, max } => {
            let n = val.as_f64().ok_or_else(|| DoorError::InvalidArgument {
                field: field.to_string(),
                reason: "expected finite number".into(),
            })?;
            if !n.is_finite() {
                return Err(DoorError::InvalidArgument {
                    field: field.to_string(),
                    reason: "must be finite".into(),
                });
            }
            if let Some(lo) = min {
                if n < *lo {
                    return Err(DoorError::InvalidArgument {
                        field: field.to_string(),
                        reason: format!("{n} is below minimum {lo}"),
                    });
                }
            }
            if let Some(hi) = max {
                if n > *hi {
                    return Err(DoorError::InvalidArgument {
                        field: field.to_string(),
                        reason: format!("{n} is above maximum {hi}"),
                    });
                }
            }
            Ok(())
        }
        TypeRef::Id { .. } => val
            .as_str()
            .map(|_| ())
            .ok_or_else(|| DoorError::InvalidArgument {
                field: field.to_string(),
                reason: "expected string identifier".into(),
            }),
        TypeRef::String { max_bytes } => {
            let s = val.as_str().ok_or_else(|| DoorError::InvalidArgument {
                field: field.to_string(),
                reason: "expected string".into(),
            })?;
            if let Some(limit) = max_bytes {
                if s.len() > *limit as usize {
                    return Err(DoorError::InvalidArgument {
                        field: field.to_string(),
                        reason: format!("string length {} exceeds max_bytes {limit}", s.len()),
                    });
                }
            }
            Ok(())
        }
        TypeRef::Option { inner } => {
            if val.is_null() {
                Ok(())
            } else {
                validate_json_value_at(schema, index, field, inner, val)
            }
        }
        TypeRef::List { item, max_len } => {
            let arr = val.as_array().ok_or_else(|| DoorError::InvalidArgument {
                field: field.to_string(),
                reason: "expected list".into(),
            })?;
            if let Some(limit) = max_len {
                if arr.len() > *limit as usize {
                    return Err(DoorError::InvalidArgument {
                        field: field.to_string(),
                        reason: format!("list length {} exceeds max_len {limit}", arr.len()),
                    });
                }
            }
            for elem in arr {
                validate_json_value_at(schema, index, field, item, elem)?;
            }
            Ok(())
        }
        TypeRef::Named { name } => {
            let enum_decl = match index {
                Some(idx) => idx.enums.get(name).map(|&i| &schema.enums[i]),
                None => schema.enums.iter().find(|e| e.name == *name),
            };
            if let Some(e) = enum_decl {
                let s = val.as_str().ok_or_else(|| DoorError::InvalidArgument {
                    field: field.to_string(),
                    reason: format!("expected enum {name} string"),
                })?;
                if !e.members.iter().any(|m| m == s) {
                    return Err(DoorError::InvalidArgument {
                        field: field.to_string(),
                        reason: format!("{s:?} is not a member of enum {name}"),
                    });
                }
                return Ok(());
            }
            let shape_decl = match index {
                Some(idx) => idx.shapes.get(name).map(|&i| &schema.shapes[i]),
                None => schema.shapes.iter().find(|s| s.name == *name),
            };
            if let Some(shape) = shape_decl {
                let obj = val.as_object().ok_or_else(|| DoorError::InvalidArgument {
                    field: field.to_string(),
                    reason: format!("expected object for shape {name}"),
                })?;
                for f in &shape.fields {
                    match obj.get(&f.name) {
                        Some(v) if !(v.is_null() && f.optional) => {
                            validate_json_value_at(
                                schema,
                                index,
                                FieldPath::Nested(&field, &f.name),
                                &f.ty,
                                v,
                            )?;
                        }
                        None if !f.optional => {
                            return Err(DoorError::InvalidArgument {
                                field: FieldPath::Nested(&field, &f.name).to_string(),
                                reason: "missing required field".into(),
                            });
                        }
                        _ => {}
                    }
                }
                return Ok(());
            }
            Ok(())
        }
        TypeRef::Bytes { max_bytes } => {
            let arr = val.as_array().ok_or_else(|| DoorError::InvalidArgument {
                field: field.to_string(),
                reason: "expected byte array".into(),
            })?;
            if let Some(limit) = max_bytes {
                if arr.len() > *limit as usize {
                    return Err(DoorError::InvalidArgument {
                        field: field.to_string(),
                        reason: format!("byte length {} exceeds max_bytes {limit}", arr.len()),
                    });
                }
            }
            Ok(())
        }
        TypeRef::Handle { .. } => {
            val.as_u64()
                .map(|_| ())
                .ok_or_else(|| DoorError::InvalidArgument {
                    field: field.to_string(),
                    reason: "expected handle id".into(),
                })
        }
    }
}
