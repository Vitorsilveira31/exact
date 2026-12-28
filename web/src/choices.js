// A `select multiple` whose state is the `selected` attribute of its options. A person's choice
// makes an option ignore that attribute, so the property is set again whenever they differ.
function attachChoices(n,run){
  const differs=o=>o.selected!==o.defaultSelected,differ=()=>[...n.options].some(differs);
  let early=differ();
  const settle=()=>{if(!early)for(const o of n.options)if(differs(o))o.selected=o.defaultSelected;};
  const send=e=>{
    early=false;
    try{run({type:'change',target:{value:n.value},values:Array.from(n.selectedOptions,o=>o.value),stopPropagation:()=>e?.stopPropagation()});}
    finally{settle();}
  };
  // A choice from before the script, or one that the browser restored.
  const check=()=>{
    if(differ()&&!n.matches(':disabled,[inert],[inert] *'))send();
    else{early=false;settle();}
  };
  n.addEventListener('change',send);
  new MutationObserver(settle).observe(n,{subtree:true,childList:true,attributeFilter:['selected']});
  if(early)setTimeout(()=>{if(early)check();});
  // Going back in the history restores a choice after the scripts have run, without an event.
  if(document.readyState!=='complete')addEventListener('pageshow',check,{once:true});
}
