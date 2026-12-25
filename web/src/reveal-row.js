function seek([id,item,block,inline,behavior,,offset],key){
  focusById(id,key,node=>{
    const expected=JSON.stringify(item);
    const match=key=>{
      const raw=windowItemKey(key??'');
      return raw&&raw.slice(0,raw.lastIndexOf(':'))===expected;
    };
    const state=typeof windowLists==='undefined'?null:windowLists.get(node);
    if(!state){
      const row=node.dataset.exactList==='true'&&[...node.children].find(child=>match(child.dataset.k));
      if(!row)return/*development{*/ console.warn(`scrollIntoView: ${id} has no row ${expected}. Pass the id of a virtualized list and the key of one of its rows.`)/*}else{*//*}development*/;
      row.scrollIntoView({block:block??'start',inline:inline??'nearest',behavior:offset?'instant':behavior??'auto'});
      if(offset)node.scrollBy({top:offset,behavior:'instant'});
      return;
    }
    const i=state.next.findIndex(row=>match(row.key));
    if(i<0)return/*development{*/ console.warn(`scrollIntoView: the list ${id} has no row ${expected}.`)/*}else{*//*}development*/;
    windowBand(node,state);
    const {port,rail,offsetAt}=state;
    /*glides{*/
    // The rows between can be unmeasured, so the first destination is an estimate, and any write to
    // the position ends a smooth scroll. Bands leave the position alone until this one rests. It
    // turns to the row's current place near its destination and once the row is measured: a turn in
    // every frame would hold it at its slow start.
    state.glide=null;
    if(state.resize&&(behavior&&behavior!=='auto'?behavior:getComputedStyle(port).scrollBehavior)==='smooth'){
      const {key}=state.next[i];
      let at=i,to,way,last,still=0;
      const here=()=>port===node?port.scrollTop/*padded{*/-state.inset/*}else{*//*}padded*/:-rail.getBoundingClientRect().top;
      const edges=()=>[offsetAt(at),offsetAt(at+1)-port.clientHeight];
      const aim=()=>{
        const [start,end]=edges();
        const top=(block==='end'?end:block==='center'?(start+end)/2:start)+(offset??0);
        return Math.max(0,Math.min(port.scrollHeight-port.clientHeight,port.scrollTop+top-here()));
      };
      const go=(behavior='smooth')=>{
        to=aim();
        way=Math.sign(to-port.scrollTop);
        port.scrollTo({top:to,behavior});
      };
      if(block==='nearest'){
        const [start,end]=edges(),y=here(),above=y<Math.min(start,end);
        if(above||y>Math.max(start,end))block=above===start<end?'start':'end';
      }
      if(block!=='nearest'){
        state.glide=()=>{
          at=state.keys.get(key)??-1;
          const y=port.scrollTop,left=Math.abs(y-to);
          still=y===last?still+1:0;
          last=y;
          // A scroll that rests elsewhere was interrupted. Rows mounted on arrival need a frame to
          // be measured.
          if(at<0||still>(left<1?2:9)){
            state.glide=null;
            /*holds-end{*/if(state.hold){state.seenAt=NaN;state.queue();}/*}else{*//*}holds-end*/
            return;
          }
          const seen=at>=state.first&&at<state.end&&state.measured(key);
          // Rows shorter than their estimate can bring the place behind the scroll. It ends there, or
          // it would show the empty space after the list and come back.
          const ahead=(aim()-y)*way;
          if(ahead<=-1)go('instant');
          else if((seen||Math.min(left,ahead)<port.clientHeight)&&Math.abs(aim()-to)>=1)go();
          state.queue();
        };
        go();
        /*holds-end{*/if(state.hold)windowReveal(state,to);/*}else{*//*}holds-end*/
        state.queue();
        return;
      }
    }
    /*}else{*//*}glides*/function place(){
      const start=offsetAt(i),end=offsetAt(i+1)-port.clientHeight;
      const y=port===node?port.scrollTop/*padded{*/-state.inset/*}else{*//*}padded*/:-rail.getBoundingClientRect().top;
      const nearest=Math.max(Math.min(start,end),Math.min(y,Math.max(start,end)));
      const top=(block==='end'?end:block==='center'?(start+end)/2:block==='nearest'?nearest:start)+(offset??0)/*padded{*/+(port===node?state.inset:0)/*}else{*//*}padded*/;
      (port===node?node:window).scrollTo({top:port===node?top:scrollY+top-y,behavior:behavior??'auto'});
      /*holds-end{*/if(state.hold)windowReveal(state,top);/*}else{*//*}holds-end*/
      windowBand(node,state);
    }
    place();
    // Newly mounted rows can wrap. Settle this band before the next focus command.
    if(state.resize&&behavior!=='smooth'&&!offset&&state.slots.has(i)){
      const sizes=[...state.slots.values()].map(target=>({target,contentRect:{height:parseFloat(getComputedStyle(target).height)}}));
      if(state.resize(sizes)){
        windowBand(node,state);
        place();
      }
    }
  });
}
