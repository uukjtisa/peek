// The print window over a website: Peek makes the page into a PDF for the preview, and prints the page itself.
document.body.style.cssText='background:var(--bg) url(https://print.peekfile/back) 0 0/cover no-repeat';V.hidden=true;
const waiting={};let asks=0;heard.doc=m=>{const w=waiting[m.n];delete waiting[m.n];w?.(m)};
PRINT.open({name:C.name,doc:async o=>{const n=++asks,m=await new Promise(r=>{waiting[n]=r;send('print-doc',{o,n})});if(!m.ok)throw Error('no pages');return(await pdfTools()).open({url:'https://print.peekfile/doc?'+m.at}).promise},done:t=>send('tell',{text:t}),closed:()=>send('print-shut')});
