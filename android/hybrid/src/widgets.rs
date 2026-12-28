//! The placed widgets as the answer of `placedWidgets(kind=…)` (LLP 1126.000 D15).
use crate::Session;
use exact_core_plan::host_facts::placed_widgets;

impl Session {
    /// Take the placed widgets of `kind`, as [`exact_plan_observe::placed_answer`] reads them, and
    /// say whether anything changed.
    pub fn place_widgets(
        &mut self,
        now_ms: u64,
        kind: &str,
        read_at: f64,
        names: &str,
        values: &str,
    ) -> bool {
        let changed = self.engine.try_update_host_facts(|facts| {
            let answer = facts.surfaces.entry(placed_widgets(kind)).or_default();
            *answer = exact_plan_observe::placed_answer(answer, read_at, names, values);
            Ok(())
        });
        let changed = changed == Ok(true);
        if changed {
            self.pump_loader(now_ms);
        }
        changed
    }
}

#[cfg(test)]
mod tests {
    use crate::{FixedMeasure, Session};
    use exact_engine_api::{SafeAreaInsets, Viewport};
    use exact_plan::Value;

    #[test]
    fn the_app_reads_its_placed_widgets_and_saves_the_rows_that_they_offer() {
        let source = r#"type Row = { id: string, title: string, description: string?, within: string? }
type Placement = { family: string, city: string? }
type Placed = { readAt: number?, placements: Placement[] }
component App:
  resource placed = placedWidgets(kind="forecast") as shape Placed
  derive rows = [Row(id="oslo", title="\"Oslo\"", description=none, within=some("no")), Row(id="", title="Nowhere", description=none, within=none), Row(id="oslo", title="Again", description=none, within=none)]
  view:
    text `${placed.placements.length} ${rows.length}`
"#;
        let plan = contract::compile(source).unwrap().encode();
        let viewport = Viewport {
            width: 390.,
            height: 844.,
            font: 16.,
        };
        let insets = SafeAreaInsets::default();
        let mut session = Session::boot(&plan, 1, viewport, insets, FixedMeasure).unwrap();
        let engine = &session.engine;
        let (ty, rows) = engine.answered_value("rows").unwrap();
        assert_eq!(
            exact_plan_observe::save_widget_value(engine.plan(), ty, rows).unwrap(),
            r#"[{"id":"oslo","title":"\"Oslo\"","within":"no"}]"#
        );
        let mut place = |kind: &str, at: f64, values: &str| {
            let changed = session.place_widgets(0, kind, at, "family\0city", values);
            let placed = session.engine.resource_by_name("placed").unwrap();
            (changed, placed.clone())
        };
        let answer = |at: f64, cities: &[Option<&str>]| {
            let cities = cities.iter().map(|city| {
                let city = city.map_or(Value::NONE, |city| Value::some(Value::str(city)));
                Value::record(vec![Value::str("systemSmall"), city])
            });
            Value::record(vec![
                Value::some(Value::Number(at)),
                Value::list(cities.collect()),
            ])
        };
        let two = "systemSmall\0oslo\0systemSmall\0";
        let read = answer(5., &[Some("oslo"), None]);
        assert_eq!(place("forecast", 5., two), (true, read.clone()));
        // The same widgets keep the time of their first read and wake nothing.
        // The first widget can be gone while a later one still shows the same.
        let turned = "systemSmall\0\0systemSmall\0oslo\0systemSmall\0";
        assert_eq!(place("forecast", 6., two), (false, read.clone()));
        assert_eq!(place("forecast", 6., turned), (false, read));
        assert_eq!(place("forecast", 7., ""), (true, answer(7., &[])));
    }
}
