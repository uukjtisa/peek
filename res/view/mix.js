// Two players that take turns, so one song flows into the next. For the rest of the page they are one: `a` is always the one that has the song now.
const JOIN=`registerProcessor('peek-join',class extends AudioWorkletProcessor{
constructor(){super();this.p=[null,null];this.port.onmessage=e=>{const d=e.data;if(d.hold!=null)this.p[d.hold]={b:[new Float32Array(sampleRate),new Float32Array(sampleRate)],w:0,r:0,on:false,out:false,t:0};if(d.free!=null)this.p[d.free]=null}}
still(x,k){return Math.abs(x[0][k])<1e-4&&(!x[1]||Math.abs(x[1][k])<1e-4)}
end(x,n){if(!x||!x[0])return 0;let k=n;while(k>0&&this.still(x,k-1))k--;return k}
process(I,O){for(let i=0;i<2;i++){const x=I[i],o=O[i],q=this.p[i],n=o[0].length;if(!q){if(x&&x[0]){o[0].set(x[0]);o[1].set(x[1]||x[0])}continue}
const z=q.b[0].length;let from=0;if(!q.on&&x&&x[0]){while(from<n&&this.still(x,from))from++;if(from<n)q.on=true}
if(q.on)for(let k=from;k<n;k++){q.b[0][q.w%z]=x&&x[0]?x[0][k]:0;q.b[1][q.w%z]=x&&x[0]?(x[1]||x[0])[k]:0;q.w++}
let at=0;if(!q.out){const e=this.end(I[1-i],n);q.t+=n;if(n-e<8&&q.t<sampleRate*.9||!q.on)continue;q.out=true;at=e;this.port.postMessage({i,late:Math.max(0,(q.w-(n-at))/sampleRate)})}
for(let k=at;k<n&&q.r<q.w;k++,q.r++){o[0][k]=q.b[0][q.r%z];o[1][k]=q.b[1][q.r%z]}}return true}});`;
const twoPlayers=()=>{const two=[new Audio,new Audio],on={},both=new Set(['muted','volume','loop']);let cur=0,ctx=null,parts=null,ending=0,lag=.035;
// late: how many seconds what is heard lies behind this player. Only after a song that began exactly at the end of the one before; a jump or a pause ends it
const late=[0,0],punctual=i=>{const l=late[i];late[i]=0;join?.port.postMessage({free:i});return l};let join=null,joining=null;for(const e of two){e.crossOrigin='';e.preload='auto'}
const a=new Proxy({},{get:(_,k)=>{if(Object.hasOwn(on,k))return on[k];const e=two[cur],v=e[k];if(k=='currentTime'&&late[cur])return Math.max(0,v-late[cur]*e.playbackRate);return typeof v=='function'?v.bind(e):v},set:(_,k,v)=>{if(typeof k=='string'&&k.startsWith('on')){on[k]=v;for(const e of two)e[k]=x=>{if(e==two[cur])v?.call(e,x)}}else if(both.has(k))for(const e of two)e[k]=v;else{if(k=='currentTime')punctual(cur);two[cur][k]=v}return true}});two.forEach((e,i)=>e.addEventListener('pause',()=>{if(late[i]&&!e.ended){const l=punctual(i);e.currentTime=Math.max(0,e.currentTime-l*e.playbackRate)}}));
const put=(p,v,s=0)=>{const t=ctx.currentTime,now=p.value;p.cancelScheduledValues(t);p.setValueAtTime(now,t);if(s)p.linearRampToValueAtTime(v,t+s);else p.setValueAtTime(v,t)},UP=Float32Array.from({length:65},(_,i)=>Math.sin(i/64*Math.PI/2)),DOWN=UP.slice().reverse();
const stop=e=>{e.pause();if(e.hasAttribute('src')){e.removeAttribute('src');e.load()}},wait=ms=>new Promise(r=>setTimeout(r,ms));
// How long a player needs from "play" to sound, learned each time
const learnLag=(e,at)=>{const t0=performance.now(),look=()=>{const d=(performance.now()-t0)/1e3;if(e.currentTime>at){const l=d-(e.currentTime-at)/e.playbackRate;if(l>=0&&l<.3)lag=lag*.5+l*.5}else if(d<.6)setTimeout(look,4)};look()};
const me={a,late,get lag(){return lag},get next(){return two[1-cur]},
plug(c,to){ctx=c;parts=two.map((e,i)=>{const s=c.createMediaElementSource(e),l=c.createGain(),f=c.createGain();s.connect(l);l.connect(f);f.connect(to);f.gain.value=i==cur?1:0;return{l:l.gain,f:f.gain,s,in:l}})},
level(v,s=0,other){if(parts)put(parts[other?1-cur:cur].l,v,s)},
// The next song waits in the other player, silent. True once it could start
ready(src,{rate=1,pitch=false,level=1}={}){const e=two[1-cur];clearTimeout(ending);ending=0;stop(e);punctual(1-cur);if(parts){put(parts[1-cur].f,0);put(parts[1-cur].l,level)}e.src=src;e.defaultPlaybackRate=e.playbackRate=rate;e.preservesPitch=pitch;return new Promise(ok=>{e.addEventListener('canplay',()=>ok(true),{once:true});e.addEventListener('error',()=>ok(false),{once:true})})},
// Both players go through one small worker that sits right in the sound. The next song starts a little early and is held back there, and its first sample
// comes out right after the last one of this song. The players' own clocks can't be used for that: for M4A and FLAC they are up to a quarter of a second off
arm(){return joining??=(async()=>{if(!ctx)return;await ctx.audioWorklet.addModule('data:text/javascript;base64,'+btoa(JOIN));const n=new AudioWorkletNode(ctx,'peek-join',{numberOfInputs:2,numberOfOutputs:2,outputChannelCount:[2,2]});n.port.onmessage=e=>{if(e.data.late!=null)late[e.data.i]=e.data.late};parts.forEach((p,i)=>{p.s.connect(n,0,i);p.s.disconnect(p.in);n.connect(p.in,i)});join=n})().catch(()=>{joining=null})},
follow(){const i=cur;if(!join){me.turn({tail:true});return}join.port.postMessage({hold:1-i});late[1-i]=.3;me.turn({tail:true})},
// The other player has the song from here. over: how long both are heard. tail: the old one plays out by itself, it is at its end
turn({over=0,at=0,play=true,tail=false,line}={}){const i=cur,from=two[i],e=two[1-i];cur=1-i;if(at)e.currentTime=at;if(play){e.play().catch(()=>{});learnLag(e,at)}if(parts){const A=parts[i].f,B=parts[1-i].f,t=ctx.currentTime;if(over>.02){A.cancelScheduledValues(t);B.cancelScheduledValues(t);if(line){put(A,0,over);put(B,1,over)}else{A.setValueAtTime(1,t);B.setValueAtTime(0,t);A.setValueCurveAtTime(DOWN,t+.001,over);B.setValueCurveAtTime(UP,t+.001,over)}}else{put(B,1);if(!tail)put(A,0,.02)}}else if(!tail)from.pause();clearTimeout(ending);ending=setTimeout(()=>{ending=0;stop(from)},tail?900:over*1e3+120)},
// The same song from another place, for instance from memory while its file is written: nobody hears the change
async slide(src,o){const going=!a.paused,ok=await me.ready(src,{...o,rate:a.playbackRate,pitch:a.preservesPitch}),e=two[1-cur];if(!ok)return false;if(!going||a.paused){me.turn({at:a.currentTime,play:false});return true}const at=a.currentTime+.5*a.playbackRate;if(at>=a.duration)return false;e.currentTime=at;await new Promise(r=>{e.addEventListener('seeked',r,{once:true});setTimeout(r,1500)});const w=(at-a.currentTime)/a.playbackRate-lag;if(w>0)await wait(w*1e3);if(a.paused)me.turn({at:a.currentTime,play:false});else me.turn({over:.05,line:true});return true}};return me};
