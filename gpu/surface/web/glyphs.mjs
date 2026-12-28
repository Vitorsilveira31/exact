// Measures and draws text with a 2D canvas, as the Rust trait `Glyphs` asks.
const MONOSPACE='ui-monospace,Menlo,Consolas,"DejaVu Sans Mono","Liberation Mono",monospace';
const EDGE=2;

/** The face with the right slant, then the nearest weight. A browser imitates a style that it is
 * asked for and lacks, so the text asks for the style of the face. */
function nearest(faces,weight,italic) {
  const slanted=faces.filter(face=>face.italic===italic);
  const away=({weight:[light,heavy]})=>Math.max(light-weight,weight-heavy,0);
  return (slanted.length?slanted:faces).reduce((best,face)=>away(face)<away(best)?face:best);
}

export function glyphs(memory,fonts) {
  const decoder=new TextDecoder();
  const canvas=new OffscreenCanvas(256,256),context=canvas.getContext('2d',{willReadFrequently:true});
  let drawn=new Uint8Array();

  const read=(at,length)=>decoder.decode(new Uint8Array(memory().buffer,at,length));
  const use=(family,weight,italic,size)=>{
    const faces=fonts.filter(face=>face.family===family);
    if(faces.length){
      const {weight:[light,heavy],italic:slant}=nearest(faces,weight,italic);
      weight=Math.min(Math.max(weight,light),heavy);
      italic=slant;
    }
    const list=family==='ui-monospace'?MONOSPACE:family==='system-ui'?family:`${JSON.stringify(family)},system-ui`;
    context.font=`${italic?'italic ':''}${weight} ${size}px ${list}`;
  };
  const measure=cluster=>{
    const m=context.measureText(cluster);
    const [left,up,right,down]=[m.actualBoundingBoxLeft,m.actualBoundingBoxAscent,m.actualBoundingBoxRight,m.actualBoundingBoxDescent]
      .map(n=>Math.ceil(n)+EDGE);
    return {left,up,width:left+right,height:up+down};
  };

  return {
    metrics(at,length,weight,italic,size,out) {
      use(read(at,length),weight,italic!==0,size);
      const m=context.measureText('0');
      new Float32Array(memory().buffer,out,3).set([m.width,m.fontBoundingBoxAscent,m.fontBoundingBoxDescent]);
    },
    rasterize(clusterAt,clusterLength,at,length,weight,italic,size,out) {
      const cluster=read(clusterAt,clusterLength),family=read(at,length),result=[0,0,0,0,0];
      use(family,weight,italic!==0,size);
      const {left,up,width,height}=measure(cluster);
      drawn=new Uint8Array();
      if(cluster.trim()&&width>0&&height>0){
        if(width>canvas.width||height>canvas.height){
          // A canvas forgets its font with its size.
          canvas.width=Math.max(width,canvas.width);
          canvas.height=Math.max(height,canvas.height);
          use(family,weight,italic!==0,size);
        }
        context.clearRect(0,0,width,height);
        context.fillStyle='#fff';
        context.fillText(cluster,left,up);
        const {data}=context.getImageData(0,0,width,height);
        let [x0,y0,x1,y1,colors]=[width,height,-1,-1,false];
        for(let y=0,i=0;y<height;y++)for(let x=0;x<width;x++,i+=4){
          if(!data[i+3])continue;
          x0=Math.min(x0,x);x1=Math.max(x1,x);
          y0=Math.min(y0,y);y1=y;
          colors||=(data[i]&data[i+1]&data[i+2])!==255;
        }
        if(x1>=0){
          const [w,h]=[x1-x0+1,y1-y0+1];
          drawn=new Uint8Array(w*h*(colors?4:1));
          for(let y=0,to=0;y<h;y++)for(let x=0;x<w;x++){
            const from=((y0+y)*width+x0+x)*4,alpha=data[from+3];
            // The canvas answers straight alpha.
            if(colors)for(let c=0;c<3;c++)drawn[to++]=Math.round(data[from+c]*alpha/255);
            drawn[to++]=alpha;
          }
          result.splice(0,5,w,h,x0-left,up-y0,Number(colors));
        }
      }
      new Int32Array(memory().buffer,out,5).set(result);
      return drawn.length;
    },
    pixels(out) {
      new Uint8Array(memory().buffer,out,drawn.length).set(drawn);
      drawn=new Uint8Array();
    },
  };
}
