// The rules of chess: every legal move, check, mate and the kinds of draw. Squares are 0 (a8) to 63 (h1). A position: b (64 letters, '' empty), w (white to move), c (castling KQkq), e (en passant square or -1), h (half moves), n (move number)
'use strict';
const Rules=(()=>{const START='rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1',sq=i=>'abcdefgh'[i&7]+(8-(i>>3)),at=s=>s.charCodeAt(0)-97+(8-s[1])*8,white=p=>p&&p<'a',N=[[1,2],[2,1],[-1,2],[-2,1],[1,-2],[2,-1],[-1,-2],[-2,-1]],D=[[1,1],[1,-1],[-1,1],[-1,-1]],S=[[1,0],[-1,0],[0,1],[0,-1]],K=[...D,...S];
const read=f=>{const[a,w,c,e,h,n]=f.split(' '),b=[];for(const x of a.replace(/\//g,''))if(x>'0'&&x<'9')for(let i=0;i<+x;i++)b.push('');else b.push(x);return{b,w:w=='w',c:c=='-'?'':c,e:e=='-'?-1:at(e),h:+h||0,n:+n||1}};
const write=p=>{let o='';for(let r=0;r<8;r++){let g=0;for(let f=0;f<8;f++){const x=p.b[r*8+f];if(x){o+=(g||'')+x;g=0}else g++}o+=(g||'')+(r<7?'/':'')}return[o,p.w?'w':'b',p.c||'-',p.e<0?'-':sq(p.e),p.h,p.n].join(' ')};
const on=(x,y)=>x>=0&&x<8&&y>=0&&y<8;
// Is square i attacked by that side?
function hit(b,i,byWhite){const x=i&7,y=i>>3,is=(p,k)=>p&&white(p)==byWhite&&k.includes(p.toLowerCase());for(const[dx,dy]of N)if(on(x+dx,y+dy)&&is(b[(y+dy)*8+x+dx],'n'))return true;for(const[dx,dy]of K)if(on(x+dx,y+dy)&&is(b[(y+dy)*8+x+dx],'k'))return true;const d=byWhite?1:-1;for(const dx of[-1,1])if(on(x+dx,y+d)&&is(b[(y+d)*8+x+dx],'p'))return true;
for(const[L,k]of[[D,'bq'],[S,'rq']])for(const[dx,dy]of L)for(let u=x+dx,v=y+dy;on(u,v);u+=dx,v+=dy){const p=b[v*8+u];if(p){if(is(p,k))return true;break}}return false}
const king=(b,w)=>b.indexOf(w?'K':'k'),check=p=>hit(p.b,king(p.b,p.w),!p.w);
function raw(p){const o=[],{b,w}=p,put=(f,t,k)=>o.push({f,t,p:b[f],x:k=='e'?(w?'p':'P'):b[t],k});for(let i=0;i<64;i++){const c=b[i];if(!c||white(c)!=w)continue;const x=i&7,y=i>>3,t=c.toLowerCase();
if(t=='p'){const d=w?-1:1,one=i+8*d,go=(to,k)=>{if(to<8||to>55)for(const q of'qrbn')o.push({f:i,t:to,p:c,x:b[to],k,q:w?q.toUpperCase():q});else put(i,to,k)};if(!b[one]){go(one);if(y==(w?6:1)&&!b[one+8*d])put(i,one+8*d,'2')}for(const dx of[-1,1])if(on(x+dx,y+d)){const to=one+dx;if(b[to]&&white(b[to])!=w)go(to);else if(to==p.e)put(i,to,'e')}}
else if(t=='n'||t=='k'){for(const[dx,dy]of t=='n'?N:K)if(on(x+dx,y+dy)){const to=(y+dy)*8+x+dx;if(!b[to]||white(b[to])!=w)put(i,to)}if(t=='k'){const h=w?60:4;if(i==h&&!hit(b,h,!w)){if(p.c.includes(w?'K':'k')&&!b[h+1]&&!b[h+2]&&!hit(b,h+1,!w))put(h,h+2,'K');if(p.c.includes(w?'Q':'q')&&!b[h-1]&&!b[h-2]&&!b[h-3]&&!hit(b,h-1,!w))put(h,h-2,'Q')}}}
else for(const[dx,dy]of t=='b'?D:t=='r'?S:K)for(let u=x+dx,v=y+dy;on(u,v);u+=dx,v+=dy){const to=v*8+u;if(b[to]){if(white(b[to])!=w)put(i,to);break}put(i,to)}}return o}
function make(p,m){const b=p.b.slice();b[m.t]=m.q||m.p;b[m.f]='';if(m.k=='e')b[m.t+(p.w?8:-8)]='';if(m.k=='K'){b[m.t-1]=b[m.t+1];b[m.t+1]=''}if(m.k=='Q'){b[m.t+1]=b[m.t-2];b[m.t-2]=''}let c=p.c;for(const[s,k]of[[60,'KQ'],[4,'kq'],[63,'K'],[56,'Q'],[7,'k'],[0,'q']])if(m.f==s||m.t==s)for(const z of k)c=c.replace(z,'');return{b,w:!p.w,c,e:m.k=='2'?(m.f+m.t)/2:-1,h:m.x||m.p.toLowerCase()=='p'?0:p.h+1,n:p.n+(p.w?0:1)}}
const moves=p=>raw(p).filter(m=>{const q=make(p,m);return!hit(q.b,king(q.b,p.w),!p.w)}),uci=m=>sq(m.f)+sq(m.t)+(m.q||'').toLowerCase();
// The way moves are written: Nbd2, exd5, O-O, e8=Q#
function san(p,m){let s;if(m.k=='K')s='O-O';else if(m.k=='Q')s='O-O-O';else{const t=m.p.toUpperCase();if(t=='P')s=(m.x?sq(m.f)[0]+'x':'')+sq(m.t)+(m.q?'='+m.q.toUpperCase():'');else{const o=moves(p).filter(k=>k.p==m.p&&k.t==m.t&&k.f!=m.f);let d='';if(o.length)d=!o.some(k=>(k.f&7)==(m.f&7))?sq(m.f)[0]:!o.some(k=>k.f>>3==m.f>>3)?sq(m.f)[1]:sq(m.f);s=t+d+(m.x?'x':'')+sq(m.t)}}const q=make(p,m);return s+(check(q)?moves(q).length?'+':'#':'')}
const same=p=>write(p).split(' ').slice(0,4).join(' ');
// How it stands: '' goes on, or why it ended. before: every position so far
function end(p,before=[]){if(!moves(p).length)return check(p)?'mate':'stalemate';if(p.h>=100)return'fifty';const k=same(p);if(before.filter(x=>x==k).length>=3)return'three';const r=p.b.map((x,i)=>[x,i]).filter(a=>a[0]&&!'kK'.includes(a[0]));if(!r.length||r.length==1&&'bBnN'.includes(r[0][0]))return'few';if(r.every(a=>'bB'.includes(a[0]))&&new Set(r.map(a=>((a[1]&7)+(a[1]>>3))&1)).size==1)return'few';return''}
return{START,read,write,moves,make,san,uci,check,end,same,sq,at,white}})();
if(typeof module!='undefined')module.exports=Rules;
