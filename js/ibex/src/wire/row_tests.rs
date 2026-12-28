use super::super::encode_js_reply_to_plan_bytes;
use super::*;
use exact_js_value::RecordFields;
use ibex_vm::object::get_prop_result;
use std::sync::Arc;

struct Realm {
    vm: Vm,
    exports: usize,
    rows: Rows,
}

impl Realm {
    fn new(source: &str) -> Self {
        let ibc = ibex_compile::compile_module_with_exports(source, &Default::default()).unwrap();
        let mut vm = Vm::new(ibex_vm::VmConfig::default()).unwrap();
        vm.lockdown_intrinsics();
        let exports = vm.run_module(ibc).unwrap();
        let exports = vm.push_root(exports);
        let rows = Rows::new(&mut vm);
        Self { vm, exports, rows }
    }

    /// Answer `source` with what the export `name` returns, check the reply against one that
    /// reuses nothing, and return how many elements were copied.
    fn copied(&mut self, source: &str, name: &str, shape: &Shape) -> usize {
        let val = self.call(name);
        let root = self.vm.push_root(val);
        let bytes = self.rows.encode(&mut self.vm, source, val, shape, 1 << 20);
        let val = self.vm.root_at(root);
        let plain = encode_js_reply_to_plan_bytes(
            &mut self.vm,
            val,
            Some(shape),
            1 << 20,
            #[cfg(debug_assertions)]
            None,
        );
        self.vm.pop_roots(root);
        assert_eq!(bytes.unwrap(), plain.unwrap(), "{name}");
        self.rows.copied
    }

    fn call(&mut self, name: &str) -> JsValue {
        let atom = self.vm.roots.atoms.intern(name);
        let exports = self.vm.root_at(self.exports);
        let callee = get_prop_result(&mut self.vm, exports, atom, None).unwrap();
        self.vm.call_value(callee, JsValue::UNDEFINED, &[]).unwrap()
    }
}

fn list(item: Shape) -> Shape {
    Shape::List(Arc::new(item))
}

fn record<const N: usize>(fields: [(&str, Shape); N]) -> Shape {
    Shape::Record(RecordFields::new(
        fields.map(|(name, shape)| (name.to_owned(), shape)),
    ))
}

fn row() -> Shape {
    record([
        ("id", Shape::String),
        ("n", Shape::Number),
        ("note", Shape::Option(Arc::new(Shape::String))),
        ("tags", list(Shape::Number)),
    ])
}

const ROW: &str = r#"
    const row = (id, n) => Object.freeze({ id: "row " + id, n, tags: Object.freeze([n, 2]) });
    let rows = Array.from({ length: 40 }, (_, i) => row(i, i));
"#;

#[test]
fn seeded_unchanged_rows_are_copied_wherever_they_move() {
    let mut realm = Realm::new(&format!(
        r#"{ROW}
        const make = () => Array.from({{ length: 40 }}, (_, i) => row(i, i));
        export function renew() {{ rows = make(); return rows; }}
        export const all = () => rows;
        export const first = () => rows[0];
        export function change() {{ rows = rows.with(7, row(7, -1)); return rows; }}
        export function insert() {{ rows = [row(99, 9), ...rows]; return rows; }}
        export function reverse() {{ rows = rows.toReversed(); return rows; }}
        export function collect() {{
            let junk;
            for (let i = 0; i < 300000; i++) junk = {{ i, junk: [i] }};
            return rows;
        }}
        const collector = {{ id: "", tags: [], get n() {{ collect(); return 1; }} }};
        export const during = () => [...rows.slice(0, 20), collector, ...rows.slice(20)];
        export const empty = () => [];
    "#
    ));
    let shape = list(row());
    let mut moved = false;
    for (name, copied) in [
        ("all", 0),
        // Rows that come back are examined, and copied from then on.
        ("all", 0),
        ("all", 40),
        ("change", 39),
        ("insert", 39),
        ("reverse", 40),
        ("collect", 41),
        ("empty", 0),
        ("renew", 0),
        ("all", 0),
        // The getter between the rows makes the collector move the later ones.
        ("during", 40),
    ] {
        let before = realm.call("first").as_ptr();
        assert_eq!(realm.copied("rows", name, &shape), copied, "{name}");
        // The collector has to move a row for `collect` to test anything.
        moved |= name == "collect" && realm.call("first").as_ptr() != before;
    }
    assert!(moved);
    // Each source has its own last reply, and an equal type built apart shares no rows.
    for copied in [0, 0, 40] {
        assert_eq!(realm.copied("other", "all", &shape), copied);
    }
    assert_eq!(realm.copied("other", "all", &list(row())), 0);
}

#[test]
fn seeded_an_element_that_can_change_is_read_again() {
    // Each export returns one element whose encoding `n` changes.
    let mut realm = Realm::new(
        r#"
        let n = 0;
        export const bump = () => ++n;
        const id = "row", tags = Object.freeze([1]);
        const open = { id, n: 0, tags };
        export function unfrozen() { open.n = n; return [open]; }
        const inner = [0];
        const shallow = Object.freeze({ id, n: 1, tags: inner });
        export function nested() { inner[0] = n; return [shallow]; }
        const getter = Object.freeze({ id, get n() { return n; }, tags });
        export const accessor = () => [getter];
        const proxied = new Proxy({ id, n: 1 }, { get: (t, key) => key === "tags" ? [n] : t[key] });
        Object.freeze(proxied);
        export const proxy = () => [proxied];
        const proto = {};
        const child = Object.freeze(Object.assign(Object.create(proto), { id, n: 1, tags }));
        export function inherited() { if (n) proto.note = "note " + n; return [child]; }
        const items = [0];
        Object.defineProperty(items, "0", { get: () => n });
        const indexed = Object.freeze({ id, n: 1, tags: Object.freeze(items) });
        export const item = () => [indexed];
        const live = Object.freeze({ id, n: 1, tags });
        export const fixed = () => [live];
    "#,
    );
    let shape = list(row());
    for (name, copied) in [
        ("unfrozen", 0),
        ("nested", 0),
        ("accessor", 0),
        ("proxy", 0),
        ("inherited", 0),
        ("item", 0),
        ("fixed", 1),
    ] {
        for _ in 0..2 {
            assert_eq!(realm.copied(name, name, &shape), 0, "{name}");
            realm.call("bump");
        }
        assert_eq!(realm.copied(name, name, &shape), copied, "{name}");
    }
}

#[test]
fn rows_are_reused_inside_a_changed_group_and_only_as_the_same_type() {
    let mut realm = Realm::new(&format!(
        r#"{ROW}
        let n = 0;
        const points = [Object.freeze([1, 2]), Object.freeze([3, 4])];
        export const groups = () => [Object.freeze({{ n: ++n, rows }})];
        export const both = () => ({{ rows, ids: rows.slice(0, 5) }});
        export const series = () => points;
    "#
    ));
    let groups = list(record([("n", Shape::Number), ("rows", list(row()))]));
    // `rows` is not frozen, so neither is its group fixed.
    for copied in [0, 0, 40] {
        assert_eq!(realm.copied("groups", "groups", &groups), copied);
    }
    let both = record([
        ("rows", list(row())),
        ("ids", list(record([("id", Shape::String)]))),
    ]);
    for copied in [0, 0, 45] {
        assert_eq!(realm.copied("both", "both", &both), copied);
    }
    let series = list(list(Shape::Number));
    for copied in [0, 0, 2] {
        assert_eq!(realm.copied("series", "series", &series), copied);
    }
}

#[test]
fn a_refused_reply_changes_no_rows_and_the_limit_counts_copied_bytes() {
    let mut realm = Realm::new(&format!(
        r#"{ROW}
        const stray = row(99, 9);
        export const good = () => rows;
        export const bad = () => [stray, ...rows, 1];
        export const late = () => [stray];
    "#
    ));
    let shape = list(row());
    for copied in [0, 0, 40] {
        assert_eq!(realm.copied("rows", "good", &shape), copied);
    }
    let val = realm.call("bad");
    let bad = realm
        .rows
        .encode(&mut realm.vm, "rows", val, &shape, 1 << 20);
    assert!(matches!(bad, Err(ReplyDecodeErr::Shape(_))));
    assert_eq!(realm.copied("rows", "good", &shape), 40);
    // Only the refused reply wrote `stray`.
    assert_eq!(realm.copied("rows", "late", &shape), 0);
    let val = realm.call("good");
    let full = realm.rows.encode(&mut realm.vm, "rows", val, &shape, 1000);
    assert!(matches!(
        full,
        Err(ReplyDecodeErr::Fault(RuntimeFault::MemoryLimitExceeded {
            limit_bytes: 1000
        }))
    ));
}
