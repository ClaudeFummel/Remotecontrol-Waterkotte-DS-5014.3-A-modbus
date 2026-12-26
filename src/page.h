#pragma once
#include <Arduino.h>
const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Waterkotte Heizung</title><style>
:root{--bg:#f4f4f1;--card:#fff;--ink:#1b1b19;--mute:#66655f;--line:#e3e2dc;--warn:#8a4b00;--warnbg:#fff1dc;--s1:#257de0;--s2:#f47230;--ok:#2b7a42;--okbg:#e4f4e7;--im:#e1effc}
@media(prefers-color-scheme:dark){:root{--bg:#161615;--card:#21211f;--ink:#f1f0ea;--mute:#a5a399;--line:#383733;--warn:#ffc27a;--warnbg:#3b2a14;--s1:#338ced;--s2:#e76624;--ok:#6cc987;--okbg:#18301f;--im:#1b3349}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.45 system-ui,sans-serif}
main{max-width:1180px;margin:auto;padding:16px}h1{font-size:22px;margin:0}h2{font-size:16px;margin:0 0 6px}
header{display:flex;flex-wrap:wrap;gap:4px 16px;align-items:baseline;margin-bottom:14px}#st{color:var(--mute);font-size:14px}
#lcd{font:16px/1.4 ui-monospace,Consolas,monospace;background:var(--card);border:1px solid var(--line);border-radius:8px;padding:10px 14px;white-space:pre-wrap;margin-bottom:12px}
#tiles{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:12px;margin-bottom:16px}
.t,.g{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:12px 14px}
.t b{display:block;font-size:28px;font-weight:600;line-height:1.25;white-space:nowrap}.t span,.t small{color:var(--mute);font-size:14px;display:block}
.t small.w,.w{color:var(--warn)}.t.w{background:var(--warnbg);border-color:var(--warn)}
#q{font:inherit;width:100%;max-width:340px;padding:9px 12px;border:1px solid var(--line);border-radius:8px;background:var(--card);color:var(--ink);margin-bottom:14px}
#gs{columns:3 340px;column-gap:14px}.g{break-inside:avoid;margin-bottom:14px}table{width:100%;border-collapse:collapse}
td{padding:5px 0;border-top:1px solid var(--line);vertical-align:top}td+td{text-align:right;padding-left:12px;font-variant-numeric:tabular-nums;overflow-wrap:anywhere}
.old{color:var(--mute)}details{margin:10px 0 30px}summary{cursor:pointer;padding:8px 0}
button{font:inherit;padding:9px 13px;margin:0 6px 6px 0;border:1px solid var(--line);border-radius:8px;background:var(--card);color:var(--ink);cursor:pointer}
:focus-visible{outline:2px solid currentColor;outline-offset:2px}#o{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:12px;white-space:pre-wrap;overflow-wrap:anywhere;font-size:14px}#o:empty{display:none}
.box{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:14px;margin-bottom:16px}
#heat{display:flex;flex-wrap:wrap;gap:10px 22px;align-items:center}#heat p{margin:0;color:var(--mute);font-size:14px;flex:1 1 260px}
.step{display:flex;align-items:center;gap:10px}.step b{font-size:28px;font-weight:600;min-width:112px;text-align:center;white-space:nowrap}.step button{font-size:20px;min-width:48px;margin:0}
button.main{background:var(--ink);color:var(--card);border-color:var(--ink)}button.go{background:var(--okbg);border:2px solid var(--ok);font-weight:600}.pw{display:flex;flex-wrap:wrap;gap:10px 28px;align-items:center}.pw span{display:flex;gap:10px;align-items:center}.pw button,#lk button{margin:0}#q2{margin-left:auto}#lk{display:flex;flex-wrap:wrap;gap:8px 16px;align-items:center;margin-top:12px;padding:10px 12px;border:1px solid var(--warn);border-radius:8px;background:var(--warnbg);color:var(--warn)}#lk span{flex:1 1 240px}#pm{font-size:14px;margin-top:8px}#pk{margin:10px 0 0;font-size:14px;color:var(--warn)}#pm:empty{display:none}.pill{flex:none;font-size:14px;font-weight:600;padding:3px 11px;border-radius:99px;border:1px solid var(--warn);background:var(--warnbg);color:var(--warn)}.pill.on{border-color:var(--ok);background:var(--okbg);color:var(--ok)}tr.im td{background:var(--im);padding-left:8px;padding-right:8px}tr.im td:first-child{border-radius:4px 0 0 4px}tr.im td:last-child{border-radius:0 4px 4px 0}.key{display:inline-block;margin:0 0 14px 10px;font-size:14px;color:var(--mute)}.key i{display:inline-block;width:14px;height:14px;border-radius:3px;background:var(--im);border:1px solid var(--s1);vertical-align:-2px;margin-right:6px}button:disabled{opacity:.45;cursor:default}button[aria-pressed=true]{background:var(--ink);color:var(--card)}
.sum{flex:1 1 100%;display:grid;grid-template-columns:1.25fr auto 1fr auto 1.15fr auto 1.15fr;gap:8px;align-items:stretch}.sum>i{align-self:center;text-align:center;font:600 22px/1 system-ui;color:var(--mute);min-width:14px}
.f{border:1px solid var(--line);border-radius:8px;padding:10px 12px;display:flex;flex-direction:column;gap:4px}.f span{font-size:14px}.f small{font-size:13px;color:var(--mute)}.f>b{font-size:28px;font-weight:600;line-height:1.7;white-space:nowrap}.f.go{background:var(--okbg);border:2px solid var(--ok)}.f.go span{font-weight:600}.f.go .step{gap:4px;justify-content:space-between}.f.go .step b{min-width:0}.f small.w{color:var(--warn)}
@media(max-width:900px){.sum{grid-template-columns:1fr}.f>b{line-height:1.3}.sum>i:empty{display:none}}
#hm{flex-basis:100%;font-size:14px}#hm:empty{display:none}.row{display:flex;flex-wrap:wrap;gap:6px;align-items:center;margin-bottom:10px}.row h2{margin:0 10px 0 0;font-size:18px}.row button{margin:0}.lk{margin-left:auto;font-size:14px;color:var(--mute)}.lk a{color:var(--ink)}
#dc{margin-bottom:14px}#cs{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,420px),1fr));gap:14px;margin-bottom:18px}.c{position:relative;background:var(--card);border:1px solid var(--line);border-radius:8px;padding:12px 14px;min-width:0}
.lg{display:flex;flex-wrap:wrap;gap:2px 14px;font-size:14px;color:var(--mute);min-height:21px}.lg i,.tip i{display:inline-block;width:16px;border-top:2px solid;vertical-align:middle;margin-right:6px}
.c svg{display:block;width:100%;height:190px;touch-action:pan-y}.c text{fill:var(--mute);font-size:12px}
.tip{position:absolute;pointer-events:none;background:var(--card);border:1px solid var(--line);border-radius:6px;padding:6px 9px;font-size:13px;color:var(--mute);white-space:nowrap;box-shadow:0 2px 8px #0003;top:44px}.tip b{color:var(--ink)}[hidden]{display:none!important}
.day{position:relative;height:12px;background:var(--line);border-radius:4px;margin:8px 0 3px}.day i{position:absolute;top:0;bottom:0;background:var(--s1);border-radius:4px}.day u{position:absolute;top:-4px;bottom:-4px;width:2px;background:var(--ink)}
.dl{display:flex;justify-content:space-between;color:var(--mute);font-size:12px}.pl{flex:1 1 100%}.pl p{margin:0;font-size:15px;color:var(--ink)}#heat .pl p{color:var(--ink);font-size:15px}.ev{display:flex;flex-wrap:wrap;gap:8px 16px;align-items:center}.ev p{flex:1 1 260px;white-space:pre-line}#ww{display:flex;flex-wrap:wrap;gap:10px 22px;align-items:center}#ww>p{margin:0;color:var(--mute);font-size:14px;flex:1 1 260px}#wm{flex-basis:100%;font-size:14px}#wm:empty{display:none}
#lg{padding:2px 14px;margin-bottom:12px}#ll{max-height:340px;overflow:auto;margin-bottom:10px}#ll div{padding:7px 0;border-top:1px solid var(--line);font-size:14px}#ll b{font-weight:600}#ll span{color:var(--mute);display:block}
</style></head><body><main>
<header><h1>Waterkotte Heizung</h1><div id="st" role="status">Lade...</div></header>
<div id="lcd" aria-label="Anzeige der Heizung">...</div><details id="lg" class="box"><summary id="ls">Protokoll der Änderungen</summary><div id="ll"></div></details><div id="tiles"></div>
<section id="pwb" class="box"><h2>Ein und Aus</h2><div class="pw"><span><b id="p0" class="pill" hidden></b><button id="q0" disabled>–</button></span><span><b id="p1" class="pill" hidden></b><button id="q1" disabled>–</button></span><button id="q2" disabled>–</button></div>
<div id="lk" hidden><span id="lt"></span><button id="lq">Sperre aufheben</button></div><p id="pk" hidden>⚠ Der Kompressor läuft noch. Nach einem Start läuft er mindestens rund 10 Minuten, dann stoppt er von selbst.</p><div id="pm" role="status"></div></section>
<section id="heat" class="box"><h2 style="flex:1 1 100%;margin:0">Heizung</h2><div class="sum"><div class="f go"><span>Sollwert Temperatur</span><div class="step"><button id="hd" aria-label="Kälter">−</button><b id="ht" aria-live="polite">–</b><button id="hu" aria-label="Wärmer">+</button></div><small>Hier stellst du ein</small></div><i>+</i>
<div class="f"><span>Aufschlag fürs Wetter</span><b id="fa">–</b><small id="fs"></small></div><i>=</i><div class="f"><span>Errechneter Sollwert Rücklauf</span><b id="fr">–</b><small id="fn"></small></div><i></i><div class="f"><span>Sollwert Rücklauf am Display</span><b id="fd">–</b><small id="fc"></small></div></div>
<p id="hx"></p><div><button id="hs" class="main" disabled>Übernehmen</button></div><div class="pl ev"><b id="ap" class="pill" hidden></b><p id="ax"></p><button id="ab" hidden></button></div><div class="pl" id="hp"><p></p><div class="day"></div><div class="dl"><span>0</span><span>6</span><span>12</span><span>18</span><span>24 Uhr</span></div></div><div id="hm" role="status"></div></section>
<section id="ww" class="box"><div><h2>Warmwasser</h2><button id="wb" class="go" disabled>Jetzt heizen (30 min)</button><button id="wc" hidden>Abbrechen</button></div>
<p id="wx"></p><div class="pl" id="wp"><p></p><div class="day"></div><div class="dl"><span>0</span><span>6</span><span>12</span><span>18</span><span>24 Uhr</span></div></div><div class="pl ev"><b id="ep" class="pill" hidden></b><p id="ex"></p><button id="eb" hidden></button></div><div id="wm" role="status"></div></section>
<div class="row"><h2>Verlauf</h2><span id="rg" class="row" style="margin:0"></span><span class="lk">Als Tabelle: <a href="/log.csv">Minuten (20 Tage)</a> · <a href="/log.csv?art=stunden">Stunden (1,5 Jahre)</a> · <a href="/log.csv?art=tage">Strom pro Tag (4 Jahre)</a></span></div><div id="dc" class="c"></div><div id="cs"></div>
<input id="q" type="search" placeholder="Wert suchen" aria-label="Wert suchen"><span class="key"><i></i>Die wichtigsten Werte</span><div id="gs"></div>
<details><summary>Werkzeuge und Diagnose</summary>
<button onclick="go('status')">Status</button><button onclick="go('wifi')">WLAN-Empfang</button><button onclick="go('restart',1)">ESP32 neu starten</button><button onclick="live()">Schleifentest (Heizung ab)</button><button onclick="go('diag')">Leitungsdiagnose (Heizung ab)</button><button onclick="go('probe')">Baudraten probieren</button><pre id="o"></pre></details>
</main><script>
const $=i=>document.getElementById(i),SENS=['Druck Verdampfer','Druck Kondensator','Rücklauf','Vorlauf','Quelle Ein','Quelle Aus','Saugleitung','Außentemperatur','Warmwasser','Raum / Solarrücklauf','Schwimmbecken','Solarkollektor','Kollektor Rücklauf'];
const BITS={2913:SENS,4993:SENS,3633:SENS,3697:SENS,5009:SENS,4977:SENS,5025:SENS,
3569:['Hochdruck','Niederdruck','Kompressor/Motor','Quellenpumpe','Nasslauf','Phase/Drehfeld'],
3585:['Quelle Aus zu kalt','Externe Abschaltung','Schalthäufigkeit','Quelle Aus Fehler','Kondensatordruck zu hoch'],
3601:['Verdampfer zu kalt','Quelle Aus zu kalt','Quelle Ein/Aus Differenz','Quelle Aus/Verdampfer Differenz'],
3617:['Vorlauf/Rücklauf Differenz zu klein','Vorlauf/Rücklauf Differenz zu groß','Kondensator/Vorlauf Differenz'],
3649:['Handbetrieb','Heizbetrieb','Warmwasser','Schwimmbecken','Kompressor 1','Kompressor 2']};
BITS[3665]=BITS[3601];BITS[3681]=BITS[3617];BITS[3713]=BITS[3649];
const DAYS=['Mo','Di','Mi','Do','Fr','Sa','So'];
let ver='',dy=null,au=null,pw=null,meta=null,D={},on=0;
const num=(v,n)=>v.toLocaleString('de-AT',{minimumFractionDigits:n,maximumFractionDigits:n});
function txt(m){let x=D[m.r];if(!x)return'–';let v=x[0];
if(m.t=='f')return num(v,m.u=='h'?0:m.u=='°C'||m.u=='K'||m.u=='%'?1:2)+(m.u?' '+m.u:'');
if(m.t=='j')return v?'ja':'nein';if(m.t=='o')return v?'ein':'aus';
if(m.t=='d'&&v.startsWith('00.'))return'kein Eintrag';if(m.t=='b'||m.t=='c'){if(!v&&BITS[m.r])return'keine';if(v==4095&&BITS[m.r])return'alle';if(v==8191&&BITS[m.r])return'alle';
if(m.r==1873)return DAYS.filter((d,i)=>v>>i&1).join(' ')||'aus';let b=[...Array(16).keys()].filter(i=>v>>i&1);
return BITS[m.r]?b.map(i=>BITS[m.r][i]||'Bit '+(i+1)).join(', '):v.toString(2).padStart(8,'0')}
if(typeof v=='string')return v.trim()||'–';return v+(m.u?' '+m.u:'')}
const by=r=>meta.find(m=>m.r==r),T=r=>txt(by(r));
function tile(n,v,s,w){let d=document.createElement('div');d.className='t'+(w?' w':'');for(let[e,x,c]of[['span',n],['b',v],['small',s,w?'w':'']]){let k=document.createElement(e);k.textContent=x||'';if(c)k.className=c;d.append(k)}return d}
function draw(){let bad=D[4993]&&D[4993][0]>>7&1;
$('lcd').textContent=T(5521)+'\n'+T(5649);
$('tiles').replaceChildren(au&&au[1]!=null?tile('Außentemperatur',num(au[1],1)+' °C','Schnitt 24 Std: '+num(au[2],1)+'\u00a0°C'):tile('Außentemperatur',T(433),bad?'⚠ Fühler defekt, Wert unbrauchbar':'',bad),tile('Rücklauf',T(561),'Soll '+T(529)),tile('Warmwasser',T(657),'Soll '+T(625)),tile('Strom gerade',pw==null?'–':pw<1000?num(pw,0)+' W':num(pw/1000,2)+' kW',pw==null?'Shelly nicht erreichbar':'gemessen vom Shelly'),tile('Strom heute',dy&&dy[0]!=null?num(dy[0]/1000,1)+' kWh':'–',dy&&dy[1]!=null?'Gestern '+num(dy[1]/1000,1)+' kWh':''));heat();
for(let m of meta){m.c.textContent=txt(m);m.c.className=D[m.r]&&D[m.r][1]>600?'old':'';m.c.title=D[m.r]?'vor '+D[m.r][1]+' s gelesen, Register '+m.r:'Register '+m.r+', noch nicht gelesen'}}
// Heizung: Sollwert Temperatur (stellt der Benutzer ein) + Aufschlag fuers Wetter = Sollwert Ruecklauf (Register 1089, Display).
const off=()=>D[1121]&&D[1057]?D[1121][0]*D[1057][0]/100:0;  // rechnet der Regler selbst dazu, normal 0
const LO=20,HI=30,RMIN=20,RMAX=32.5;let want=null,busy=0,cd=0,ct=0;
const hf=x=>Math.round(x*2)/2,sg=x=>(x>0?'+':x<0?'−':'')+num(Math.abs(x),1);
function heat(){let b=D[1089];if(!b||!au||au[3]==null)return;let[on,t,m,s,ad,f]=au;if(want==s&&!busy)want=null;let w=want??s,ch=w!=s,sum=ch?hf(w+ad):w+ad,r=Math.min(RMAX,Math.max(RMIN,sum)),same=Math.abs(b[0]+off()-r)<.05;
$('ht').textContent=num(w,1)+' °C';$('fa').textContent=sg(ad)+' °C';$('fr').textContent=num(r,1)+' °C';$('fd').textContent=num(b[0],1)+' °C';
$('fs').textContent=!on?'Automatik aus, bleibt fest':f?'⚠ Keine Wetterdaten, Standardwert':m==null?'Wartet auf Wetterdaten':'Schnitt 24 Std: '+num(m,1)+'\u00a0°C';
$('fn').textContent=r!=sum?'Auf '+num(r,1)+' °C begrenzt':'Danach wird geheizt';
$('fc').textContent=ch?'Folgt nach "Übernehmen"':same?'✔ Stimmt überein':'⚠ Weicht ab, wird in Kürze angeglichen';$('fc').className=ch||same?'':'w';
$('hx').textContent='Rücklauf gerade: '+T(561)+(D[4945]&&D[4945][0]&64?' (Warmwasser wird gemacht)':'')+'.';
$('hd').disabled=busy||w<=LO;$('hu').disabled=busy||w>=HI;$('hs').disabled=busy||!ch;$('hs').textContent=cd&&ch?'Übernehmen ('+cd+')':'Übernehmen';
$('ab').hidden=false;$('ab').textContent=on?'Ausschalten':'Einschalten';pill('ap','Automatik',on);$('ax').textContent=on?'Der Aufschlag folgt der Außentemperatur (Open-Meteo): 0,25 °C pro Grad unter 10 °C.':'Der Aufschlag bleibt bei '+sg(ad)+' °C stehen.'}
$('ab').onclick=async()=>{let v=au[0]?0:1;try{let r=await fetch('/auto?on='+v,{method:'POST',headers:{'X-Heizung':'1'}});if(r.ok)au[0]=v;$('hm').textContent=(r.ok?'✔ ':'⚠ ')+await r.text()}catch(e){$('hm').textContent='⚠ ESP32 nicht erreichbar'}heat()};
// Nach jeder Aenderung zaehlt der Knopf 5 Sekunden herunter und uebernimmt dann selbst. Jeder weitere Klick beginnt neu.
function count(){clearInterval(ct);cd=want!=null&&want!=au[3]?5:0;$('hm').textContent='';heat();if(cd)ct=setInterval(()=>{if(--cd<=0)$('hs').onclick();else heat()},1000)}
function mv(d){let w=want??au[3],h=hf(w);want=Math.min(HI,Math.max(LO,(h-w)*d>0?h:h+d));count()}
$('hd').onclick=()=>mv(-.5);$('hu').onclick=()=>mv(.5);
$('hs').onclick=async()=>{clearInterval(ct);cd=0;let v=want;if(v==null||busy)return;busy=1;heat();$('hm').textContent='Wird übertragen...';try{let r=await fetch('/soll?value='+v,{method:'POST',headers:{'X-Heizung':'1'}});$('hm').textContent=(r.ok?'✔ ':'⚠ ')+await r.text();
if(r.ok){let o=off(),n=Math.min(RMAX,Math.max(RMIN,hf(v+au[4])))-o,d=n-D[1089][0];for(let k of[529,1217,1089])if(D[k])D[k][0]+=d;au[3]=v}}catch(e){$('hm').textContent='⚠ ESP32 nicht erreichbar'}busy=0;want=null;heat()};
const pill=(i,n,on)=>{let e=$(i);e.hidden=false;e.className='pill'+(on?' on':'');e.textContent=n+(on?' EIN':' AUS')};
const mi=t=>+t.slice(0,2)*60+ +t.slice(3,5);
// Ein und Aus. po = Antwort von /power, hand = Schalter des Benutzers, lock = Notstrom-Sperre
let po=null,pb=0;const PN=['Heizung','Warmwasser'];
function pow(){if(!po||po.heat==null)return;let st=[po.heat,po.water],hd=[po.handHeat,po.handWater],L=PN.filter((n,i)=>[po.lockHeat,po.lockWater][i]);
for(let i of[0,1]){pill('p'+i,PN[i],st[i]);$('q'+i).textContent=hd[i]?'Ausschalten':'Einschalten';$('q'+i).setAttribute('aria-label',PN[i]+(hd[i]?' ausschalten':' einschalten'))}
$('q2').textContent=hd[0]||hd[1]?'Beides ausschalten':'Beides einschalten';for(let k of['q0','q1','q2','lq'])$(k).disabled=!!pb;
$('pk').hidden=!(po.compressor&&!po.heat&&!po.water);$('q0').hidden=!!po.lockHeat;$('q1').hidden=!!po.lockWater;$('q2').hidden=!!L.length;$('lk').hidden=!L.length;$('lt').textContent='⚠ Notstrom-Sperre: '+L.join(' und ')+' gesperrt'+(po.lockMinutes!=null?', noch '+po.lockMinutes+' min.':', bis sie aufgehoben wird.');
if(po.pending&&!pb)$('pm').textContent='⚠ Noch nicht bestätigt, wird weiter versucht.';else if($('pm').textContent.startsWith('⚠ Noch nicht best'))$('pm').textContent=''}
async function sw(u,t,q){if(q&&!confirm(q))return;pb=1;$('pm').textContent='Wird übertragen...';pow();try{let r=await fetch(u,{method:'POST',headers:{'X-Heizung':'1'}}),j=await r.json();if(j.heat!=null)po=j;$('pm').textContent=r.ok?'✔ '+t:'⚠ '+(j.error||'Nicht bestätigt, wird weiter versucht.')}catch(e){$('pm').textContent='⚠ ESP32 nicht erreichbar'}pb=0;pow();plans()}
for(let i of[0,1])$('q'+i).onclick=()=>{let o=[po.handHeat,po.handWater][i];sw('/power?'+['heat','water'][i]+'='+(o?0:1),PN[i]+(o?' ist aus.':' ist ein.'),o&&PN[i]+' wirklich ausschalten?')};
$('q2').onclick=()=>{let o=po.handHeat||po.handWater;sw('/power?heat='+(o?0:1)+'&water='+(o?0:1),'Heizung und Warmwasser sind '+(o?'aus.':'ein.'),o&&'Heizung und Warmwasser wirklich ausschalten?')};
$('lq').onclick=()=>sw('/lock?on=0','Sperre ist aufgehoben.','Notstrom-Sperre wirklich aufheben?');
function plan(id,text,a,b,off){let c=D[1];if(!c)return;let n=mi(c[0].slice(11,16)),d=$(id).querySelector('.day'),x=mi(a),y=mi(b),on=x<y&&n>=x&&n<y;
$(id).querySelector('p').textContent=text+a+' bis '+b+' Uhr'+(off?' (abgeschaltet)':on?' (jetzt freigegeben)':' (jetzt außerhalb)');d.replaceChildren();if(x<y){let i=document.createElement('i');i.style.left=x/14.4+'%';i.style.width=(y-x)/14.4+'%';if(off)i.style.opacity=.3;d.append(i)}let u=document.createElement('u');u.style.left=n/14.4+'%';d.append(u)}
let es=-1;const WHY=['','Sollwert Temperatur geändert','Warmwasser Soll geändert','Knopf "Jetzt heizen"','Abends nachgeheizt','Zeit abgelaufen, zurückgestellt','Abgebrochen, zurückgestellt','Schalter auf der Webseite','Test mit den Zeiten des abgeschalteten Schwimmbeckens','Zieltemperatur erreicht, zurückgestellt','Automatik nach Außentemperatur','Direkt an der Heizung verstellt','Umstellung, damit Display und Webseite denselben Wert zeigen','Ein und Aus','Notstrom-Sperre','Notstrom-Sperre abgelaufen'];const BT={1:'Strom war weg oder ausgesteckt',4:'Programm abgestürzt',5:'Programm hing',6:'Programm hing',7:'Programm hing',9:'Spannung zu niedrig',100:'WLAN war weg'};
const GN={1:'',2:'Heizung',4:'Warmwasser',5:'Schwimmbecken'};
async function events(n){if(n==null||n==es||!meta)return;try{let j=await(await fetch('/events')).json();es=n;let L=[],zs=off();
for(let[t,r,a,b,ok,w,c]of j.reverse()){let m=by(r)||{n:'',u:''},sw=r==1009||r==1729,f=x=>r<2?(x?'ein':'aus'):sw?(x?'aus':'ein'):m.t=='j'?(x?'ja':'nein'):m.t=='t'?String(x>>8).padStart(2,'0')+':'+String(x&255).padStart(2,'0'):num(x/100+(r==1089?zs:0),1)+' '+m.u;
let d=document.createElement('div'),h=document.createElement('b'),s=document.createElement('span');h.textContent=(sw?PN[r==1009?0:1]:r==1?'Automatik nach Außentemperatur':r==1089?'Sollwert Rücklauf':r?(GN[m.g]?GN[m.g]+' ':'')+m.n.replace('Warmwasser ',''):'Abends nachheizen')+': '+f(a)+' → '+f(b);
s.textContent=(t<17e8+9?'Uhrzeit unbekannt':tm(t,{day:'2-digit',month:'2-digit',year:'numeric',hour:'2-digit',minute:'2-digit'})+' Uhr')+' · '+(w==1&&r!=1089?'Einstellung geändert':WHY[w])+' · '+(c==2?'über die API':c?'durch Claude':w==11?'am Display':w==4||w==5||w>8&&w<12||w==15?'automatisch':'über die Webseite')+(ok?'':' · ⚠ nicht bestätigt');if(r==2){h.textContent='ESP32 neu gestartet: '+(BT[b]||'Grund '+b);s.textContent=(t<17e8+9?'Uhrzeit unbekannt':tm(t,{day:'2-digit',month:'2-digit',year:'numeric',hour:'2-digit',minute:'2-digit'})+' Uhr')+' · automatisch'}d.append(h,s);L.push(d);if(r==1121&&ok)zs=a/1000}
$('ls').textContent='Protokoll der Änderungen ('+j.length+')'+(j.length?', zuletzt '+tm(j[0][0],{day:'numeric',month:'numeric',hour:'2-digit',minute:'2-digit'})+' Uhr':'');$('ll').replaceChildren(...L)}catch(e){}}
let ev=null,bo=null,wbusy=0;
function plans(){if(!D[1025]||!D[1041]||!D[1745]||!D[1761]||!D[657]||!D[1809]||!D[1841])return;
plan('hp','Heizung läuft täglich von ',T(1025),T(1041),po&&!po.heat);if(D[1377]&&D[1377][0]&&!D[1329]?.[0])$('hp').querySelector('p').textContent+='. Anhebung um '+T(1377)+' von '+T(1345)+' bis '+T(1361)+' Uhr.';
plan('wp',bo?'Vorübergehend von ':'Warmwasser läuft täglich von ',T(1745),T(1761),po&&!po.water);let on=D[1809][0]-D[1841][0];
$('wb').hidden=!!bo;$('wb').disabled=!!wbusy||!!(po&&!po.water);$('wc').hidden=!bo;$('wc').disabled=!!wbusy;
$('wx').textContent=bo?(bo[3]?'Heizt gerade auf '+bo[3]+' °C nach, höchstens noch ':'Noch ')+Math.ceil(bo[0]/60)+' min'+(bo[3]?'':' freigegeben')+', danach wieder '+bo[1]+' bis '+bo[2]+' Uhr. Wasser gerade: '+T(657)+'.':'Wasser gerade: '+T(657)+', Soll '+T(1809)+'. '+(po&&!po.water?'Warmwasser ist abgeschaltet.':D[657][0]>=on?'⚠ Die Heizung startet voraussichtlich erst unter '+num(on,1)+' °C.':'Nach 30 Minuten gelten wieder die normalen Zeiten.')}
function eve(){if(!ev)return;let[on,a,b,lo,hi,n,mx,t,x,y]=ev,hm=m=>String(m/60|0).padStart(2,'0')+':'+String(m%60).padStart(2,'0');
pill('ep','Abends nachheizen',on);$('ex').textContent=on?'Fällt das Wasser von '+hm(a)+' bis '+hm(b)+' Uhr unter '+lo+' °C, heizt es auf '+hi+' °C nach, höchstens '+mx+'-mal pro Abend.'+(t?'\nZuletzt '+tm(t,{day:'numeric',month:'numeric',hour:'2-digit',minute:'2-digit'})+' Uhr: von '+num(x/100,1)+' auf '+num(y/100,1)+' °C.':''):'Es wird nur zur normalen Zeit geheizt.';
$('eb').hidden=false;$('eb').textContent=on?'Ausschalten':'Einschalten'}
$('eb').onclick=async()=>{let v=ev[0]?0:1;try{let r=await fetch('/evening?on='+v,{method:'POST',headers:{'X-Heizung':'1'}});if(r.ok)ev[0]=v;$('wm').textContent=(r.ok?'✔ ':'⚠ ')+await r.text()}catch(e){$('wm').textContent='⚠ ESP32 nicht erreichbar'}eve()};
async function bst(q){wbusy=1;plans();$('wm').textContent='Wird übertragen...';try{let r=await fetch('/boost'+q,{method:'POST',headers:{'X-Heizung':'1'}});$('wm').textContent=(r.ok?'✔ ':'⚠ ')+await r.text()}catch(e){$('wm').textContent='⚠ ESP32 nicht erreichbar'}wbusy=0;plans()}
$('wb').onclick=()=>bst('');$('wc').onclick=()=>bst('?stop=1');
// Verlauf. Spalten von /log: Zeit, dann die Werte in Hundertsteln, zuletzt Kompressor in Prozent
const CH=[['Heizung','°C',[[1,'Vorlauf','--s2'],[2,'Rücklauf','--s1'],[3,'Rücklauf Soll','--mute',1]]],['Warmwasser','°C',[[4,'Warmwasser','--s1']]],['Erdwärme-Quelle','°C',[[5,'Quelle Ein','--s1'],[6,'Quelle Aus','--s2']]],['Kompressor','%',[[11,'Laufzeit','--s1',2]]],['Außentemperatur','°C',[[10,'Außentemperatur','--s1']]],['Leistung','kW',[[7,'Strom (Shelly)','--s1'],[8,'Wärme','--s2']]]];
const RG=[[6,'6 Std'],[24,'24 Std'],[168,'7 Tage'],[480,'20 Tage'],[8760,'1 Jahr']];let H=24,L=null;
const NS='http://www.w3.org/2000/svg';function el(p,n,a,t){let e=document.createElementNS(NS,n);for(let k in a)e.setAttribute(k,a[k]);if(t!=null)e.textContent=t;p.append(e);return e}
const val=(r,i)=>r[i]==null?null:i==11?r[i]:r[i]/100,tm=(t,o)=>new Date(t*1000).toLocaleString('de-AT',o);
function chart(c,d){let[n,u,S]=c,h=document.createElement('h2'),lg=document.createElement('div');h.textContent=n;lg.className='lg';d.append(h,lg);
let R=L.rows,W=Math.max(280,d.clientWidth-28),HT=190,l=38,b=22,x1=L.now,x0=x1-H*3600,all=[];for(let r of R)for(let s of S){let v=val(r,s[0]);if(v!=null)all.push(v)}
for(let s of S){let k=document.createElement('span'),i=document.createElement('i'),last=[...R].reverse().find(r=>r[s[0]]!=null);i.style.borderColor='var('+s[2]+')';if(s[3]==1)i.style.borderTopStyle='dashed';k.append(i,s[1]+(last?' '+num(val(last,s[0]),u=='%'?0:1)+' '+u:''));lg.append(k)}
let g=el(d,'svg',{viewBox:`0 0 ${W} ${HT}`,role:'img','aria-label':n+' Verlauf'});if(!all.length){el(g,'text',{x:W/2,y:95,'text-anchor':'middle'},'Noch keine Daten');return}
let lo=Math.min(...all),hi=Math.max(...all);if(u!='°C')lo=0;if(u=='%')hi=100;if(hi-lo<2){let m=(hi+lo)/2;if(u=='°C'){lo=m-1;hi=m+1}else hi=2}
let raw=(hi-lo)/4,p=10**Math.floor(Math.log10(raw)),st=[1,2,2.5,5,10].map(f=>f*p).find(f=>f>=raw*.99);if(u=='%')st=25;lo=Math.floor(lo/st)*st;hi=Math.ceil(hi/st)*st;
let X=t=>l+(t-x0)/(x1-x0)*(W-l-6),Y=v=>8+(hi-v)/(hi-lo)*(HT-b-8);
for(let v=lo;v<=hi+st/9;v+=st){el(g,'line',{x1:l,x2:W-6,y1:Y(v),y2:Y(v),stroke:'var(--line)'});el(g,'text',{x:l-6,y:Y(v)+4,'text-anchor':'end'},num(v,st%1?1:0))}
let days=H>48,ts=H<=6?3600:H<=24?(W<420?21600:14400):H<=168?(W<420?172800:86400):H<=480?(W<420?604800:432000):(W<420?7776000:5184000),z=new Date(x0*1000);z.setHours(0,0,0,0);
for(;z/1000<=x1;days?z.setDate(z.getDate()+ts/86400):z.setTime(+z+ts*1000)){let t=z/1000;if(t<x0||X(t)<l+14||X(t)>W-20)continue;el(g,'text',{x:X(t),y:HT-5,'text-anchor':'middle'},tm(t,days?{day:'numeric',month:'numeric'}:{hour:'2-digit',minute:'2-digit'}))}
for(let s of S){let q='',a='',pt=null;for(let r of R){let v=val(r,s[0]);if(v==null){pt=null;continue}let x=X(r[0]).toFixed(1),y=Y(v).toFixed(1);q+=(pt!=null&&r[0]-pt<L.step*2.5?'L':'M')+x+' '+y;let w=L.step/2;a+=`M${X(r[0]-w).toFixed(1)} ${Y(0)}V${y}H${X(r[0]+w).toFixed(1)}V${Y(0)}Z`;pt=r[0]}
if(s[3]==2)el(g,'path',{d:a,fill:'var('+s[2]+')'});else el(g,'path',{d:q,fill:'none',stroke:'var('+s[2]+')','stroke-width':2,'stroke-linejoin':'round','stroke-linecap':'round',...(s[3]?{'stroke-dasharray':'5 5'}:{})})}
let cr=el(g,'line',{y1:8,y2:HT-b,stroke:'var(--mute)',visibility:'hidden'}),tip=document.createElement('div');tip.className='tip';tip.hidden=true;d.append(tip);
g.onpointermove=e=>{let f=g.getBoundingClientRect(),t=x0+((e.clientX-f.left)/f.width*W-l)/(W-l-6)*(x1-x0),r=R.reduce((a,c)=>Math.abs(c[0]-t)<Math.abs(a[0]-t)?c:a),x=X(r[0]);cr.setAttribute('x1',x);cr.setAttribute('x2',x);cr.setAttribute('visibility','visible');
tip.replaceChildren(tm(r[0],{day:'numeric',month:'numeric',hour:'2-digit',minute:'2-digit'}));for(let s of S){let o=document.createElement('div'),i=document.createElement('i'),k=document.createElement('b'),v=val(r,s[0]);i.style.borderColor='var('+s[2]+')';k.textContent=v==null?'–':num(v,u=='%'?0:u=='kW'?2:1)+' '+u;o.append(i,k,' '+s[1]);tip.append(o)}
tip.hidden=false;let px=x/W*f.width+14;tip.style.left=(px>f.width/2?Math.max(4,px-tip.offsetWidth-12):px+12)+'px'};g.onpointerleave=()=>{tip.hidden=true;cr.setAttribute('visibility','hidden')}}
function charts(){if(!L)return;let b=CH.map(()=>document.createElement('section'));b.forEach(d=>d.className='c');$('cs').replaceChildren(...b);CH.forEach((c,i)=>chart(c,b[i]))}
// Strom pro Tag. Zeilen von /days: Beginn, Wh, davon Warmwasser Wh, Laufzeit min, Starts, Aussen in Hundertsteln, Anzahl Tage
let DY=null,DK='';
function dayc(){if(!DY)return;let d=$('dc'),h=document.createElement('h2'),lg=document.createElement('div'),M=new Map(),key=t=>new Date(t).toDateString(),now=new Date();
let add=(t,o)=>M.set(key(t),o);for(let r of DY)for(let i=0;i<r[6];i++){let t=new Date(r[0]*1000);t.setDate(t.getDate()+i);add(t,{k:r[1]/r[6]/1000,w:r[2],m:r[3],s:r[4],o:r[5],g:r[6]})}
if(dy&&dy[0]!=null)add(now,{k:dy[0]/1000,now:1,g:1});
let old=DY.length?Math.round((now-DY[0][0]*1000)/864e5)+1:1,n=H>480?Math.min(365,Math.max(31,old)):Math.min(31,Math.max(14,old)),B=[];
for(let i=n-1;i>=0;i--){let t=new Date(now.getFullYear(),now.getMonth(),now.getDate()-i);B.push([t,M.get(key(t))])}
h.textContent='Strom pro Tag';lg.className='lg';let F=[...M].filter(e=>!e[1].now).slice(-7),mo=[...M].filter(e=>{let t=new Date(e[0]);return t.getMonth()==now.getMonth()&&t.getFullYear()==now.getFullYear()}),sum=a=>a.reduce((x,e)=>x+e[1].k,0);
let info=(a,b)=>{let k=document.createElement('span');k.textContent=a+' '+b;lg.append(k)};if(dy&&dy[0]!=null)info('Heute bisher',num(dy[0]/1000,1)+' kWh');if(F.length>1)info('Schnitt letzte '+F.length+' Tage',num(sum(F)/F.length,1)+' kWh');if(mo.length)info(tm(now/1000,{month:'long'})+' bisher',num(sum(mo),1)+' kWh aus '+mo.length+(mo.length==1?' Tag':' Tagen'));d.replaceChildren(h,lg);
let W=Math.max(280,d.clientWidth-28),HT=190,l=38,b=22,g=el(d,'svg',{viewBox:`0 0 ${W} ${HT}`,role:'img','aria-label':'Stromverbrauch pro Tag in kWh'}),hi=Math.max(4,...B.map(x=>x[1]?x[1].k:0)),st=[1,2,5,10,20,50].find(f=>hi/f<=5)||100;hi=Math.ceil(hi*1.08/st)*st;
let bw=(W-l-6)/n,X=i=>l+i*bw,Y=v=>8+(hi-v)/hi*(HT-b-8);for(let v=0;v<=hi;v+=st){el(g,'line',{x1:l,x2:W-6,y1:Y(v),y2:Y(v),stroke:'var(--line)'});el(g,'text',{x:l-6,y:Y(v)+4,'text-anchor':'end'},v)}
let gap=Math.min(bw*.3,8),w=Math.min(bw-gap,44),every=Math.ceil(44/bw),R=[];B.forEach(([t,o],i)=>{let x=X(i)+(bw-w)/2;if(n>60?t.getDate()==1&&(W>500||t.getMonth()%3==0):(n-1-i)%every==0)el(g,'text',{x:Math.min(X(i)+bw/2,W-18),y:HT-5,'text-anchor':'middle'},n>60?tm(t/1000,{month:'short'}):tm(t/1000,{day:'numeric',month:'numeric'}));
if(!o)return;let y=Y(o.k),q=Math.min(4,w/2,Y(0)-y);R[i]=el(g,'path',{d:`M${x} ${Y(0)}V${y+q}q0 ${-q} ${q} ${-q}h${w-2*q}q${q} 0 ${q} ${q}V${Y(0)}Z`,fill:'var(--s1)',opacity:o.now?.45:1});if(bw>=28)el(g,'text',{x:X(i)+bw/2,y:y-4,'text-anchor':'middle'},num(o.k,1))});
let tip=document.createElement('div');tip.className='tip';tip.hidden=true;d.append(tip);let off=()=>{tip.hidden=true;for(let p of R)if(p)p.removeAttribute('stroke')};
g.onpointermove=e=>{let f=g.getBoundingClientRect(),i=Math.floor(((e.clientX-f.left)/f.width*W-l)/bw),o=B[i]&&B[i][1];off();if(!o)return;R[i].setAttribute('stroke','var(--ink)');let T=[tm(B[i][0]/1000,{weekday:'short',day:'numeric',month:'numeric',year:'numeric'})+(o.now?' (bisher)':'')],add=(v,n)=>T.push([v,n]);add(num(o.k,1)+' kWh',o.g>1?'im Schnitt von '+o.g+' Tagen':'Strom');if(o.w!=null)add(num(o.w/1000,1)+' kWh','davon Warmwasser');if(o.m!=null)add(num(o.m/60,1)+' Std','Kompressor, '+o.s+' Starts');if(o.o!=null)add(num(o.o/100,1)+' °C','Außentemperatur');
tip.replaceChildren(T[0]);for(let[v,n]of T.slice(1)){let q=document.createElement('div'),k=document.createElement('b');k.textContent=v;q.append(k,' '+n);tip.append(q)}tip.hidden=false;let px=(X(i)+bw/2)/W*f.width+14;tip.style.left=(px>f.width/2?Math.max(4,px-tip.offsetWidth-14):px+14)+'px'};g.onpointerleave=off}
async function days(){let k=new Date().toDateString()+(dy?dy[1]:'');if(k!=DK||!DY||!DY.length)try{DY=await(await fetch('/days')).json();DK=k}catch(e){}if(!document.querySelector('#dc .tip:not([hidden])'))dayc()}
async function hist(){days();let h=H;try{let j=await(await fetch('/log?hours='+h)).json();if(h==H&&!document.querySelector('.tip:not([hidden])')){L=j;charts()}}catch(e){}}
for(let[h,n]of RG){let k=document.createElement('button');k.textContent=n;k.setAttribute('aria-pressed',h==H);k.onclick=()=>{H=h;for(let o of $('rg').children)o.setAttribute('aria-pressed',o==k);hist()};$('rg').append(k)}
let rw=innerWidth;onresize=()=>{if(rw!=innerWidth){rw=innerWidth;charts();dayc()}};setInterval(hist,60000);hist();
const IMP=new Set([1009,1729,593,561,529,657,625,753,785,1089,1249,1025,1041,1745,1761,1809,1841,2193,2257,2289,3569,3585,4929]);
async function build(){let j=await(await fetch('/meta')).json(),g=[...j.values].sort((a,b)=>a[0]-b[0]);
meta=g.map(a=>({r:a[0],g:a[1],n:a[2],u:a[3],t:a[4]}));
let order=['Messwerte','Heizen','Warmwasser','Leistung','Betriebsstunden','Störungen und Warnungen'];
let ids=j.groups.map((n,i)=>i).sort((a,b)=>{let x=order.indexOf(j.groups[a]),y=order.indexOf(j.groups[b]);return(x<0?99+a:x)-(y<0?99+b:y)});
for(let i of ids){let s=document.createElement('section'),h=document.createElement('h2'),t=document.createElement('table');s.className='g';h.textContent=j.groups[i];
for(let m of meta.filter(m=>m.g==i)){let r=t.insertRow();if(IMP.has(m.r))r.className='im';r.insertCell().textContent=m.n;m.c=r.insertCell();m.row=r}s.append(h,t);$('gs').append(s)}
$('q').oninput=()=>{let q=$('q').value.toLowerCase();for(let m of meta)m.row.hidden=!(m.n+' '+j.groups[m.g]+' '+m.r).toLowerCase().includes(q);
for(let s of $('gs').children)s.hidden=![...s.querySelectorAll('tr')].some(r=>!r.hidden)}}
async function tick(){try{if(!meta)await build();let j=await(await fetch('/data')).json();if(ver&&ver!=j.ver)return location.reload();ver=j.ver;D=j.v;bo=j.boost;ev=j.evening;pw=j.watt;let nd=!dy;dy=j.day;if(nd)days();au=j.auto;if(!pb)po=j.power;draw();pow();plans();eve();events(j.events);
let n=Object.keys(D).length;$('st').textContent=(j.quiet>30?'⚠ Heizung antwortet seit '+j.quiet+' s nicht':'Heizung verbunden')+' · '+n+' von '+meta.length+' Werten gelesen · WLAN '+j.rssi+' dBm'+' · Version '+ver}
catch(e){$('st').textContent='⚠ ESP32 nicht erreichbar'}setTimeout(tick,on?8000:3000)}
async function go(p,post){on=0;$('o').textContent='Bitte warten...';try{$('o').textContent=await(await fetch('/'+p,{method:post?'POST':'GET'})).text()}catch(e){$('o').textContent='ESP32 nicht erreichbar'}}
async function live(){on=!on;let n=0;while(on){try{let t=await(await fetch('/loop')).text();if(on)$('o').textContent=(t.includes('OK:')?'✔ Kontakt, alles OK':'✘ kein Signal')+' (Test '+(++n)+', nochmal tippen = Stopp)'}catch(e){}await new Promise(r=>setTimeout(r,200))}}
tick()</script></body></html>)HTML";
