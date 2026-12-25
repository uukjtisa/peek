// What can be shaped in the music player beyond its ready-made looks. One table, so the panel, its search, "reset", undo and a shared look all know the same things.
// g: its group. t: its name. d: what it is at first, which is the look the user approved. r: from, to, step. o: the choices, n beside each other. f: how a number is shown. m: shown without "Everything". w: more words the search finds it by.
const pct=v=>Math.round(v*100)+'%',secs=v=>v?(+v).toFixed(1)+' s':'Off';
const FEEL={
size:{g:'look',t:'Record size',d:1,r:[.5,1.3,.05],f:pct,m:1,w:'disc cover bigger smaller'},
spin:{g:'look',t:'Turning speed',d:1,r:[0,3,.1],f:v=>v?pct(v):'Still',w:'rotate disc'},
bg:{g:'look',t:'Background',d:'auto',n:3,o:[['auto','By itself'],['cover','Cover'],['cols','Colours'],['own','My picture'],['black','Black']],m:1,w:'wallpaper image'},
blur:{g:'look',t:'Background blur',d:1,r:[0,3,.1],f:v=>v?pct(v):'Sharp'},
dim:{g:'look',t:'Background darkness',d:1,r:[0,1.25,.05],f:pct,w:'bright dark'},
dots:{g:'look',t:'Particles',d:1,r:[0,3,.1],f:v=>v?pct(v):'None',w:'stars dust'},
shake:{g:'look',t:'Shake on hard hits',d:1,r:[0,2,.1],f:v=>v?pct(v):'None',w:'bass kick'},
hasT:{g:'look',t:'Show the title',d:true},hasA:{g:'look',t:'Show the artist',d:true},hasB:{g:'look',t:'Show the album',d:true},

jump:{g:'lyrics',t:'Jump height',d:1,r:[0,2,.1],f:v=>v?pct(v):'None',m:1,w:'bounce up down'},
glow:{g:'lyrics',t:'Glow of the words',d:1,r:[0,1.6,.1],f:v=>v?pct(v):'None',m:1,w:'light shine'},
bigW:{g:'lyrics',t:'Big word',d:'held',n:3,o:[['held','The held one'],['last','The last one'],['none','None']],m:1,w:'large key word'},
bigS:{g:'lyrics',t:'How big',d:1.72,r:[1,2.6,.05],f:v=>pct(v),w:'big word size'},
bigF:{g:'lyrics',t:'Its font',d:'title',n:3,o:[['title','Like the title'],['same','Like the lyrics'],['hand','Handwritten']],w:'big word font italic'},
spot:{g:'lyrics',t:'Light behind the words',d:1,r:[0,2,.1],f:v=>v?pct(v):'None',w:'glow spot'},
come:{g:'lyrics',t:'A line comes',d:'rise',n:3,o:[['rise','Rising'],['drop','Falling in'],['zoom','Growing'],['fade','Fading in'],['voice','With the voice']],w:'appear animation enter'},
leave:{g:'lyrics',t:'A line leaves',d:'light',n:3,o:[['light','As light'],['float','Floating up'],['fall','Falling'],['burst','Bursting'],['fade','Fading']],w:'disappear animation exit'},
loose:{g:'lyrics',t:'Words Peek isn\u2019t sure of',d:'wave',n:4,o:[['wave','Wave'],['hop','Hop'],['sway','Sway'],['guess','Guess them']],m:1,w:'dance timing unsure move lyrics'},
looseM:{g:'lyrics',t:'How much they move',d:1,r:[0,2.4,.1],f:v=>v?pct(v):'Still',w:'dance wave hop sway'},
early:{g:'lyrics',t:'Comes earlier',d:0,r:[0,2.5,.1],f:secs,w:'timing read ahead'},
stay:{g:'lyrics',t:'Stays longer',d:0,r:[0,4,.1],f:secs,w:'timing'},
next:{g:'lyrics',t:'Next line faintly below',d:false,w:'preview upcoming'},
lh:{g:'lyrics',t:'Space between rows',d:1,r:[.75,1.6,.05],f:pct,w:'line height spacing'},
ls:{g:'lyrics',t:'Space between letters',d:0,r:[-.05,.25,.01],f:v=>(v>0?'+':'')+Math.round(v*100),w:'letter spacing'},
gap:{g:'lyrics',t:'Distance to the title',d:1,r:[0,3.5,.1],f:pct,w:'empty space'},
align:{g:'lyrics',t:'Written from',d:'auto',n:4,o:[['auto','By itself'],['start','Left'],['mid','Middle'],['end','Right']],w:'align centre'},
hush:{g:'lyrics',t:'Title steps back',d:1,r:[0,2.4,.1],f:v=>v?pct(v):'Never',w:'dim fade title while singing'},
close:{g:'lyrics',t:'Title closes up in pauses',d:true,w:'gap'},
two:{g:'lyrics',t:'Second voice',d:'in',n:3,o:[['in','Set in'],['end','On the right'],['same','Like the first']],w:'duet'},
sub:{g:'lyrics',t:'Second line underneath',d:true,w:'translation romanised romaji meaning'},
back:{g:'lyrics',t:'Voices in the background',d:true,w:'small backing'},

level:{g:'sound',t:'Same loudness for every song',d:false,m:1,w:'volume replaygain normalise quiet loud'},
cross:{g:'sound',t:'Songs flow into each other',d:0,r:[0,12,.5],f:v=>v?(+v).toFixed(1)+' s':'No gap',m:1,w:'crossfade gapless'},
ease:{g:'sound',t:'Fade on pause and play',d:false,w:'soft'},
own:{g:'sound',t:'Remember speed, pitch and equalizer for this song',d:false,w:'per song'},

fps:{g:'power',t:'Pictures a second',d:'auto',n:4,o:[['auto','By itself'],['all','All'],['60','60'],['30','30']],m:1,w:'smooth frames fps'},
fine:{g:'power',t:'Quality',d:'auto',n:3,o:[['auto','By itself'],['high','High'],['light','Light']],m:1,w:'sharp detail slow'},
batt:{g:'power',t:'Go light on battery',d:true,m:1,w:'laptop power saving'}};
let FNOW={};const F=k=>FNOW[k]??FEEL[k].d,LYF_KEYS=Object.keys(FEEL).filter(k=>FEEL[k].g=='lyrics'),feelKey=()=>LYF_KEYS.map(k=>FNOW[k]??'').join('|');
// Only what the table knows, inside its limits: a look can come from somebody else
const feelOk=f=>Object.fromEntries(Object.entries(f&&typeof f=='object'?f:{}).filter(([k])=>Object.hasOwn(FEEL,k)).map(([k,v])=>{const e=FEEL[k];return[k,e.r?(Number.isFinite(+v)?clamp(+v,e.r[0],e.r[1]):e.d):e.o?(e.o.some(o=>o[0]===v)?v:e.d):!!v]}).filter(([k,v])=>v!==FEEL[k].d));
// How much work a picture may be: 1 full, 0 light. By itself it goes light when this PC can't keep up, or runs on battery
const Pace={slow:0,batt:false,bad:0,good:0,get light(){const q=F('fine');return q=='light'||(this.batt&&F('batt'))||(q=='auto'&&this.slow>0)},get cap(){const f=F('fps');return f=='30'?30:f=='60'?60:f=='all'?0:this.batt&&F('batt')?30:0},
see(ms){if(F('fine')!='auto'||ms>200)return;if(ms>25){this.bad+=ms;this.good=0}else{this.good+=ms;if(this.good>3000)this.bad=0}if(this.bad>1600){this.slow=1;this.bad=0;this.changed?.()}}};
navigator.getBattery?.().then(b=>{const f=()=>{const was=Pace.light;Pace.batt=!b.charging;if(was!=Pace.light)Pace.changed?.()};b.addEventListener('chargingchange',f);f()}).catch(()=>{});
