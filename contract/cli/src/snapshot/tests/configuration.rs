//! A widget's configuration: what is read, what is filled in and what is refused.
use super::*;

fn configured() -> Widget {
    let manifest = Manifest {
        json: json!({"widgets":[{"kind":"next-trains","families":["systemSmall","systemLarge"],"component":"Card",
            "props":"Props","refresh":"refreshCard","preview":{"title":"Next train"},
            "configuration":{"title":"Next trains","parameters":[{"name":"rows","type":"enum","title":"Rows",
                "values":[{"value":"automatic","title":"Automatic"},{"value":"one","title":"1"},{"value":"three","title":"3"}]}]}}]}),
        id: "test.app".into(),
        name: "Test".into(),
        declared: true,
    };
    manifest.widgets().unwrap().remove(0)
}

#[test]
fn watch_configuration_refuses_more_than_64_recommendations() {
    let values = (0..8)
        .map(|i| json!({"value":i.to_string(),"title":i.to_string()}))
        .collect::<Vec<_>>();
    let mut manifest = Manifest {
        json: json!({"widgets":[{"kind":"card","families":["systemSmall"],"watchFamilies":["accessoryRectangular"],
            "component":"Card","props":"Props","refresh":"refreshCard","preview":{},
            "configuration":{"title":"Card","parameters":[
                {"name":"rows","type":"enum","title":"Rows","values":values},
                {"name":"detail","type":"enum","title":"Detail","values":values}]}}]}),
        id: "test.app".into(),
        name: "Test".into(),
        declared: true,
    };
    assert!(manifest.widgets().is_ok(), "64 combinations fit");
    manifest.json["widgets"][0]["configuration"]["parameters"][0]["values"]
        .as_array_mut()
        .unwrap()
        .push(json!({"value":"extra","title":"Extra"}));
    let error = manifest.widgets().unwrap_err();
    assert!(
        error.contains("at most 64 watch recommendations"),
        "{error}"
    );
    manifest.json["widgets"][0]
        .as_object_mut()
        .unwrap()
        .remove("watchFamilies");
    assert!(
        manifest.widgets().is_ok(),
        "widgets with no watch families need no recommendations"
    );
    manifest.json["widgets"][0]["families"] = json!(["accessoryRectangular"]);
    assert!(
        manifest.widgets().is_err(),
        "implicit watch families have the same bound"
    );
}

#[test]
fn a_configuration_is_read_fills_its_defaults_and_refuses_with_an_edit() {
    let widget = configured();
    let configuration = widget.configuration.clone().unwrap();
    assert_eq!(configuration.description, None);
    assert_eq!(
        configuration.parameters[0].default, "automatic",
        "the first value"
    );
    assert_eq!(
        configuration.json()["parameters"][0]["values"][1],
        json!({"value":"one","title":"1"})
    );
    let manifest = |configuration: serde_json::Value| Manifest {
        json: json!({"widgets":[{"kind":"card","families":["systemSmall"],"component":"Card","props":"Props",
            "refresh":"refreshCard","preview":{"title":"Preview"},"configuration":configuration}]}),
        id: "test.app".into(),
        name: "Test".into(),
        declared: true,
    };
    let row = |row: serde_json::Value| json!({"title":"Card","parameters":[row]});
    for (configuration, edit) in [
        (json!([]), "configuration must be an object"),
        (json!({"parameters":[]}), "title is required"),
        (
            json!({"title":"Card","parameters":[]}),
            "parameters must be a nonempty array",
        ),
        (
            json!({"title":"Card","parameters":[],"kind":"enum"}),
            "configuration.kind is unknown",
        ),
        (
            row(
                json!({"name":"Rows","type":"enum","title":"Rows","values":[{"value":"a","title":"A"}]}),
            ),
            "lowerCamelCase",
        ),
        (
            row(json!({"name":"rows","type":"enum","values":[{"value":"a","title":"A"}]})),
            "parameters[0].title is required",
        ),
        (
            row(json!({"name":"rows","type":"enum","title":"Rows","values":[]})),
            "values must be a nonempty array",
        ),
        (
            row(
                json!({"name":"rows","type":"enum","title":"Rows","values":[{"value":"a","title":"A"},{"value":"a","title":"B"}]}),
            ),
            "repeats a",
        ),
        (
            row(json!({"name":"rows","type":"enum","title":"Rows","values":[{"value":"a"}]})),
            "values[0].title is required",
        ),
        (
            row(
                json!({"name":"rows","type":"enum","title":"Rows","values":[{"value":"a","title":"A"}],"default":"b"}),
            ),
            "default must be one of its values",
        ),
        (
            row(
                json!({"name":"rows","type":"entity","title":"Rows","entity":"city","values":[{"value":"a","title":"A"}]}),
            ),
            "parameters[0].values does not go with this `type`",
        ),
        (
            row(
                json!({"name":"rows","type":"enum","title":"Rows","entity":"city","values":[{"value":"a","title":"A"}]}),
            ),
            "parameters[0].entity does not go with this `type`",
        ),
        (
            row(json!({"name":"city","type":"entity","title":"City"})),
            "parameters[0].entity must name a kind",
        ),
        (
            row(json!({"name":"rows","type":"list","title":"Rows"})),
            "parameters[0].type must be `enum`",
        ),
        (
            row(
                json!({"name":"rows","type":"enum","title":"Rows\nWide","values":[{"value":"a","title":"A"}]}),
            ),
            "without control characters",
        ),
    ] {
        let error = manifest(configuration.clone()).widgets().unwrap_err();
        assert!(error.contains(edit), "{configuration}: {error}");
    }

    // The inject reads the slot the wrapper holds at the defaults.
    for field in ["string", "enum<\"automatic\", \"one\", \"three\">"] {
        let src = source(
            "    text `${title} ${snapshot_configuration.rows}`",
            &format!("type Configuration = {{\n  rows: {field},\n}}"),
            "  inject:\n    snapshot_configuration: Configuration\n",
        );
        let plan = compile(&src, &widget).unwrap();
        let slot = plan
            .slots
            .iter()
            .find(|s| plan.str(s.name) == CONFIGURATION_SLOT)
            .expect("configuration slot");
        assert!(slot.owner.is_none(), "{field}");
        assert!(plan.strings.iter().any(|s| s == "automatic"), "{field}");
        // The app's plan is untouched by the entry's slot.
        assert!(!crate::compile(&src)
            .unwrap()
            .slots
            .iter()
            .any(|s| crate::compile(&src).unwrap().str(s.name) == CONFIGURATION_SLOT));
    }
    let inject = "  inject:\n    snapshot_configuration: Configuration\n";
    for (shape, members, widget, edit) in [
        (
            "type Configuration = {\n  rows: string,\n}",
            inject,
            super::tests::widget(),
            "the widget does not declare",
        ),
        ("", "", configured(), "is read by no component"),
        (
            "type Configuration = {\n  count: string,\n}",
            inject,
            configured(),
            "has no field `rows`",
        ),
        (
            "type Configuration = {\n  rows: string,\n  more: string,\n}",
            inject,
            configured(),
            "exactly the configuration's parameters",
        ),
        (
            "type Configuration = {\n  rows: number,\n}",
            inject,
            configured(),
            "as `string` or `enum<\"automatic\", \"one\", \"three\">`",
        ),
        (
            "type Configuration = {\n  rows: enum<\"automatic\", \"one\">,\n}",
            inject,
            configured(),
            "the parameter's values",
        ),
        (
            "",
            "  inject:\n    snapshot_configuration: string\n",
            configured(),
            "takes a shape",
        ),
    ] {
        let errors = compile(&source("    text title", shape, members), &widget).unwrap_err();
        assert!(
            errors
                .iter()
                .any(|e| e.id == "snapshot-configuration" && e.message.contains(edit)),
            "{shape} {members}: {errors:?}"
        );
    }
    // The slot's name is the reader's.
    let errors = compile(
        &source(
            "    text title",
            "",
            "  state snapshot_configuration = \"\"\n",
        ),
        &super::tests::widget(),
    )
    .unwrap_err();
    assert!(
        errors.iter().any(|e| e.id == "snapshot-props-name"),
        "{errors:?}"
    );
}

fn weather(entities: serde_json::Value, offered: &[(&str, &str)]) -> Manifest {
    let row = |(name, kind): &(&str, &str)| json!({"name":name,"type":"entity","title":"Row","entity":kind});
    let parameters: Vec<_> = offered.iter().map(row).collect();
    Manifest {
        json: json!({"intents":{"entities":entities},
            "widgets":[{"kind":"card","families":["systemSmall"],"component":"Card","props":"Props",
                "refresh":"refreshCard","preview":{"title":"Preview"},
                "configuration":{"title":"Card","parameters":parameters}}]}),
        ..Default::default()
    }
}

#[test]
fn the_rows_of_a_kind_are_listed_within_the_one_before_it() {
    let country = json!({"title":"Country","rows":"countries"});
    let city = json!({"title":"City","rows":"cities","within":"country","search":false});
    for entity in [json!({"within":"absent"}), json!({"within":"unused"})] {
        let mut manifest = weather(
            json!({"country":country,"unused":entity}),
            &[("land", "country")],
        );
        manifest.json["intents"]["entities"]["unused"]["title"] = "Unused".into();
        assert!(manifest.widgets().unwrap_err().contains("unused.within"));
    }
    let both = json!({"country":country,"city":city,"tag":{"title":"Tag"}});
    let land = ("land", "country");
    let town = ("town", "city");
    for offered in [&[land, town][..], &[town], &[land]] {
        let manifest = weather(both.clone(), offered);
        let kinds = manifest.entity_kinds(&manifest.widgets().unwrap()).unwrap();
        assert_eq!(kinds.len(), offered.len(), "only what a widget offers");
        assert!(kinds.iter().all(|kind| kind.title != "Tag"));
    }
    let alone =
        |kind: &str, row: serde_json::Value| json!({"country":country,"city":city,kind:row});
    for (entities, offered, edit) in [
        (
            json!({}),
            &[land][..],
            "intents.entities.country needs a `title` and `rows`",
        ),
        (
            both.clone(),
            &[("tag", "tag")],
            "intents.entities.tag needs",
        ),
        (
            alone("City", json!({"title":"Other","rows":"other"})),
            &[town, ("other", "City")],
            "repeats city; give each entity a unique kind",
        ),
        (json!({"city":city}), &[town], "within names `country`"),
        (
            alone(
                "country",
                json!({"title":"Country","rows":"countries","within":"city"}),
            ),
            &[town],
            "intents.entities.city.within leads back to itself",
        ),
        (
            alone(
                "city",
                json!({"title":"City","rows":"cities","within":"city"}),
            ),
            &[town],
            "intents.entities.city.within leads back to itself",
        ),
        (
            both.clone(),
            &[town, land],
            "put the only parameter of that kind before it",
        ),
        (
            both.clone(),
            &[land, ("other", "country"), town],
            "put the only parameter of that kind before it",
        ),
    ] {
        let error = weather(entities, offered).widgets().unwrap_err();
        assert!(error.contains(edit), "{offered:?}: {error}");
    }
}

#[test]
fn a_component_reads_the_chosen_row_as_a_string_or_none() {
    let entities = json!({"city":{"title":"City","rows":"cities"}});
    let widget = weather(entities, &[("city", "city")]);
    let widget = widget.widgets().unwrap().remove(0);
    let read = |ty: &str, view: &str| {
        let shape = format!("type Choice = {{\n  city: {ty},\n}}");
        let members = "  inject:\n    snapshot_configuration: Choice\n";
        compile(&source(view, &shape, members), &widget)
    };
    let plan = read("string?", "    text (snapshot_configuration.city ?? title)").unwrap();
    let slot = plan.slots.iter();
    let slot = slot.filter(|slot| plan.str(slot.name) == CONFIGURATION_SLOT);
    let shape = plan.type_(slot.last().unwrap().ty);
    let city = plan.field(shape.fields.iter().next().unwrap());
    let kind = |ty| plan.type_(ty).kind;
    assert_eq!(kind(city.ty), exact_plan::TypeKind::Option);
    let text = plan.type_(city.ty).elem.unwrap();
    assert_eq!(kind(text), exact_plan::TypeKind::String);
    let errors = read("string", "    text snapshot_configuration.city").unwrap_err();
    let edit = "declare `Choice.city` as `string?`";
    assert!(
        errors.iter().any(|e| e.message.contains(edit)),
        "{errors:?}"
    );
}

#[test]
fn widget_rows_stay_out_of_search() {
    let app = TempDir::new();
    let mut manifest = weather(
        json!({"city":{"title":"City","rows":"cities","search":false}}),
        &[("city", "city")],
    )
    .json;
    manifest["app"] = json!({"id":"org.example.weather","name":"Weather"});
    let file = app.0.join("app.json");
    std::fs::write(&file, manifest.to_string()).unwrap();
    Manifest::read(&app.0).unwrap();
    manifest["intents"]["entities"]["city"]["search"] = true.into();
    std::fs::write(file, manifest.to_string()).unwrap();
    let error = Manifest::read(&app.0).unwrap_err();
    assert!(error.contains("search"), "{error}");
}
