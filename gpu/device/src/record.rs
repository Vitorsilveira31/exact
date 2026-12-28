//! Record pass bodies on CPU workers. Only the ordered result reaches the executor.
use crate::*;
use std::borrow::Cow;

impl From<Frame> for Cow<'_, Frame> {
    fn from(frame: Frame) -> Self {
        Self::Owned(frame)
    }
}

impl<'a> From<&'a Frame> for Cow<'a, Frame> {
    fn from(frame: &'a Frame) -> Self {
        Self::Borrowed(frame)
    }
}

/// Each callback owns one complete render or compute pass. Workers can borrow
/// scene data. Command indices and validation order follow the input order.
#[cfg(not(target_arch = "wasm32"))]
pub fn record_passes<T: Sync>(
    passes: &[T],
    workers: std::num::NonZeroUsize,
    record: impl Fn(&T, &mut Vec<Command>) + Sync,
) -> Result<Frame, Refusal> {
    let mut slots = vec![Vec::new(); passes.len()];
    let chunk = passes.len().div_ceil(workers.get()).max(1);
    let run = |inputs: &[T], outputs: &mut [Vec<Command>]| {
        for (input, out) in inputs.iter().zip(outputs) {
            record(input, out);
        }
    };
    if passes.len() <= chunk {
        run(passes, &mut slots);
    } else {
        std::thread::scope(|scope| {
            let mut batches = passes.chunks(chunk).zip(slots.chunks_mut(chunk));
            let (first, out) = batches.next().unwrap();
            let run = &run;
            for (inputs, outputs) in batches {
                scope.spawn(move || run(inputs, outputs));
            }
            run(first, out);
        });
    }
    let mut commands = Vec::with_capacity(slots.iter().map(Vec::len).sum());
    for mut pass in slots {
        use Command::*;
        let valid = matches!(
            (pass.first(), pass.last()),
            (Some(BeginRenderPass(_)), Some(EndRenderPass))
                | (Some(BeginComputePass(_)), Some(EndComputePass))
        );
        if !valid
            || pass[1..pass.len() - 1].iter().any(|c| {
                matches!(
                    c,
                    BeginRenderPass(_) | EndRenderPass | BeginComputePass(_) | EndComputePass
                )
            })
        {
            return Err(Refusal {
                command_index: commands.len() as u32,
                reason: "record exactly one complete pass per worker output".into(),
            });
        }
        commands.append(&mut pass);
    }
    Ok(Frame {
        commands,
        bytes: Vec::new(),
    })
}

/// Validation state for one native executor. New handles cannot replace live
/// or retired indices. Only destruction and changes to registration invalidate
/// retained bindings within a generation.
#[derive(Default)]
pub struct ReplayState {
    owner: std::sync::Arc<()>,
    revision: u64,
}

pub struct ReplayStamp {
    owner: std::sync::Arc<()>,
    generation: u32,
    revision: u64,
}

impl ReplayState {
    pub fn invalidate(&mut self) {
        if let Some(next) = self.revision.checked_add(1) {
            self.revision = next;
        } else {
            *self = Self::default();
        }
    }

    pub fn stamp(&self, generation: u32) -> ReplayStamp {
        ReplayStamp {
            owner: self.owner.clone(),
            generation,
            revision: self.revision,
        }
    }
}

impl ReplayStamp {
    /// A foreign device can have identical handle numbers and generation.
    /// Keeping the allocation alive also prevents address reuse after drop.
    pub fn check(
        &mut self,
        state: &ReplayState,
        generation: u32,
        validate: impl FnOnce() -> Result<(), Refusal>,
    ) -> Result<(), Refusal> {
        if self.generation != generation || !std::sync::Arc::ptr_eq(&self.owner, &state.owner) {
            return Err(Refusal {
                command_index: 0,
                reason: "prepared commands belong to another device or generation; fix: prepare again on this device".into(),
            });
        }
        if self.revision != state.revision {
            validate()?;
            self.revision = state.revision;
        }
        Ok(())
    }
}

/// A recording that can outlive the borrow of its executor. Poll the executor
/// for each submission's replies, including refusals after invalidation.
pub struct PreparedCommands<'a, D> {
    frame: Cow<'a, Frame>,
    submit: Box<ReplayFn<D>>,
}
type ReplayFn<D> = dyn FnMut(&mut D, SubmissionId, &Frame);

impl<'a, D: Device> PreparedCommands<'a, D> {
    /// Executor hook. The callback must verify the device and its validation
    /// state before submitting through the normal retirement path.
    pub fn checked(
        frame: impl Into<Cow<'a, Frame>>,
        submit: impl FnMut(&mut D, SubmissionId, &Frame) + 'static,
    ) -> Result<Self, Refusal> {
        let frame = frame.into();
        for (i, c) in frame.commands.iter().enumerate() {
            if create_key(c).is_some()
                || matches!(c, Command::Destroy(..) | Command::Present { .. })
            {
                return Err(Refusal {
                    command_index: i as u32,
                    reason: "record resource changes and presentation outside the template".into(),
                });
            }
        }
        Ok(Self {
            frame,
            submit: Box::new(submit),
        })
    }
    pub fn replay(&mut self, device: &mut D, id: SubmissionId) {
        (self.submit)(device, id, &self.frame);
    }
    pub fn into_frame(self) -> Frame {
        self.frame.into_owned()
    }
}

/// Immutable work on retained resources with an exclusive device borrow.
pub struct CommandTemplate<'a, D> {
    device: &'a mut D,
    prepared: PreparedCommands<'a, D>,
}

impl<'a, D: Device> CommandTemplate<'a, D> {
    /// Executor hook. Call after backend validation. The callback must still
    /// check device loss and use the normal submission and retirement paths.
    pub fn checked(
        device: &'a mut D,
        frame: impl Into<Cow<'a, Frame>>,
        submit: impl Fn(&mut D, SubmissionId, &Frame) + 'static,
    ) -> Result<Self, Refusal> {
        Ok(Self {
            device,
            prepared: PreparedCommands::checked(frame, submit)?,
        })
    }
    pub fn replay(&mut self, id: SubmissionId) {
        self.prepared.replay(self.device, id);
    }
    pub fn poll(&mut self) -> Vec<Reply> {
        self.device.poll()
    }
    /// Returns the original owned frame or clones a borrowed one. To reuse a
    /// borrowed recording without copying, drop the template and bind it again.
    pub fn into_frame(self) -> Frame {
        self.prepared.into_frame()
    }
}
