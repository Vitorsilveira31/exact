use super::*;

#[cfg(not(exact_core_no_std))]
impl builder::PlanBuilder {
    /// Mark a local failure read before it becomes an ordinary slot load.
    /// A boolean `failed` test alone needs no HTTP body decoder.
    pub fn read_failure_payload(&mut self, id: MutationsId, slot: SlotsId) {
        let name = self.plan.str(self.plan.mutation(id).name);
        let name = self.str(&format!("@failure:{name}"));
        self.plan.slots[slot.0 as usize].name = name;
    }
}

impl Plan {
    /// Whether a repeated mutation has a reader of its failure record.
    pub fn reads_local_failure(&self) -> bool {
        (0..self.mutations.len()).any(|i| {
            self.mutation_status(i)
                .is_some_and(|[_, slot]| self.str(self.slot(slot).name).starts_with("@failure:"))
        })
    }

    /// Repeated declarations reserve the next two local slots for their status.
    pub fn mutation_status(&self, index: usize) -> Option<[SlotsId; 2]> {
        let id = self.mutations[index].slot.0;
        let pending = self.slots.get(id as usize + 1)?;
        self.str(pending.name)
            .starts_with("@pending:")
            .then_some([SlotsId(id + 1), SlotsId(id + 2)])
    }

    /// Check the local status slots before admitting a repeated owner. Reject
    /// cycles in decoded arm chains before following them at run time.
    pub(crate) fn valid_mutation_owner(&self, index: usize, mut owner: Option<ArmsId>) -> bool {
        let status = self.mutation_status(index);
        if let Some([p, f]) = status {
            let Some(failure) = self.slots.get(f.0 as usize) else {
                return false;
            };
            let name = self.str(self.mutations[index].name);
            if self.str(self.slot(p).name).strip_prefix("@pending:") != Some(name)
                || !matches!(self.str(failure.name).split_once(':'), Some(("@failure" | "@failed", n)) if n == name)
                || owner.is_none()
                || self.slot(p).owner != owner
                || failure.owner != owner
                || !self.valid_pending_slot(index, self.type_(self.slot(p).ty))
                || self.type_(failure.ty).kind != TypeKind::Option
                || !self
                    .type_(failure.ty)
                    .elem
                    .is_some_and(|ty| self.is_failure_record(ty))
            {
                return false;
            }
        }
        for _ in 0..=MAX_SITE_DEPTH {
            let Some(id) = owner else { break };
            let parent = self.arm(id).region;
            let region = self.region(parent);
            if (region.kind == RegionKind::Each && status.is_none())
                || self.is_component_region(parent)
            {
                return false;
            }
            owner = region.arm;
        }
        owner.is_none()
    }

    /// A keyed mutation keeps the keys of its outstanding sends, any other a flag.
    fn valid_pending_slot(&self, index: usize, ty: &TypesRow) -> bool {
        match self.send_key_type(MutationsId(index as u32)) {
            Some(key) => ty.kind == TypeKind::List && ty.elem == Some(key),
            None => ty.kind == TypeKind::Bool,
        }
    }

    /// Text fields in the value published by resource and mutation failures.
    pub const FAILURE_FIELDS: [&str; 3] = ["code", "message", "reason"];

    /// Whether the declared type matches every field of the built-in failure record.
    pub fn is_failure_record(&self, id: TypesId) -> bool {
        let failure = self.type_(id);
        self.failure_shape(failure, true) && self.str(failure.name) == "Failure"
    }

    fn failure_shape(&self, ty: &TypesRow, require_plain_text: bool) -> bool {
        ty.kind == TypeKind::Record
            && ty.fields.len as usize == Self::FAILURE_FIELDS.len()
            && ty
                .fields
                .iter()
                .zip(Self::FAILURE_FIELDS)
                .all(|(id, name)| {
                    let field = self.field(id);
                    let ty = self.type_(field.ty);
                    self.str(field.name) == name
                        && ty.kind == TypeKind::String
                        && (!require_plain_text || ty.fields.is_empty())
                })
    }

    /// Whether a parallel mutation follows its sends by a local key.
    pub fn has_send_keys(&self) -> bool {
        #[cfg(exact_send_keys)]
        return !self.send_keys.is_empty();
        #[cfg(not(exact_send_keys))]
        false
    }

    /// The scalar type shared by sends, pending reads and the optional failure parameter.
    pub fn send_key_type(&self, mutation: MutationsId) -> Option<TypesId> {
        #[cfg(exact_send_keys)]
        return self
            .send_keys
            .binary_search_by_key(&mutation, |row| row.mutation)
            .ok()
            .map(|i| self.send_keys[i].ty);
        #[cfg(not(exact_send_keys))]
        {
            let _ = mutation;
            None
        }
    }

    #[cfg(exact_send_keys)]
    pub(crate) fn validate_send_keys_in(
        &self,
        code: &mut code_pool::CodeReader<'_>,
    ) -> Result<(), PlanError> {
        let mut previous = None;
        for (i, row) in self.send_keys.iter().enumerate() {
            let bad = |field| PlanError::BadReference {
                table: "send_keys",
                row: i as u32,
                field,
            };
            let mutation = self.mutation(row.mutation);
            if previous >= Some(row.mutation) || mutation.mode != MutationMode::Parallel {
                return Err(bad("mutation"));
            }
            let ty = self.type_(row.ty);
            if !matches!(
                ty.kind,
                TypeKind::Bool | TypeKind::Number | TypeKind::String
            ) || ty.elem.is_some()
                || !ty.fields.is_empty()
            {
                return Err(bad("ty"));
            }
            previous = Some(row.mutation);
        }
        if self.send_keys.is_empty() {
            return Ok(());
        }
        let mut checked = Ok(());
        self.each_step_body(&mut |body| {
            if checked.is_ok() {
                checked = self.check_keys(code, body, None);
            }
        });
        checked?;
        // Only an action body knows the types of its parameters.
        for action in self.actions.iter() {
            self.check_keys(code, action.body, Some(action.params))?;
        }
        Ok(())
    }

    /// Refuse a key that its last instruction shows to be of another type. The
    /// engine checks the value of a key that comes from a row, a field or a call.
    #[cfg(exact_send_keys)]
    fn check_keys(
        &self,
        code: &mut code_pool::CodeReader<'_>,
        body: Code,
        params: Option<ParamsRange>,
    ) -> Result<(), PlanError> {
        use Opcode as Op;
        use TypeKind::*;
        let bad = |row: usize, field| PlanError::BadReference {
            table: "send_keys",
            row: row as u32,
            field,
        };
        let bytes = code.get(body).ok_or(bad(0, "mutation"))?;
        let mut key = None;
        for step in bytecode::instructions(bytes.as_slice()).flatten() {
            let id = step.args[0] as usize;
            if let (Op::SendKey | Op::PendingKey, Some(found)) = (step.op, key) {
                let mutation = MutationsId(id as u32);
                let row = self
                    .send_keys
                    .partition_point(|row| row.mutation < mutation);
                let ty = self.send_key_type(mutation).ok_or(bad(row, "mutation"))?;
                if self.type_(ty).kind != found {
                    return Err(bad(row, "key"));
                }
            }
            let declared = |ty| Some(self.type_(ty).kind);
            key = match step.op {
                Op::Str | Op::Concat => Some(String),
                Op::Number | Op::LoadIndex | Op::Neg => Some(Number),
                Op::Add | Op::Sub | Op::Mul | Op::Div | Op::Rem => Some(Number),
                Op::Bool | Op::Not | Op::Eq | Op::Ne => Some(Bool),
                Op::Lt | Op::Le | Op::Gt | Op::Ge => Some(Bool),
                Op::PendingKey | Op::PendingMutation | Op::FailedMutation => Some(Bool),
                Op::Unit => Some(Unit),
                Op::None | Op::Some => Some(Option),
                Op::List => Some(List),
                Op::Record => Some(Record),
                Op::LoadSlot => declared(self.slots[id].ty),
                Op::LoadDerive => declared(self.derives[id].ty),
                Op::LoadResource => declared(self.resources[id].ty),
                Op::LoadParam => params
                    .and_then(|p| p.iter().nth(id))
                    .and_then(|p| declared(self.param(p).ty)),
                _ => None,
            };
        }
        Ok(())
    }

    /// The private action for an accepted failure (LLP 1172.013 E11).
    pub fn failure_action(&self, index: usize) -> Option<ActionsId> {
        let start = self
            .mutation_failures
            .partition_point(|row| (row.mutation.0 as usize) < index);
        let row = self.mutation_failures.get(start)?;
        let failed = row.mutation.0 as usize == index && !self.is_reply_row(row);
        failed.then_some(row.action)
    }

    /// Whether an action receives a failure. A plan can name only actions that take replies.
    pub fn handles_failures(&self) -> bool {
        self.mutation_failures
            .iter()
            .any(|row| !self.is_reply_row(row))
    }

    fn is_reply_row(&self, row: &MutationFailuresRow) -> bool {
        self.receives_replies(row.mutation.0 as usize)
            && self.mutation(row.mutation).then == Some(row.action)
    }

    /// Whether each reply runs `then` with that reply. It must for a `parallel` mutation,
    /// whose slot can skip one.
    pub fn receives_replies(&self, index: usize) -> bool {
        let row = &self.mutations[index];
        row.then
            .is_some_and(|id| row.mode == MutationMode::Parallel || self.action(id).params.len != 0)
    }

    pub(crate) fn validate_mutation_failures(&self) -> Result<(), PlanError> {
        let mut previous = None;
        let mut answers = 0;
        for (i, row) in self.mutation_failures.iter().enumerate() {
            let bad = |field| PlanError::BadReference {
                table: "mutation_failures",
                row: i as u32,
                field,
            };
            let index = row.mutation.0;
            let last = self
                .mutation_failures
                .get(i + 1)
                .is_none_or(|next| next.mutation.0 != index);
            let receives = self.receives_replies(index as usize);
            if previous.is_some_and(|id| id > index || id == index && !(last && receives)) {
                return Err(bad("mutation"));
            }
            let answer = self.is_reply_row(row);
            // Two rows, also without a failure action: an engine that delivers no replies
            // refuses the second, where it could take a lone one for a failure's.
            if receives && last {
                if !answer || previous != Some(index) {
                    return Err(bad("action"));
                }
                answers += 1;
            }
            previous = Some(index);
            let params = self.action(row.action).params;
            if params.len != 1
                && !(params.len == 2
                    && self.send_key_type(row.mutation)
                        == Some(self.param(ParamsId(params.start + 1)).ty))
            {
                return Err(bad("action"));
            }
            let ty = self.param(ParamsId(params.start)).ty;
            let accepts = if answer {
                ty == self.mutation(row.mutation).ty
            } else {
                self.failure_shape(self.type_(ty), false)
            };
            if !accepts {
                return Err(bad("action"));
            }
        }
        let receivers = (0..self.mutations.len()).filter(|&i| self.receives_replies(i));
        if receivers.count() != answers {
            return Err(PlanError::BadReference {
                table: "mutations",
                row: 0,
                field: "then",
            });
        }
        Ok(())
    }
}
