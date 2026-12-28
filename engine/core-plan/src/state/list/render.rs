//! A window row's render collects reads and panel facts within its remaining byte budget.
use super::*;

struct WindowReads<'a> {
    row_enclosing: &'a Cell<bool>,
    facts: Option<Rc<crate::tabs::Facts>>,
    left: usize,
    region: u32,
    style: Option<RowStyle>,
    section: Option<section::Slice<'a>>,
}

impl exact_core_regions::template::Sole for WindowReads<'_> {
    fn keeps(&self, p: &Plan, region: u32, needs_parent: bool) -> bool {
        !needs_parent
            && self.section.as_ref().is_some_and(|section| {
                List::section_rows(p, self.region, region).is_some_and(|card| section.takes(card))
            })
    }

    fn beside(&self, _: u32) -> bool {
        true
    }

    fn keeps_each(&self) -> bool {
        true
    }

    fn tracks_owned(&self) -> bool {
        true
    }

    fn row_style(&mut self, region: u32) -> Option<&mut Option<RowStyle>> {
        (self.region == region).then_some(&mut self.style)
    }

    fn entered_fill(&self) {
        // A fill can read a captured item directly from its caller's context.
        self.row_enclosing.set(true);
    }

    fn collects_panel_facts(&self) -> bool {
        true
    }

    fn panel_facts(&mut self, facts: Box<dyn Any>) {
        self.facts = Some(Rc::new(*facts.downcast().expect("window row panel facts")));
    }

    fn keeps_window(&self, _: u32) -> bool {
        false
    }
    fn selects_panels(&self) -> bool {
        false
    }

    fn begin(&mut self) {}
    fn charge_outer(&mut self, _: &Plan, bytes: usize) -> Result<(), Trap> {
        self.left = self
            .left
            .checked_sub(bytes)
            .ok_or_else(|| Trap::ValueTooLarge { pc: 0 }.at(ReadSite::Region(self.region)))?;
        Ok(())
    }
    fn release_outer(&mut self, bytes: usize) {
        self.left = self.left.saturating_add(bytes);
    }
    fn render(
        &mut self,
        _: &exact_core_regions::template::Forest,
        site: SoleSite,
        p: &Plan,
        scope: &mut dyn Scope,
        writes: &LocalWrites<Value>,
        live: &mut Instances<Value>,
    ) -> Result<(Vec<Node<Value>>, usize), Trap> {
        // A loop inside one of the section's rows is not one of the section's own.
        let mut section = self.section.take().expect("section rows");
        let card = List::section_rows(p, self.region, site.region).expect("section card");
        let rows = section.render(self, &site, card, p, scope, writes, live);
        self.section = Some(section);
        rows
    }
}

impl RowFacts {
    // A style that owns every read already keeps the full subscription set.
    pub(super) fn reads(&self) -> &BTreeSet<usize> {
        match &self.style {
            Some((_, style)) if self.reads.is_empty() => &style.reads,
            _ => &self.reads,
        }
    }

    pub(super) fn changed(
        &self,
        list: &List,
        index: usize,
        p: &Plan,
        scope: &mut dyn Scope,
        scratch: &mut exact_core_eval::Scratch,
        changed: &BTreeSet<usize>,
    ) -> bool {
        let Some((only, style)) = &self.style else {
            return !self.reads.is_disjoint(changed);
        };
        let mut dirty = self.reads().intersection(changed);
        let Some(&cell) = dirty.next() else {
            return false;
        };
        (!self.reads.is_empty() && (*only != cell || dirty.next().is_some()))
            || !list.with_row_inputs(p, scope, |scope| {
                style.unchanged(p, scope, scratch, &list.site, &list.row(index).item, index)
            })
    }
}

impl List {
    // A check can start reading the enclosing item even if its result stays equal.
    // Record that dependency on the staged list for as long as measurements survive.
    fn with_row_inputs<T>(
        &self,
        p: &Plan,
        scope: &mut dyn Scope,
        f: impl FnOnce(&mut dyn Scope) -> T,
    ) -> T {
        if self.site.frames.is_empty() || self.row_enclosing.get() {
            return f(scope);
        }
        window_inputs(
            &self.site.context,
            scope,
            &|read| {
                if let WindowRead::Prop(id) = read {
                    if self.site.context.component_prop(id).is_some()
                        || self.site.literal_argument(p, id)
                    {
                        return;
                    }
                }
                self.row_enclosing.set(true);
            },
            f,
        )
    }

    /// Whether a section that moved between two places, each an index and the length of its
    /// list, takes other margins. The first and the last section have their own.
    pub(super) fn changed_edge(&self, (a, old): (usize, usize), (b, new): (usize, usize)) -> bool {
        self.section_space.is_some_and(|space| {
            (a == 0) != (b == 0) || space.follows_end() && (a + 1 == old) != (b + 1 == new)
        })
    }

    /// Read the rows of a section's loops without building one.
    pub(super) fn read_rows(
        &self,
        i: usize,
        program: &rows::Program<'_>,
        p: &Plan,
        scope: &mut dyn Scope,
    ) -> Result<Option<section::Section>, Trap> {
        let previous = Instances::default();
        let Some(mut section) = self.slice(i, program, &previous) else {
            return Ok(None);
        };
        section.keys_only = true;
        let mut window = WindowReads {
            row_enclosing: &self.row_enclosing,
            facts: None,
            left: MAX_STRING,
            region: self.site.region,
            style: None,
            section: Some(section),
        };
        let row = exact_core_regions::template::Occurrence {
            plan: p,
            depth: self.site.depth,
            at: (self.site.region, &self.site.path, &self.site.context),
            previous: &previous,
            writes: &LocalWrites::new(),
            keyed: self.row(i),
            index: i,
            charged: 0,
        };
        let mut live = Instances::default();
        let hook = &mut Some(&mut window as &mut dyn exact_core_regions::template::Sole);
        (program.links.occurrence)(program.program, &row, scope, &mut live, hook)?;
        Ok(window.section.and_then(section::Slice::finish))
    }

    pub(super) fn render(
        &self,
        child: Child,
        program: &rows::Program<'_>,
        p: &Plan,
        scope: &mut dyn Scope,
        previous: &Instances<Value>,
        writes: &LocalWrites<Value>,
        live: &mut Instances<Value>,
        left: usize,
        #[cfg(exact_list_selection)] initial: Option<&core::cell::OnceCell<BTreeSet<usize>>>,
    ) -> Result<RenderedChild, Trap> {
        let mut window = WindowReads {
            row_enclosing: &self.row_enclosing,
            facts: None,
            left,
            region: self.site.region,
            style: None,
            section: match child {
                Child::Row(row) => self.slice(row, program, previous),
                Child::Space(..) => None,
            },
        };
        let (children, mut reads, bytes) = match child {
            Child::Space(..) => (vec![], Default::default(), 0),
            Child::Row(i) => {
                let row = exact_core_regions::template::Occurrence {
                    plan: p,
                    depth: self.site.depth,
                    at: (self.site.region, &self.site.path, &self.site.context),
                    previous,
                    writes,
                    keyed: self.row(i),
                    index: i,
                    charged: 0,
                };
                let result = self.with_row_inputs(p, scope, |scope| {
                    (program.links.occurrence)(
                        program.program,
                        &row,
                        scope,
                        live,
                        &mut Some(&mut window),
                    )
                });
                if let Some(style) = &window.style {
                    scope.reads().unwrap().extend(&style.reads);
                }
                let mut r = result?;
                if let Some(space) = self.section_space.filter(|space| space.places(i)) {
                    let section = r.nodes.first_mut().ok_or(Trap::Malformed { pc: 0 })?;
                    let ends = (i == 0, i + 1 == self.len());
                    space.place(
                        p,
                        section.declaration,
                        ends,
                        section.fields.iter_mut(),
                        &mut section.children,
                    );
                }
                #[cfg(exact_list_selection)]
                self.project_selection(p, scope, i, initial, &mut r.nodes, &mut r.reads)?;
                (r.nodes, r.reads, r.bytes)
            }
        };
        // Only inputs read exclusively by captured checks can bypass the subtree.
        let style = window.style.and_then(|style| {
            let cell = style.reads.difference(&reads).next().copied();
            if !reads.is_empty() {
                reads.extend(&style.reads);
            }
            cell.map(|cell| (cell, Rc::new(style)))
        });
        Ok(RenderedChild {
            node: nodes::view(self, child, children),
            section: window.section.and_then(section::Slice::finish),
            facts: RowFacts {
                style,
                reads,
                bytes,
                panels: window.facts,
            },
        })
    }
}
