use super::*;

impl MetalDevice {
    /// Validate once and reuse the frame scan while the resource set is fixed.
    /// Pass `&frame` to retain the recording after the template is dropped.
    /// Each call rechecks its handles against the current device generation.
    pub fn prepare<'a>(
        &'a mut self,
        frame: impl Into<std::borrow::Cow<'a, Frame>>,
    ) -> Result<CommandTemplate<'a, Self>, Refusal> {
        let frame = frame.into();
        let (_, _, _, scan) = self.check(&frame)?;
        CommandTemplate::checked(self, frame, move |device, id, frame| {
            device.submit_prepared(id, frame, Ok(&scan));
        })
    }

    /// Retain validation while leaving the device free for other submissions.
    /// Replay on this device and poll it for commits or refusals.
    pub fn prepare_detached<'a>(
        &self,
        frame: impl Into<std::borrow::Cow<'a, Frame>>,
    ) -> Result<PreparedCommands<'a, Self>, Refusal> {
        let frame = frame.into();
        let (_, _, _, scan) = self.check(&frame)?;
        let mut stamp = self.replay_state.stamp(self.generation());
        let bindings = Bindings::capture(self, &frame);
        PreparedCommands::checked(frame, move |device: &mut Self, id, frame| {
            let checked = stamp
                .check(&device.replay_state, device.generation(), || {
                    device.check(frame).map(|_| ())
                })
                .and_then(|()| bindings.check(device))
                .map(|()| &scan);
            device.submit_prepared(id, frame, checked);
        })
    }

    fn submit_prepared(
        &mut self,
        id: SubmissionId,
        frame: &Frame,
        checked: Result<&FrameScan, Refusal>,
    ) {
        let result = if self.lost {
            Err(Refusal {
                command_index: 0,
                reason: "device lost; fix: recover and rebuild resources".into(),
            })
        } else {
            checked.map(|scan| {
                (
                    self.table.unchanged(),
                    BTreeMap::new(),
                    BTreeMap::new(),
                    scan.clone(),
                )
            })
        };
        self.submit_checked(id, frame, result);
    }
}

// These validation inputs can change without a resource command. Only the
// screen size affects rate-map validation. Sparse writes need full coverage
// even when their texture and its generation are unchanged.
#[derive(Default)]
struct Bindings {
    screens: BTreeMap<u32, (u32, Option<Size>)>,
    writes: Vec<(u32, u32, Rect)>,
}

impl Bindings {
    fn capture(device: &MetalDevice, frame: &Frame) -> Self {
        let mut bindings = Self::default();
        for (i, command) in frame.commands.iter().enumerate() {
            let (texture, region) = match command {
                Command::BeginRenderPass(p) => {
                    bindings.screens.entry(p.pass).or_insert_with(|| {
                        (i as u32, device.rate_maps.get(&p.pass).map(|m| m.screen))
                    });
                    continue;
                }
                Command::WriteTexture(h, rect, ..) | Command::WriteTextureMip(h, rect, ..) => {
                    (h, rect.clone())
                }
                Command::CopyTexture {
                    target,
                    x,
                    y,
                    region,
                    ..
                } => (
                    target,
                    Rect {
                        x: *x,
                        y: *y,
                        ..*region
                    },
                ),
                _ => continue,
            };
            if let Some(Object::Texture(t)) =
                device.resources.get(&(Kind::Texture as u32, texture.index))
                && t.sparse.is_some()
            {
                bindings.writes.push((i as u32, texture.index, region));
            }
        }
        bindings
    }

    fn check(&self, device: &MetalDevice) -> Result<(), Refusal> {
        for (&pass, &(command_index, screen)) in &self.screens {
            if device.rate_maps.get(&pass).map(|m| m.screen) != screen {
                return Err(Refusal {
                    command_index,
                    reason: "Metal rate map changed; fix: prepare the pass again".into(),
                });
            }
        }
        for (command_index, index, region) in &self.writes {
            if !matches!(device.resources.get(&(Kind::Texture as u32, *index)),
                Some(Object::Texture(t)) if t.sparse.as_ref().is_some_and(|atlas| atlas.residency.covers(region)))
            {
                return Err(Refusal {
                    command_index: *command_index,
                    reason: "map all atlas tiles before writing".into(),
                });
            }
        }
        Ok(())
    }
}
