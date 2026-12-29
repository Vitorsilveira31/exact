//! Resolve the descriptor pairs used by OpSampledImage in one verified SPIR-V entry.
//! A depth texture read by OpImageFetch alone never uses a sampler.
use std::collections::{BTreeMap, BTreeSet};

pub(super) type Slot = (u32, u32);
pub(super) type Pairs = Box<[(Slot, Slot)]>;

/// Follow descriptor loads, copies and array accesses emitted by the bake.
/// If a pair depends on an unresolved value (for example a function parameter),
/// the caller must keep checking every possible pairing.
pub(super) fn pairs(words: &[u32]) -> Option<Pairs> {
    let mut descriptors = BTreeMap::<u32, (Option<u32>, Option<u32>)>::new();
    let mut pairs = BTreeSet::new();
    let mut rest = words.get(5..)?;
    while let Some(&header) = rest.first() {
        let (instruction, next) = rest.split_at_checked((header >> 16) as usize)?;
        rest = next;
        match (header & 0xffff, instruction.get(1..)?) {
            // OpDecorate DescriptorSet, Binding
            (71, &[id, 34, set]) => descriptors.entry(id).or_default().0 = Some(set),
            (71, &[id, 33, binding]) => descriptors.entry(id).or_default().1 = Some(binding),
            // OpLoad, OpAccessChain, OpInBoundsAccessChain, OpCopyObject
            (61 | 65 | 66 | 83, &[_, id, source, ..]) => {
                if let Some(&slot) = descriptors.get(&source) {
                    descriptors.insert(id, slot);
                }
            }
            (86, &[_, _, image, sampler]) => {
                let slot = |id| match descriptors.get(&id) {
                    Some(&(Some(group), Some(binding))) => Some((group, binding)),
                    _ => None,
                };
                pairs.insert((slot(image)?, slot(sampler)?));
            }
            (86, _) => return None,
            _ => {}
        }
    }
    Some(pairs.into_iter().collect())
}

#[test]
fn pair_resolution_is_conservative_for_unknown_sources() {
    let mut module = vec![
        0,
        0,
        0,
        0,
        0,
        4 << 16 | 71,
        1,
        33,
        3,
        4 << 16 | 71,
        1,
        34,
        2,
        4 << 16 | 71,
        2,
        34,
        0,
        4 << 16 | 71,
        2,
        33,
        1,
        5 << 16 | 65,
        10,
        3,
        1,
        0,
        4 << 16 | 61,
        10,
        4,
        3,
        4 << 16 | 61,
        10,
        5,
        2,
    ];
    assert!(pairs(&module).unwrap().is_empty());
    module.extend([5 << 16 | 86, 10, 6, 4, 5]);
    assert_eq!(&*pairs(&module).unwrap(), &[((2, 3), (0, 1))]);
    module.extend([5 << 16 | 86, 10, 7, 4, 8]);
    assert_eq!(pairs(&module), None);
}
