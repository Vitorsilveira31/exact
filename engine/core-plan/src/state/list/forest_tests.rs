use super::*;
use exact_core::table_work::TableWork;

pub(super) fn registry(previous: &Registry, work: &TableWork) -> Registry {
    let mut next = Registry::default();
    for (key, window) in previous.mounted.iter() {
        next.mounted.put(key, window.clone());
        work.count(|count| count.port_registry_entries += 1);
    }
    for (path, id) in previous.paths.iter() {
        next.paths.insert(Rc::from(&**path), *id);
        work.count(|count| count.port_registry_entries += 1);
    }
    next
}

pub(super) fn subscribers(previous: &Directory<()>, work: &TableWork) -> Directory<()> {
    let mut next = Directory::default();
    for (key, ()) in previous.iter() {
        next.put(key, ());
        work.count(|count| count.port_subscriber_entries += 1);
    }
    next
}

impl<const DATA: bool, const SELECT: u32> crate::state::Session<DATA, SELECT> {
    /// Seed: whole renders preview every row of a window under tabs.
    pub(crate) fn preview_window_panels(&mut self) {
        let region = self.state.as_mut().unwrap().region.as_mut().unwrap();
        let payload = region.program.downcast_mut::<Payload>().unwrap();
        payload.windows.preview_panels = true;
    }

    /// Seed: the windows' selection runs again on no cell it read.
    pub(crate) fn forget_selection_cells(&mut self) {
        let region = self.state.as_mut().unwrap().region.as_mut().unwrap();
        let payload = region.program.downcast_mut::<Payload>().unwrap();
        payload.windows.forget_cells = true;
    }

    /// The window rows whole renders have previewed for the selection.
    pub(crate) fn window_previews(&self) -> usize {
        let region = self.state.as_ref().unwrap().region.as_ref().unwrap();
        let payload = region.program.downcast_ref::<Payload>().unwrap();
        payload.windows.previewed.get()
    }
}

impl Windows {
    pub(in crate::state) fn charges(&self) -> (usize, usize) {
        (self.budget.outer, self.budget.windows)
    }

    pub(in crate::state::list) fn index_entries(
        &self,
        id: SlotId,
        cell: usize,
    ) -> ([*const (); 2], Directory<()>) {
        let window = self.registry.mounted.get(slot_key(id)).unwrap();
        let path = self.registry.paths.get_key_value(&*window.list.site.node);
        let entries = [
            core::ptr::from_ref(window).cast(),
            Rc::as_ptr(path.unwrap().0).cast(),
        ];
        (entries, self.readers[cell].clone())
    }
}

#[test]
fn window_readers_reserve_field_cells_only_for_record_resources() {
    for (shape, subject) in [("Catalog", "stock.items"), ("Product[]", "stock")] {
        let p = contract::compile(&format!(
            r#"type Product = {{
  id: number,
}}
type Catalog = {{
  items: Product[],
}}
component App:
  state shown = true
  resource stock = read() as shape {shape}
  view:
    column:
      if shown:
        list virtualized=true height=100:
          for product in {subject} key=product.id:
            text product.id.toString() testId="product" height=20
"#
        ))
        .unwrap();
        let mut s = crate::boot(&p, 1, Constraints::new(120 * 64, 120 * 64)).unwrap();
        let items = Value::list(vec![Value::record(vec![Value::Number(1.)])]);
        let value = if shape == "Catalog" {
            Value::record(vec![items])
        } else {
            let state = s.state.as_ref().unwrap();
            let windows = state.region.as_ref().unwrap().windows().unwrap();
            assert_eq!(windows.readers.len(), state.graph.clock_source() + 1);
            items
        };
        s.overlay_resources(vec![(0, value)]).unwrap();
        assert!(s.target("product").is_some());
    }
}
