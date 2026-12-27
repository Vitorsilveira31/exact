import assert from 'node:assert/strict';

// Same response cases as requests_graphql_operations_and_errors_match_engine
// in web/tests/sources-requests.rs. Run actual reads, writes and refreshes.
export async function graphql(check) {
  const data={answer:{title:'reply'},rename:{title:'renamed'}};
  const cases=[
    [{data},''],
    [{errors:[{message:'No such answer',extensions:{code:'NOT_FOUND'}},{message:'second'}],data:null},'No such answer|NOT_FOUND|NOT_FOUND'],
    [{errors:[{message:'Unavailable',extensions:{errorCode:'PLAN_REQUIRED'}}],data},'Unavailable|PLAN_REQUIRED|PLAN_REQUIRED'],
    [{errors:[{message:'First',extensions:{code:'PRIMARY',errorCode:'SECONDARY'}}]},'First|PRIMARY|PRIMARY'],
    [{errors:[{message:'Missing',extensions:{code:'',errorCode:'ABSENT'}}]},'Missing|ABSENT|ABSENT'],
    [{errors:[{message:'Invalid',extensions:{code:7,errorCode:'RESTRICTED'}}]},'Invalid|RESTRICTED|RESTRICTED'],
    [{errors:[{message:'Invalid',extensions:{errorCode:7}},{extensions:{code:'SECOND'}}]},'Invalid||error'],
    [{errors:[{extensions:{code:7}}],data},'the GraphQL operation failed||error'],
    [{errors:[{message:'Empty',extensions:{code:'',errorCode:''}}]},'Empty||error'],
    [{errors:[{message:'Bare'}]},'Bare||error'],
    [{errors:[],data},''],
    [{reason:'DENIED',errors:[{extensions:{errorCode:'OTHER'}}]},'HTTP 403 from https://requests.example|DENIED|DENIED',403],
  ];
  let index=0;
  const sent=[];
  await check('request-graphql',async (get,page)=>{
    const shows=(id,value)=>page.waitForFunction(([id,value])=>
      document.querySelector('[data-testid="'+id+'"]')?.textContent===value,[id,value]);
    for (;index<cases.length;index++) {
      const failure=cases[index][1];
      if (index) await page.reload();
      await shows('reading','false');
      assert.equal(await get('failure').textContent(),failure?'read: '+failure:'');
      assert.equal(await get('answer').textContent(),failure?'':'reply');
      await get('save').click();
      if (failure) await shows('broken','write: '+failure);
      else await shows('saved','renamed');
      // A failed write also reconciles the read in the original engine.
      await shows('reading','false');
      assert.equal(sent.length,3);
      assert.equal(sent[0].method(),'POST');
      assert.equal(sent[0].headers()['x-client'],'page');
      assert.deepEqual(sent[0].postDataJSON(),{
        query:'query($first: Int!) { answer(first: $first, note: "</script>") { title } }',
        variables:{first:24}
      });
      assert.deepEqual(sent[1].postDataJSON(),{
        query:'mutation($title: String!) { rename(title: $title) { title } }',variables:{title:'next'}
      });
      assert.equal(sent[2].postData(),sent[0].postData());
      sent.length=0;
    }
  },'web/tests',page=>page.route('https://requests.example/graphql',route=>{
    const [json,,status=200]=cases[index];
    sent.push(route.request());
    return route.fulfill({json,status,headers:{'Access-Control-Allow-Origin':'*'}});
  }));
}
