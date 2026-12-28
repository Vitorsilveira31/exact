// The addresses of the pictures that sources answered. Each is revoked once no resource holds it:
// after a turn that commits, and after its own reply, which can come too late or be refused.
const pictures=new Set();
function dropPictures(){
  if(!pictures.size)return;
  const held=new Set(resources.map(row=>row.value?.[0]));
  for(const src of pictures)if(!held.has(src)){pictures.delete(src);URL.revokeObjectURL(src);}
}
function settlePicture(capability,reply){
  if(reply.picture)pictures.add(reply.picture);
  complete(capability,reply);
  dropPictures();
}
