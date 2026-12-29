use super::*;
fn contained_plan() -> exact_plan::Plan {
    let source = crate::events::replace_once(
        include_str!("../tests/fixtures/viewport/paged.contract"),
        "text item height=40",
        "text item height=40 position=\"relative\" top=0",
    )
    .unwrap();
    contract::compile(&source).unwrap()
}
#[test]
fn seeded_list_hooks_refuse_missing_or_duplicate_anchors() {
    let compiled = contract::compile(
        r#"type Window = { width: number }
component App:
  resource vp = exactViewport() as shape Window
  view:
    column:
      for item in ["a", "b"] key=item:
        for part in [item] key=part:
          input aria-label=part
      text `${vp.width}`
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    for stable_focus in [false, true] {
        let hooks = crate::control_emission::RowHooks {
            stable_focus,
            ..crate::control_emission::RowHooks::plain()
        };
        let runtime = hooks.runtime("", "", "").unwrap();
        let source = crate::bindings::dom(&runtime, false, "", false, hooks.placement()).unwrap();
        let render = |s| dom(&plan, s, "");
        let generated = render(source.clone()).unwrap();
        assert_eq!(generated.contains("!viewportHolds("), stable_focus);
        for &(anchor, _) in DOM_HOOKS {
            check_anchor(&source, anchor, render);
        }
        for anchor in ORDERED_HOOKS
            .iter()
            .map(|h| h.0)
            .chain(["if(node===cursor||"])
        {
            check_anchor(&generated, anchor, ordered);
        }
        let cursor = "let cursor=viewportCursor(parent,parent.firstChild)";
        check_anchor(&generated, cursor, |s| preserve(&plan, s, &hooks));
    }
    for source in [include_str!("mutation.js"), include_str!("region-turn.js")] {
        check_anchor(source, "/*control.adoption*/", |s| {
            crate::control_emission::parts(&s, &[("adoption", COLD)])
        });
    }
}

fn check_anchor(source: &str, anchor: &str, render: impl Fn(String) -> Checked<String>) {
    render(source.to_owned()).unwrap();
    for replacement in [String::new(), anchor.repeat(2)] {
        assert!(
            render(source.replace(anchor, &replacement)).is_err(),
            "{anchor}"
        );
    }
}

fn check_edits(source: &str, script: impl Fn(&str) -> String, edits: &[(&str, &str, &str)]) {
    check_script(&script(source), "");
    for &(error, from, to) in edits {
        let changed = source.replace(from, to);
        assert_ne!(changed, source, "missing seed {from}");
        check_script(&script(&changed), error);
    }
}

fn check_script(script: &str, expected: &str) {
    let output = crate::tests::bun::run(script);
    let message = String::from_utf8_lossy(&output.stderr);
    assert_eq!(output.status.success(), expected.is_empty(), "{message}");
    assert!(message.contains(expected), "{expected}: {message}");
}

#[test]
fn viewport_copies_only_own_attributes() {
    let check = r#"
const writes=[],removed=[];
const node={firstChild:{},setAttribute:(k,v)=>writes.push([k,v]),removeAttribute:k=>removed.push(k)};
const prior=Object.assign(Object.create({absent:'skip',fresh:'new'}),{old:'remove',kept:'same',changed:'from'});
const attrs=Object.assign(Object.create({ghost:'skip'}),{kept:'same',changed:'to',fresh:'new'});
const row={tag:'div',key:'now',attrs,text:''};
if(!viewportFill(node,row,{...row,attrs:prior},null,{}))throw Error('missed copy');
if(removed.join()!=='old')throw Error('wrong removals');
if(JSON.stringify(writes)!=='[["data-k","now"],["changed","to"],["fresh","new"]]')throw Error('wrong writes');
"#;
    check_edits(
        FILL,
        |fill| format!("{fill}{check}"),
        &[
            ("wrong removals", "&&Object.hasOwn(prior,name)", ""),
            (
                "wrong writes",
                "if(!Object.hasOwn(attrs,name))continue;",
                "",
            ),
            ("wrong writes", "Object.hasOwn(prior,name)&&", ""),
        ],
    );
}
#[test]
fn viewport_retains_keys_without_staging_row_arrays() {
    let compiled = contained_plan();
    let cursor = "let cursor=viewportCursor(parent,parent.firstChild);";
    let prune = preserve(
        &Plan::new(&compiled),
        cursor.to_owned(),
        &crate::control_emission::RowHooks::plain(),
    )
    .unwrap();
    let fixture = r#"
const parent={firstChild:null},removed=[];
const old=new Map(['kept','existing','nested','gone'].map(key=>[key,{remove(){removed.push(key)}}]));
const rows=[
  {key:'kept'},
  {key:'existing',group:true,get children(){throw Error('rescanned an existing group')}},
  {key:'fresh',group:true,children:[{key:'inside',group:true,children:[{key:'nested'}]}]},
];
class Set extends globalThis.Set {
  constructor(input){
    if(Array.isArray(input))throw Error('temporary key array');
    super(input);
  }
}
"#;
    let check = "if(removed.join()!=='gone'||old.size!==3)throw Error('wrong survivors');";
    check_edits(
        &prune,
        |code| format!("{RUNTIME}{fixture}{code}{check}"),
        &[
            (
                "temporary key array",
                "new Set()",
                "new Set(rows.map(r=>r.key))",
            ),
            ("wrong survivors", "viewportFlatten(item.children)", "[]"),
        ],
    );
}
#[test]
fn retained_list_journals_restore_reused_versions_and_nested_publications() {
    let check = r#"
const assert=Object.assign(value=>{if(!value)throw Error('cache assertion');},{equal:(actual,expected)=>{if(!Object.is(actual,expected))throw Error('cache assertion '+actual+' != '+expected);}});let version=0,value=0,calls=0;
const read=id=>viewportList(id,'k',[version],()=>({value,calls:++calls}));read(0);read(1);
let reads=0;
const inputs=Object.defineProperty([],0,{get(){reads++;return version;}});
viewportList(0,'k',inputs,()=>{throw Error('lost version')});
assert.equal(reads,1);
viewportBegin();version=1;value=1;read(0);viewportBegin();read(1);viewportEnd();
viewportRollback();cacheRefuse();version=0;value=0;viewportEnd();
const before=calls;assert.equal(read(0).value,0);assert.equal(read(1).value,0);assert.equal(calls,before);
viewportBegin();version=1;value=2;read(0);viewportRollback();cacheRefuse();viewportEnd();
version=0;value=0;viewportBegin();version=1;value=3;assert.equal(read(0).value,3);viewportEnd();
viewportBegin();viewportForget('viewport-list:0|k');viewportRollback();viewportEnd();assert(viewportRegions.has('viewport-list:0|k'));
viewportForget('viewport-list:0|k');viewportForget('viewport-list:1|k');assert.equal(viewportRegions.size,0);
"#;
    check_edits(
        RUNTIME,
        |runtime| {
            format!(
                "{}{}{runtime}{check}",
                crate::bindings::EQUALITY,
                crate::bindings::tests::plain_runtime()
            )
        },
        &[
            (
                "cache assertion 2 != 1",
                "bindingCache.get(identity)!==old&&",
                "",
            ),
            (
                "cache assertion",
                "for(const [identity,entry]of journal)if(entry)",
                "for(const [identity,entry]of [])if(entry)",
            ),
            (
                "cache assertion",
                "if(parent)for(const [identity,entry]of journal)",
                "if(false)for(const [identity,entry]of journal)",
            ),
        ],
    );
}
#[test]
fn compared_rows_follow_occurrences_and_discard_a_refused_index() {
    let check = r#"
const read=(items,selected)=>viewportList(7,'',[items,selected],()=>({
  compared:viewportEach(7,[selected],items,x=>x,(x,key)=>[{key,on:x===selected}],[''])
})).compared;
const items=[2,1,2],first=read(items,9);
viewportBegin();
const moved=read([2,2,1],9);
if(moved.children[1]!==first.children[2])throw Error('occurrence');
viewportRollback();
cacheRefuse();
viewportEnd();
const restored=read(items,1);
if(restored.keys!==first.keys||restored.children[2]!==first.children[2])throw Error('rollback');
if(!restored.children[1].on)throw Error('selector');
if(first.children[1].on)throw Error('snapshot');
viewportForget('viewport-list:7|');
cacheRefuse();
if(read(items,1).keys===first.keys)throw Error('retirement');
const values=[-0,2,2,3,1];
const pair=(a,b)=>viewportList(8,'',[values,a,b],()=>({
  compared:viewportEach(8,[a,b],values,x=>x,(x,key)=>[{key,on:x===a,open:x===b}],[''])
})).compared;
const before=pair(2,0),after=pair(3,2);
if(after.changes.map(r=>r.key).join()!=='0:0,2:0,2:1,3:0')throw Error('subset');
if(!after.children[2].open||after.children[2].on||!after.children[3].on)throw Error('multiple');
if(before.children[0].open!==true||after.children[0].open)throw Error('snapshot');
if(after.children[4]!==before.children[4])throw Error('untouched');
const group={compared:after,children:after.children};
function patch(parent,rows,changes){
  if(rows!==after.children||changes!==parent.expected)throw Error('predecessor');
}
viewportGroup({_rows:before.children,_slots:new Map(),expected:after.changes},group);
viewportGroup({_rows:before.children.slice(),_slots:new Map()},group);
viewportGroup({_rows:before.children},group);
const describe=(x,key)=>[{key,x}];
const list=items=>viewportEach(9,[1],items,x=>x,describe,['']);
for(const n of [8,128]){
  viewportRegions.clear();
  const items=Array.from({length:n},(_,i)=>i);
  const saved=list(items);
  viewportRegions.set('viewport-list:9|',{value:{compared:saved}});
  const set=Map.prototype.set;
  let writes=0;
  let shifted;
  try{
    Map.prototype.set=function(k,v){writes++;return set.call(this,k,v);};
    shifted=list(items.map(i=>i-1));
  }finally{
    Map.prototype.set=set;
  }
  if(writes!==n)throw Error('index writes '+writes);
  if(shifted.keys[0]!=='-1:0'||shifted.keys[n-1]!==saved.keys[n-2])throw Error('shift');
  if(shifted.children[1]!==saved.children[0])throw Error('reuse');
  const repeated=list([0,0]);
  if(repeated.keys[1]!=='0:1'||repeated.children[1]===saved.children[0])throw Error('insert');
}
viewportRegions.clear();
const mixed=list([1,'1',-0,0,1,1,'1']);
if(mixed.keys.join()!=='1:0,"1":0,0:0,0:1,1:1,1:2,"1":1')throw Error('keys');
viewportRegions.set('viewport-list:9|',{value:{compared:mixed}});
const back=list([0,1,1,1,'1']);
if(!Object.is(back.children[0].x,0)||back.children[3]!==mixed.children[5])throw Error('signed');
"#;
    let ordinary = compared_rows(false).unwrap();
    let script = |src: &str| {
        format!(
            "{}{}{RUNTIME}{src}{check}",
            crate::bindings::EQUALITY,
            crate::bindings::tests::plain_runtime()
        )
    };
    check_edits(
        &ordinary,
        script,
        &[
            (
                "occurrence",
                "index=viewportIndex(prior,part,ordinal)",
                "index=prior?i:undefined",
            ),
            ("rollback", "prior&&prior.values===values", "false"),
            (
                "selector",
                "[prior.selectors[j],selectors[j]]",
                "[prior.selectors[j]]",
            ),
            (
                "subset",
                "for(const i of found)indices.add(i)",
                "indices.add(found[0])",
            ),
            ("subset", ".sort((a,b)=>a-b)", ""),
            (
                "index writes",
                "let ordinal=0;",
                "positions.set(part,i);let ordinal=0;",
            ),
            ("keys", "found.push(i)-1", "found.push(i)"),
            ("insert", "ordinal===0?found:undefined", "found"),
            (
                "signed",
                "Object.is(v,prior.values[index])",
                "v===prior.values[index]",
            ),
            ("snapshot", "before.slice()", "before"),
            ("predecessor", "unit._rows===compared.before&&", ""),
            ("predecessor", "&&unit._slots", ""),
        ],
    );
    check_script(&script(&compared_rows(true).unwrap()), "");
}
#[test]
fn filtered_indexes_follow_the_source_and_release_the_predecessor() {
    let check = r#"
const all=[2,1,2,3],other=all.slice(),identity='viewport-list:5|';
function see(items,selected,source=all){
  const compared=viewportEach(5,[selected],items,x=>x,(x,key)=>[{key,on:x===selected}],[''],source);
  viewportRemember(identity);
  viewportRegions.set(identity,{value:{compared}});
  return compared;
}
see(all,1);
const start=see(all,2);
const narrow=see([3],2);
if(!(narrow.hidden instanceof WeakMap))throw Error('weak');
const saved=narrow.hidden.get(all);
if(saved.before||saved.changes||saved.hidden)throw Error('history');
viewportBegin();
const different=see([2,2],2,other);
if(different.hidden||different.children[1]===start.children[2])throw Error('source');
viewportRollback();
viewportEnd();
const wider=see([2,2,3],2);
if(wider.children[1]!==start.children[2])throw Error('duplicate');
const reset=see(all,1);
if(reset.hidden||reset.positions!==start.positions||reset.children[3]!==start.children[3])throw Error('restore');
if(!reset.children[1].on||reset.children[2].on)throw Error('selector');
see([],1);
viewportForget(identity);
if(see(all,1).children[3]===start.children[3])throw Error('retired');
"#;
    let body = compared_rows(true).unwrap();
    assert!(!compared_rows(false).unwrap().contains("hidden"));
    check_edits(
        &body,
        |source| format!("{RUNTIME}{source}{check}"),
        &[
            ("weak", "new WeakMap(", "new Map("),
            (
                "history",
                "values:source,selectors",
                "...current,values:source,selectors",
            ),
            ("source", "hidden?.get(source)", "hidden?.get(all)"),
            ("duplicate", "if(index===undefined&&full)", "if(false)"),
            (
                "restore",
                "source===values?full:current",
                "false?full:current",
            ),
        ],
    );
}

#[test]
fn seeded_publication_hooks_require_every_anchor() {
    let compiled = contained_plan();
    let plan = Plan::new(&compiled);
    plan.facts.binding_graph.set(true);
    let source = crate::mutation::plan_transaction(&plan);
    for anchor in ["const saved=snapshot();", "}schedule();return verdict;"] {
        check_anchor(&source, anchor, |s| {
            crate::resource::sources::wire(&plan, s, &Default::default(), false, false)
        });
    }
}
