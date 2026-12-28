// Each view that the page draws empty since a change of login: the visit that shows it, and whether a
// fetch is under way. Any other visit waits for the view as always.
const regionLate=new Map();
function regionFills(name){
  return turn.bare||regionLate.get(name)?.visit===routeTop()[0];
}
function regionFill(name){
  const row=regionLate.get(name)??{};
  regionLate.set(name,row);
  row.visit=routeTop()[0];
  if(row.asked)return;
  row.asked=true;
  const shown=()=>row.visit===routeTop()[0];
  const draw=()=>{
    row.asked=false;
    if(shown()){accountRedraw();turn(()=>{});}
    if(!row.asked)regionLate.delete(name);
  };
  regionModule(name).then(draw,error=>{
    regionFailed(error,'',false,shown);
    setTimeout(draw,1000);
  });
}
