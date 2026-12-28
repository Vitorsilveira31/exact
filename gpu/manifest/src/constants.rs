//! Values supplied to native pipelines after baking the shader.
use crate::{ShaderKey, sha256};
use std::collections::BTreeMap;

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum ConstantValue {
    Bool(bool),
    I32(i32),
    U32(u32),
    F32(f32),
    /// IEEE 754 binary16 bits.
    F16(u16),
}

impl ConstantValue {
    pub fn bits(self) -> u32 {
        match self {
            Self::Bool(v) => u32::from(v),
            Self::U32(v) => v,
            Self::I32(v) => v as u32,
            Self::F32(v) => v.to_bits(),
            Self::F16(bits) => u32::from(bits),
        }
    }
}

#[derive(Clone, Debug, Default)]
pub struct PipelineConstants(BTreeMap<u16, ConstantValue>);

impl PipelineConstants {
    pub fn new(values: &[(u16, ConstantValue)]) -> Result<Self, String> {
        let mut map = BTreeMap::new();
        for &(id, value) in values {
            if matches!(value,ConstantValue::F32(f) if !f.is_finite())
                || matches!(value,ConstantValue::F16(bits) if bits & 0x7c00 == 0x7c00)
                || map.insert(id, value).is_some()
            {
                return Err(format!("invalid or duplicate function constant {id}"));
            }
        }
        Ok(Self(map))
    }

    pub fn values(&self) -> impl ExactSizeIterator<Item = (u16, ConstantValue)> + '_ {
        self.0.iter().map(|(&id, &value)| (id, value))
    }

    /// The key to use in CreateBakedShaderModule. A different value or
    /// scalar type must never select another pipeline's cache entry.
    pub fn key(&self, base: ShaderKey) -> ShaderKey {
        if self.0.is_empty() {
            return base;
        }
        let mut bytes = b"exact-pipeline-constants\0".to_vec();
        bytes.extend(base.0);
        for (id, value) in self.values() {
            bytes.extend(id.to_le_bytes());
            bytes.push(match value {
                ConstantValue::Bool(_) => 0,
                ConstantValue::I32(_) => 1,
                ConstantValue::U32(_) => 2,
                ConstantValue::F32(_) => 3,
                ConstantValue::F16(_) => 4,
            });
            bytes.extend(value.bits().to_le_bytes());
        }
        ShaderKey(sha256(&bytes))
    }
}

#[test]
fn keys_include_types_and_values_in_id_order() {
    use ConstantValue::*;
    let base = ShaderKey([3; 32]);
    let key = |pairs: &[_]| PipelineConstants::new(pairs).unwrap().key(base);
    assert_eq!(key(&[]), base);
    assert_eq!(
        key(&[(2, U32(1)), (0, Bool(true))]),
        key(&[(0, Bool(true)), (2, U32(1))])
    );
    assert_ne!(key(&[(2, U32(1))]), key(&[(2, I32(1))]));
    assert_ne!(key(&[(2, U32(1))]), key(&[(2, U32(2))]));
    assert!(PipelineConstants::new(&[(0, Bool(true)), (0, U32(2))]).is_err());
}

#[test]
fn half_constants_preserve_bits_and_refuse_nonfinite_values() {
    use ConstantValue::*;
    let key = |value| {
        PipelineConstants::new(&[(1, value)])
            .unwrap()
            .key(ShaderKey([0; 32]))
    };
    assert_ne!(key(F16(0)), key(F16(0x8000)));
    assert_ne!(key(F16(0)), key(F32(0.0)));
    for bits in [0x7c00, 0xfc00, 0x7e01] {
        assert!(PipelineConstants::new(&[(1, F16(bits))]).is_err());
    }
}
