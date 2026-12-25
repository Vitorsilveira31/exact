// Check the browser's parsed destination and never print a refused URL.
function outbound([method,title,text,raw]){
  const refuse=why=>console.warn(method+' did nothing. '+why);
  if(navigator.userActivation?.isActive===false)return refuse('Call it directly from a press.');
  try{
    const data={};
    if(title!=null)data.title=title;
    if(text!=null)data.text=text;
    if(raw!=null){
      const url=/^(https?:\/\/[^/]|\/(?!\/))/i.test(raw)&&!/[\\\u0000-\u0020\u007f]/.test(raw)&&new URL(raw,location.href);
      if(!['https:','http:'].includes(url.protocol)||url.username||url.password)throw 0;
      data.url=url.href;
    }
    if(method==='openURL'){
      if(data.url)window.open(data.url,'_blank','noopener,noreferrer');
    }else if(navigator.share){
      // Closing the sheet rejects with an AbortError.
      navigator.share(data).catch(e=>e.name==='AbortError'||refuse(e));
    }else refuse('This browser has no share sheet. Offer copyText where canShare of exactPage() is false.');
  }catch{refuse('Pass a whole http or https URL.');}
}
