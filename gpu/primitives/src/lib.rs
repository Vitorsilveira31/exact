//! Persistent compute plans for word-addressed storage buffers.
//! Create a plan once, record setup once per device generation, then dispatch
//! whenever the input changes. Compaction counts and scratch data stay on the GPU.
#![forbid(unsafe_code)]
use exact_gpu_device::*;
mod bindings;
mod heap;
mod table;
pub use bindings::Prepared;
pub use heap::TextureHeap;
pub use table::TextureTable;

/// Offsets and stride are in u32 words. The selected field is relative to each record.
#[derive(Clone, Copy, Debug)]
pub struct Records {
    pub start: u32,
    pub stride: u32,
    pub field: u32,
    pub count: u32,
}

impl Records {
    pub fn words(count: u32) -> Self {
        Self {
            start: 0,
            stride: 1,
            field: 0,
            count,
        }
    }
}

#[derive(Clone, Copy, Debug)]
pub enum Reduction {
    /// Wrapping addition. Empty input yields zero.
    Sum = 0,
    /// Empty input yields u32::MAX.
    Min = 1,
    /// Empty input yields zero.
    Max = 2,
}

#[derive(Clone, Copy, Debug)]
pub enum Operation {
    /// Reduce the selected field to one word using the device's granted capabilities.
    Reduce {
        reduction: Reduction,
        granted: Capabilities,
    },
    /// Wrapping sum of all preceding fields.
    Exclusive,
    /// Wrapping sum through the current field.
    Inclusive,
    /// Copy whole records with a nonzero field in input order. Write the
    /// number copied to a separate word in the destination buffer.
    Compact { count_word: u32 },
    /// Stable ascending order by the low 1..=32 bits of the selected field.
    RadixSort { bits: u32 },
}

/// The scratch layout and low-bit ordering are identical across strategies.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum RadixStrategy {
    /// Propagate block offsets before scatter and carry record indices.
    #[default]
    Retained,
    /// Sum each block's ancestor offsets during scatter.
    AncestorReads,
    /// Carry the keys themselves. Requires one-word records.
    DirectKeys,
}

/// Bake each needed module once and select its registered handle at setup.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kernel {
    Scan,
    RadixAncestors,
    RadixDirectKeys,
    Tree,
    Subgroup,
}

impl Kernel {
    pub fn requires(self) -> Capabilities {
        if self == Self::Subgroup {
            Capabilities::COMPUTE_SUBGROUPS
        } else {
            Capabilities(0)
        }
    }

    #[cfg(not(exact_baked_shaders))]
    pub fn wgsl(self) -> &'static str {
        macro_rules! scan {
            ($ancestors:literal, $direct:literal) => {
                concat!(
                    "const ANCESTOR_READS = ",
                    $ancestors,
                    ";\n",
                    "const DIRECT_KEYS = ",
                    $direct,
                    ";\n",
                    include_str!("common.wgsl"),
                    include_str!("radix.wgsl"),
                    include_str!("scan.wgsl")
                )
            };
        }
        match self {
            Self::Scan => scan!(false, false),
            Self::RadixAncestors => scan!(true, false),
            Self::RadixDirectKeys => scan!(false, true),
            Self::Tree => concat!(
                include_str!("common.wgsl"),
                include_str!("tree.wgsl"),
                include_str!("reduce.wgsl")
            ),
            Self::Subgroup => concat!(
                include_str!("common.wgsl"),
                include_str!("subgroup.wgsl"),
                include_str!("reduce.wgsl")
            ),
        }
    }
}

const LANES: u32 = 128;

#[derive(Clone, Copy)]
struct Level {
    length: u32,
    base: u32,
    parent: u32,
}

struct Step {
    params: [u32; 12],
    groups: u32,
}

pub struct Plan {
    kernel: Kernel,
    input_words: u32,
    output_words: u32,
    scratch_words: u32,
    steps: Vec<Step>,
}

impl Plan {
    /// The destination starts at output_word. Even empty arrays need a
    /// four-byte binding. The returned sizes include all leading offsets.
    /// Sorts use the default strategy.
    pub fn new(records: Records, op: Operation, output_word: u32) -> Result<Self, &'static str> {
        Self::build(records, op, output_word, RadixStrategy::default())
    }

    /// Stable ascending sort by the low 1..=32 bits of the selected field.
    /// Bake the shader returned by `plan.kernel()` for the chosen strategy.
    pub fn radix_sort(
        records: Records,
        bits: u32,
        output_word: u32,
        strategy: RadixStrategy,
    ) -> Result<Self, &'static str> {
        Self::build(
            records,
            Operation::RadixSort { bits },
            output_word,
            strategy,
        )
    }

    fn build(
        records: Records,
        op: Operation,
        output_word: u32,
        strategy: RadixStrategy,
    ) -> Result<Self, &'static str> {
        let Records {
            start,
            stride,
            field,
            count,
        } = records;
        if field >= stride {
            return Err("select a field inside each record");
        }
        let words = count
            .checked_mul(stride)
            .ok_or("record span overflows u32")?;
        let input_words = start
            .checked_add(words)
            .ok_or("source end overflows u32")?
            .max(1);
        let (operation, argument, width) = match op {
            Operation::Reduce { reduction, .. } => (reduction as u32, 0, 1),
            Operation::RadixSort { bits } if (1..=32).contains(&bits) => (3, 0, words),
            Operation::RadixSort { .. } => return Err("select 1 to 32 radix bits"),
            Operation::Exclusive => (0, 0, count),
            Operation::Inclusive => (1, 0, count),
            Operation::Compact { count_word } => (2, count_word, words),
        };
        let end = output_word
            .checked_add(width)
            .ok_or("destination end overflows u32")?;
        let mut output_words = end.max(1);
        if let Operation::Compact { count_word } = op {
            if (output_word..end).contains(&count_word) {
                return Err("move the count outside the compacted records");
            }
            output_words = output_words.max(
                count_word
                    .checked_add(1)
                    .ok_or("count offset overflows u32")?,
            );
        }

        let kernel = match op {
            Operation::Reduce { granted, .. } if granted.has(Capability::ComputeSubgroups) => {
                Kernel::Subgroup
            }
            Operation::Reduce { .. } => Kernel::Tree,
            Operation::RadixSort { .. } => match strategy {
                RadixStrategy::Retained => Kernel::Scan,
                RadixStrategy::AncestorReads => Kernel::RadixAncestors,
                RadixStrategy::DirectKeys if stride == 1 => Kernel::RadixDirectKeys,
                RadixStrategy::DirectKeys => return Err("use one-word records for direct keys"),
            },
            _ => Kernel::Scan,
        };
        let reduction = matches!(op, Operation::Reduce { .. });
        // Each level writes one total per block into the following level.
        // Only scans need space for the first level's per-record ranks.
        let mut levels = Vec::new();
        let mut base = 0u32;
        let mut length = count;
        loop {
            let parent = if levels.is_empty() && (reduction || count <= LANES) {
                0
            } else {
                base.checked_add(length.max(1))
                    .ok_or("scan hierarchy overflows u32")?
            };
            levels.push(Level {
                length,
                base,
                parent,
            });
            base = parent;
            if length <= LANES {
                break;
            }
            length = length.div_ceil(LANES);
        }
        let total = base;
        let mut steps = vec![];
        let mut push = |operation, argument, stage, level: Level| {
            let Level {
                length,
                base,
                parent,
            } = level;
            // Matches Params in common.wgsl. Empty compactions and reductions
            // still dispatch one block to publish their count or identity.
            steps.push(Step {
                groups: length.div_ceil(LANES).max(1),
                params: [
                    count,
                    start,
                    stride,
                    field,
                    output_word,
                    operation,
                    argument,
                    stage,
                    length,
                    base,
                    parent,
                    total,
                ],
            });
        };
        let scratch_words = if !reduction {
            let (passes, items) = match op {
                Operation::RadixSort { bits } => (
                    bits,
                    count.checked_mul(2).ok_or("radix items overflow u32")?,
                ),
                _ => (1, 0),
            };
            for bit in 0..passes {
                // The last radix pass writes records to the destination.
                let mode = if operation == 3 && bit + 1 == passes {
                    4
                } else {
                    operation
                };
                for &level in &levels {
                    push(mode, argument + bit, 0, level);
                }
                // Scatter adds the block offset directly to the local rank.
                // Only intermediate levels need a separate downward pass.
                if strategy != RadixStrategy::AncestorReads {
                    for &level in levels[1..].iter().rev().skip(1) {
                        push(mode, argument + bit, 1, level);
                    }
                }
                if count > LANES {
                    push(mode, argument + bit, 2, levels[0]);
                }
            }
            total
                .checked_add(1)
                .and_then(|n| n.checked_add(items))
                .ok_or("scratch span overflows u32")?
        } else {
            for (i, &level) in levels.iter().enumerate() {
                push(operation, 0, u32::from(i != 0), level);
            }
            total.max(1)
        };
        Ok(Self {
            kernel,
            input_words,
            output_words,
            scratch_words,
            steps,
        })
    }

    pub fn input_bytes(&self) -> u64 {
        u64::from(self.input_words) * 4
    }
    pub fn output_bytes(&self) -> u64 {
        u64::from(self.output_words) * 4
    }
    pub fn scratch_bytes(&self) -> u64 {
        u64::from(self.scratch_words) * 4
    }
    pub fn dispatches(&self) -> usize {
        self.steps.len()
    }

    pub fn kernel(&self) -> Kernel {
        self.kernel
    }
}
