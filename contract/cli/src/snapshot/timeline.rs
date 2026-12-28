//! Where an iPhone app finds the values of its placed widgets (LLP 1126.000 D8).
use super::{refresh::shape, refusal, Declaration, Entry, PROPS_SLOT};
use crate::CompileError;
use contract_syntax::Span;
use exact_plan::{bytecode::instructions_of, Code, Opcode, Plan, TypeKind, TypesId};
use std::collections::{BTreeMap, BTreeSet};

/// The value of the root component that `refresh` names.
#[derive(Debug, PartialEq, Eq)]
pub struct Timeline {
    /// The widget's kind.
    pub kind: String,
    /// The name of the `derive`, `state` or `resource`.
    pub value: String,
    /// The resources that the value reads. It is complete once each has an answer.
    pub resources: Vec<String>,
}

fn reads(plan: &Plan, code: Code, resources: &mut BTreeSet<usize>, derives: &mut BTreeSet<u32>) {
    for inst in instructions_of(plan.code_at(code)).flatten() {
        let index = inst.args[0] as u32;
        match inst.op {
            Opcode::LoadResource => add(plan, index as usize, resources, derives),
            Opcode::LoadDerive if derives.insert(index) => {
                reads(plan, plan.derives[index as usize].body, resources, derives);
            }
            _ => {}
        }
    }
}

/// Add a resource and those that its request reads.
fn add(plan: &Plan, index: usize, resources: &mut BTreeSet<usize>, derives: &mut BTreeSet<u32>) {
    if resources.insert(index) {
        let row = &plan.resources[index];
        for arg in row.gate.iter().chain(row.args.iter()) {
            reads(plan, plan.arg(arg).expr, resources, derives);
        }
    }
}

/// The type of the root value `name`, and the resources that it reads.
fn root_value(plan: &Plan, name: &str) -> Option<(TypesId, BTreeSet<usize>)> {
    let mut resources = BTreeSet::new();
    let named = |row: exact_plan::StrId| plan.str(row) == name;
    let derives = &mut plan.derives.iter().filter(|row| row.owner.is_none());
    if let Some(row) = derives.find(|row| named(row.name)) {
        reads(plan, row.body, &mut resources, &mut BTreeSet::new());
        return Some((row.ty, resources));
    }
    let slots = &mut plan.slots.iter().filter(|row| row.owner.is_none());
    if let Some(row) = slots.find(|row| named(row.name)) {
        return Some((row.ty, resources));
    }
    let index = plan.resources.iter().position(|row| named(row.name))?;
    add(plan, index, &mut resources, &mut BTreeSet::new());
    Some((plan.resources[index].ty, resources))
}

/// Whether the app itself has the value `name`, so that no function answers it.
pub(super) fn is_value(plan: &Plan, name: &str) -> bool {
    root_value(plan, name).is_some()
}

fn props(plan: &Plan, ty: TypesId) -> Option<TypesId> {
    let entry = plan.type_(plan.type_(ty).elem?);
    let field = |name: &str| {
        let mut fields = entry.fields.iter().map(|id| plan.field(id));
        fields.find(|field| plan.str(field.name) == name)
    };
    let shaped = plan.type_(ty).kind == TypeKind::List && entry.kind == TypeKind::Record;
    let dated = plan.type_(field("date")?.ty).kind == TypeKind::Number;
    (shaped && dated && entry.fields.iter().count() == 2).then_some(field("props")?.ty)
}

/// The rows of the app that the Edit Widget sheet offers for a kind of `intents.entities`.
#[derive(Debug, PartialEq, Eq)]
pub struct RowList {
    /// The kind.
    pub kind: String,
    /// The name of the `derive`, `state` or `resource`.
    pub value: String,
    /// The resources that the value reads. It is complete once each has an answer.
    pub resources: Vec<String>,
}

/// Whether `ty` is a list of `{ id, title }`, with a `description` and a `within` or without.
fn lists_rows(plan: &Plan, ty: TypesId) -> bool {
    let Some(row) = plan.type_(ty).elem.map(|elem| plan.type_(elem)) else {
        return false;
    };
    let text = |ty: TypesId| plan.type_(ty).kind == TypeKind::String;
    let mut required = 0;
    let known = row.fields.iter().all(|id| {
        let field = plan.field(id);
        let ty = plan.type_(field.ty);
        match plan.str(field.name) {
            "id" | "title" => {
                required += 1;
                text(field.ty)
            }
            "description" | "within" => {
                text(field.ty) || (ty.kind == TypeKind::Option && ty.elem.is_some_and(text))
            }
            _ => false,
        }
    });
    plan.type_(ty).kind == TypeKind::List && row.kind == TypeKind::Record && known && required == 2
}

/// The rows that the widgets of the app offer.
pub fn row_lists(
    manifest: &crate::Manifest,
    plan: &Plan,
) -> Result<Vec<RowList>, Vec<CompileError>> {
    let kinds = manifest.widgets().and_then(|w| manifest.entity_kinds(&w));
    let kinds = kinds.map_err(|m| vec![refusal("snapshot-manifest", m, Span::default())])?;
    let mut found = Vec::new();
    let mut errors = Vec::new();
    for crate::EntityKind { kind, rows, .. } in kinds {
        match root_value(plan, &rows) {
            Some((ty, resources)) if lists_rows(plan, ty) => found.push(RowList {
                kind,
                value: rows,
                resources: named(plan, resources),
            }),
            _ => {
                let message = format!("intents.entities.{kind}: `rows` names `{rows}`; give the root component a `derive`, `state` or `resource` of that name with the type `{{ id: string, title: string, description: string?, within: string? }}[]`. `description` and `within` may be left out");
                errors.push(refusal("snapshot-rows", message, Span::default()));
            }
        }
    }
    if errors.is_empty() {
        Ok(found)
    } else {
        Err(errors)
    }
}

fn named(plan: &Plan, resources: BTreeSet<usize>) -> Vec<String> {
    let names = resources
        .into_iter()
        .map(|index| plan.resources[index].name);
    names.map(|name| plan.str(name).to_owned()).collect()
}

/// The timelines of the widgets whose `refresh` names a value of the root component.
pub fn timelines(
    entries: &BTreeMap<String, Entry>,
    plan: &Plan,
) -> Result<Vec<Timeline>, Vec<CompileError>> {
    let mut found = Vec::new();
    let mut errors = Vec::new();
    for (kind, entry) in entries {
        let Declaration::Widget(widget) = &entry.declaration else {
            continue;
        };
        let Some((ty, resources)) = root_value(plan, &widget.refresh) else {
            continue;
        };
        let slots = &mut entry.plan.slots.iter();
        let own = slots.find(|slot| entry.plan.str(slot.name) == PROPS_SLOT);
        let own = own.expect("a widget has its props").ty;
        if props(plan, ty).is_some_and(|ty| shape(plan, ty) == shape(&entry.plan, own)) {
            found.push(Timeline {
                kind: kind.clone(),
                value: widget.refresh.clone(),
                resources: named(plan, resources),
            });
        } else {
            let (value, props) = (&widget.refresh, &widget.props);
            let message = format!("widget {kind}: `refresh` names `{value}` of the root component; give it the type `{{ date: number, props: {props} }}[]`, with the date in Unix milliseconds");
            errors.push(refusal("snapshot-refresh", message, Span::default()));
        }
    }
    if errors.is_empty() {
        Ok(found)
    } else {
        Err(errors)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_list_of_rows_has_an_id_and_a_title_for_each() {
        let lists = |row: &str, value: &str, rows: &str| {
            let source = format!("type City = {{ {row} }}\ntype Time = {{ epochAtZero: number }}\ncomponent App:\n  resource clock = exactTime() as shape Time\n  derive cities = clock.epochAtZero > 0 ? [{value}] : []\n  view:\n    text \"Weather\"\n");
            let manifest = crate::Manifest {
                json: serde_json::json!({
                    "intents": {"entities": {"city": {"title": "City", "rows": rows}}},
                    "widgets": [{"kind": "card", "families": ["systemSmall"], "component": "Card",
                        "props": "Props", "refresh": "card", "preview": {},
                        "configuration": {"title": "Card", "parameters": [
                            {"name": "city", "type": "entity", "title": "City", "entity": "city"}]}}]
                }),
                ..Default::default()
            };
            row_lists(&manifest, &crate::compile(&source).unwrap())
        };
        let (city, oslo) = (
            "id: string, title: string",
            r#"City(id="oslo", title="Oslo""#,
        );
        let expected = RowList {
            kind: "city".into(),
            value: "cities".into(),
            resources: vec!["clock".into()],
        };
        let all = format!("{city}, description: string?, within: string");
        let value = format!(r#"{oslo}, description=none, within="no")"#);
        assert_eq!(lists(&all, &value, "cities").unwrap(), [expected]);
        lists(city, &format!("{oslo})"), "cities").unwrap();
        for (row, value, rows) in [
            (city, format!("{oslo})"), "towns"),
            (city, format!("{oslo})"), "clock"),
            ("id: string", r#"City(id="oslo")"#.into(), "cities"),
            (
                "id: number, title: string",
                r#"City(id=1, title="Oslo")"#.into(),
                "cities",
            ),
            (
                &format!("{city}, note: string"),
                format!(r#"{oslo}, note="")"#),
                "cities",
            ),
        ] {
            let errors = lists(row, &value, rows).unwrap_err();
            let named = format!("`rows` names `{rows}`");
            assert!(errors[0].to_string().contains(&named), "{errors:?}");
        }
    }

    #[test]
    fn a_value_names_the_resources_that_it_reads_through_others() {
        let source = "type Props = { title: string, tone: enum<\"calm\", \"loud\"> }\ntype Entry = { date: number, props: Props }\ntype Time = { epochAtZero: number }\ncomponent App\n  resource clock = exactTime() as shape Time\n  resource zone = exactFetch(`https://example.com/${clock.epochAtZero}`) as shape Time\n  resource other = exactTime() as shape Time\n  state title = \"Tea\"\n  derive hour = zone.epochAtZero + 1\n  derive next = [Entry(date=hour, props=Props(title=title, tone=\"calm\"))]\n  view\n    text \"{hour} {other.epochAtZero}\"\ncomponent Card\n  props\n    title: string\n    tone: enum<\"calm\", \"loud\">\n  view\n    text \"{title}{tone}\"\n";
        let manifest = serde_json::json!({
            "app": {"id": "example.card", "name": "Card"},
            "widgets": [{"kind": "card", "families": ["systemSmall"], "component": "Card",
                "props": "Props", "refresh": "next", "preview": {"title": "Card", "tone": "loud"}}]
        });
        let files = [
            ("app.contract", source),
            ("app.json", &manifest.to_string()),
        ];
        let app = crate::watch::tests::App::new(&files);
        let entries = super::super::entries(&app.0).unwrap();
        let plan = crate::compile_path(&app.0.join("app.contract")).unwrap();
        let expected = Timeline {
            kind: "card".into(),
            value: "next".into(),
            resources: vec!["clock".into(), "zone".into()],
        };
        assert_eq!(timelines(&entries, &plan).unwrap(), [expected]);
        // The app answers it, so neither the bake nor `app.ts` needs a function.
        let request = "exactFetch(`https://example.com/${clock.epochAtZero}`)";
        let plan = crate::compile(&source.replace(request, "exactTime()")).unwrap();
        let declared = super::super::source_plan(&entries, &plan).unwrap();
        assert!(!declared
            .sources
            .iter()
            .any(|s| declared.str(s.name) == "next"));
        super::super::bake_app(&entries, plan, (), ()).unwrap();
        // An app that spells a choice another way has another type.
        let other = source.replacen("loud", "wild", 1);
        let plan = crate::compile(&other).unwrap();
        let errors = timelines(&entries, &plan).unwrap_err();
        assert!(errors[0].to_string().contains("props: Props"), "{errors:?}");
    }
}
