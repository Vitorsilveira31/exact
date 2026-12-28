use super::*;

#[test]
fn seeded_tx_in_place_fresh_patch_preserves_hooks_and_dataset_k() {
    let pad: String = (0..45).map(|i| format!("      text \"P{i}\"\n")).collect();
    let src = format!(
        concat!(
            "type Row = {{\n",
            "  id: string,\n",
            "  label: string,\n",
            "  locked: bool,\n}}\n\n",
            "component App\n",
            "  state q: string = \"\"\n",
            "  state rows: Row[] = [Row(id=\"r1\", label=\"One\", locked=false)]\n",
            "  action setQ(v: string)\n",
            "    q = v\n",
            "  action addRow\n",
            "    rows = rows.concat([Row(id=\"r2\", label=\"Two\", locked=true)])\n",
            "  view\n",
            "    column\n",
            "{pad}",
            "      input type=\"text\" value=q input=setQ aria-label=\"Query\"\n",
            "      button press=addRow\n",
            "        text \"Add\"\n",
            "      for r in rows key=r.id\n",
            "        row\n",
            "          svg viewBox=\"0 0 10 10\" width=10 height=10\n",
            "            circle cx=5 cy=5 r=4\n",
            "          button press=addRow disabled=r.locked\n",
            "            text r.label\n",
        ),
        pad = pad,
    );
    let html = crate::expr_tests::build(&src).unwrap();
    for step in [
        "empty=!parent.firstElementChild;",
        "for(const name in row.attrs){const value=row.attrs[name];",
        "node.dataset.k=row.key",
        "document.createElementNS(row.ns,row.tag)",
        "if(value===null)node.removeAttribute(name);else if(fresh||node.getAttribute(name)!==String(value))node.setAttribute(name,value);",
    ] {
        assert!(html.contains(step), "missing fresh patch step: {step}");
    }
    assert!(!html.contains("Object.entries(row.attrs)"));
    // Seeded refusal: corrupting the patch() anchor causes wire_cold_patch to return Err.
    let invalid = "function patch(parent,rows){}".to_owned();
    assert!(
        wire_cold_patch(invalid, false, None, false, None, "", "", "", "").is_err(),
        "wire_cold_patch must fail closed on missing patch() anchor"
    );
}
