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

/// Immutable work on retained resources. The exclusive borrow prevents
/// replacement of any validated binding or device generation between replays.
pub struct CommandTemplate<'a, D> {
    device: &'a mut D,
    frame: Cow<'a, Frame>,
    submit: Box<ReplayFn<D>>,
}
type ReplayFn<D> = dyn Fn(&mut D, SubmissionId, &Frame);

impl<'a, D: Device> CommandTemplate<'a, D> {
    /// Executor hook. Call after backend validation. The callback must still
    /// check device loss and use the normal submission and retirement paths.
    pub fn checked(
        device: &'a mut D,
        frame: impl Into<Cow<'a, Frame>>,
        submit: impl Fn(&mut D, SubmissionId, &Frame) + 'static,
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
            device,
            frame,
            submit: Box::new(submit),
        })
    }
    pub fn replay(&mut self, id: SubmissionId) {
        (self.submit)(self.device, id, &self.frame);
    }
    pub fn poll(&mut self) -> Vec<Reply> {
        self.device.poll()
    }
    /// Returns the original owned frame or clones a borrowed one. To reuse a
    /// borrowed recording without copying, drop the template and bind it again.
    pub fn into_frame(self) -> Frame {
        self.frame.into_owned()
    }
}
