let browserCommands;
/*glides{*/
const gliding=new Set(),scroller=({target})=>target.scrollingElement??target;
addEventListener('scroll',event=>gliding.add(scroller(event)),true);
addEventListener('scrollend',event=>gliding.delete(scroller(event)),true);
/*}else{*//*}glides*/
/*module{*/function turn(body){
  const args=arguments;
/*}else{*/const commitBrowserTurn=turn;
turn=(...args)=>{
/*}module*/  /*ends{*/startMotions();
  /*}else{*//*}ends*/const previous=browserCommands, commands=[];
  /*covered{*/const visit=routeTop()[0];
  commandVisit=null;
  /*}else{*//*}covered*/browserCommands=commands;
  let result;
  try{result=commitBrowserTurn(...args);}
  finally{browserCommands=previous;}
  if(result==='Accepted'){/*loop{*/
    soundCommand.leave();/*}else{*//*}loop*/
    /*glides{*/const moving=[...gliding].map(node=>[node,node.scrollLeft,node.scrollTop]);/*}else{*//*}glides*/
    /*still{*/if(commands.still)/*commit-blur{*/if(previous&&routeBlur.field)previous.still??=commands.still;else /*}else{*//*}commit-blur*/endStill(commands.still);/*}else{*//*}still*/
    /*commit-blur{*/if(previous&&routeBlur.field)previous.push(...commands/*covered{*/.map(([apply,target,key,from=visit])=>[apply,target,key,from])/*}else{*//*}covered*/);else /*}else{*//*}commit-blur*/for(const [apply,target,key/*covered{*/,from=visit/*}else{*//*}covered*/] of commands)/*covered{*/{
      commandVisit=from;
      try/*}else{*//*}covered*//*kept{*/{
      const kept=r._kept, placed=kept?.nodes().map(node=>[node,node.scrollLeft,node.scrollTop])??[];
      apply(target,key);
      for(const [node,left,top] of placed){
        const [x,y]=kept.get(node)??[];
        kept.set(node,[x||node.scrollLeft!==left,y||node.scrollTop!==top]);
      }
    }/*}else{*//*covered{*/{/*}else{*//*}covered*/apply(target,key);/*covered{*/}/*}else{*//*}covered*//*}kept*//*covered{*/
      finally{commandVisit=null;}
    }/*}else{*//*}covered*/
    /*glides{*/
    // Chromium adds the next frame of a smooth scroll to a jump that ends it. A smooth scroll in
    // the same turn must run on.
    if(!commands.some(([,args])=>args?.includes?.('smooth')))for(const [node,x,y] of moving){
      const {scrollLeft:left,scrollTop:top}=node;
      if(left!==x||top!==y)requestAnimationFrame(()=>node.scrollTo({left,top,behavior:'instant'}));
    }
    /*}else{*//*}glides*/
  }
  return result;
};
