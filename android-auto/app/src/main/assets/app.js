const $=s=>document.getElementById(s),phone=window.Phone;
const escapeText=t=>String(t).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('"','&quot;');
// Use the same packaged type and car artwork as the Android surfaces.
const phoneAsset=(dir,file)=>location.pathname.startsWith('/android_asset/')
 ?'file:///android_res/'+dir+'/'+file:'../res/'+(dir==='drawable'?'drawable-nodpi':dir)+'/'+file;
if(window.FontFace){
 for(const [name,weight] of [['regular','400'],['medium','500'],['semibold','600']]){
   const url=phoneAsset('font','lato_'+name+'.ttf');
   document.fonts.add(new FontFace('Wayline','url('+url+')',{weight,display:'swap'}));
 }
}
const paths={
  thermometer:'M10 13V5a3 3 0 0 1 6 0v8a5 5 0 1 1-6 0ZM13 9v9m-1-1a1 1 0 1 0 2 0 1 1 0 0 0-2 0M6 6h1m-1 4h1',
  star:'M11.1 3.2Q12 1.35 12.9 3.2L15.45 8.3 21.1 9.15Q23.1 9.45 21.65 10.86L17.55 14.85 18.5 20.45Q18.85 22.38 17.1 21.45L12 18.78 6.9 21.45Q5.15 22.38 5.5 20.45L6.45 14.85 2.35 10.86Q.9 9.45 2.9 9.15L8.55 8.3Z',
  device:'M7 2.5h10q1.5 0 1.5 1.5v16q0 1.5-1.5 1.5H7q-1.5 0-1.5-1.5V4Q5.5 2.5 7 2.5M10 18.5h4',
  monitor:'M4 5h16a2 2 0 0 1 2 2v10H2V7a2 2 0 0 1 2-2M7 20h10M8 13l2.5-3 3 2 3-4',
  route:'M6 15V9a4 4 0 0 1 4-4h3m-1 5 5-5-5-4M6 15a3 3 0 1 0 .01 0',
  atlas:'M2.5 5.5 9 3l6 2.5L21.5 3v15.5L15 21l-6-2.5L2.5 21zM9 3v15.5M15 5.5V21',
  pin:'M12 22S4 15 4 10a8 8 0 1 1 16 0c0 5-8 12-8 12M15 10a3 3 0 1 0-6 0 3 3 0 0 0 6 0',
  search:'M16 16l5 5M18 10.5a7.5 7.5 0 1 1-15 0 7.5 7.5 0 0 1 15 0',
  ble:'M5 6l13 12-6 4V2l6 4L5 18',
  car:'M3 10l2-6h14l2 6m-18 0h18l1 2v6H2v-6l1-2M4 18v2m16-2v2M5 14h2m10 0h2',
  next:'M9 5l7 7-7 7',down:'M5 9l7 7 7-7',arrow:'M4 12h16m-7-7 7 7-7 7',
  play:'M6 4l13 8-13 8Z',pause:'M8 5v14M16 5v14',close:'M5 5l14 14M5 19 19 5',
  focus:'M12 2v3m0 14v3M2 12h3m14 0h3M20 12a8 8 0 1 1-16 0 8 8 0 0 1 16 0M15 12a3 3 0 1 1-6 0 3 3 0 0 1 6 0',
  fit:'M4 9V4h5m6 0h5v5m0 6v5h-5m-6 0H4v-5',
  bolt:'M14 2 4 14h7l-1 8 10-12h-7Z',check:'M5 12l5 5 9-10',
  warn:'M12 4 2 21h20L12 4Zm0 6v4m0 3v.1',
  nav:'M20 3 3 10l8 3 3 8Z',edit:'M15 5l4 4M4 20l4-1L21 6l-3-3L5 16Z',
  settings:'M3 7h6m4 0h8M3 17h10m4 0h4M9 4v6h4V4zm4 10v6h4v-6z',
  plug:'M3 21h12M5 21V5Q5 3 7 3h6q2 0 2 2v16m0-9h2q1 0 1 2v2q0 3 2 3t2-3V9l-3-3M11 7l-3 4h4l-3 4',
  plus:'M12 4v16M4 12h16',live:'M4 12h4l2-6 4 12 2-6h4'
};
const icon=(key,n=18)=>`<svg width="${n}" height="${n}" viewBox="0 0 24 24" stroke="currentColor" stroke-linejoin="round" stroke-linecap="round" stroke-width="${key==='pause'?3:2}" fill="${['play','nav','bolt'].includes(key)?'currentColor':'none'}"><path d="${paths[key]}"/></svg>`;
function battery(p,w=23){
 return `<svg width="${w}" height="${w*.59}" viewBox="0 0 28 16"><rect x="1" y="1" width="23" height="14" rx="3.5" fill="none" stroke="#708096" stroke-width="1.5"/><path stroke="#708096" stroke-width="2" stroke-linecap="round" d="M27 6v4"/><rect x="3.5" y="3.5" width="${Math.max(0,p)*.18}" height="9" rx="1.5" fill="${p>=state.reserve?'#00a675':'#e28016'}"/></svg>`;
}
const examples=[
 {name:'Beaconsfield Services',brand:'GRIDSERVE',logo:'gridserve.jpeg',count:12,free:7,power:'350 kW',lat:51.58774,lon:-.62841,at:19.1,extra:1.0},
 {name:'Waterstock',brand:'Fastned',logo:'fastned.png',count:6,free:3,power:'150 kW',lat:51.739,lon:-1.096,at:42.9,extra:.8},
 {name:'Redbridge Park & Ride',brand:'IONITY',logo:'ionity.png',count:16,free:5,power:'350 kW',lat:51.730,lon:-1.247,at:52.6,extra:.3}
];
const tripLength=sample.at(-1)[2];
function demo(){return {name:'Oxford',lon:-1.2577,lat:51.752,line:sample,here:sample[0],progress:0,miles:tripLength,minutes:74,soc:68,efficiency:3.7,capacity:37.9,soh:100,reserve:12,valid:true,stops:[],source:'Demo',ble:'Simulated battery',ascent:523,descent:481,terrain:true,muted:true,metric:false}}
let state=demo(),isTrip=false,playing=false,modal='',currentStop=null,lastSnapshot='',skipped=new Set(),theme='night',night=true,lastDisplay='';
Object.assign(paths,{
 moon:'M20 15A9 9 0 0 1 9 3a9 9 0 1 0 11 12Z',
 sun:'M12 2v2m0 16v2M2 12h2m16 0h2M5 5l1 1m12 12 1 1M5 19l1-1M18 6l1-1M17 12a5 5 0 1 1-10 0 5 5 0 0 1 10 0',
 sound:'M3 9h4l5-5v16l-5-5H3ZM16 8q4 4 0 8m3-11q7 7 0 14',
 silent:'M3 9h4l5-5v16l-5-5H3ZM16 9l6 6m0-6-6 6',
 right:'M6 21V10Q6 7 9 7H21M16 2l5 5-5 5',
 left:'M18 21V10Q18 7 15 7H3M8 2 3 7l5 5',
 straight:'M12 22V3M5 10l7-7 7 7',
 roundabout:'M12 22v-4a6 6 0 1 1 6-6h4m-3-3 3 3-3 3',
 flag:'M5 22V3c6-4 9 4 15 0v11c-6 4-9-4-15 0',
 hill:'M2 19l7-13 4 7 3-5 6 11z'
});
function lighting(){
 night=true;
 document.documentElement.classList.toggle('night',night);

 if(phone?.display && lastDisplay!==night+':'+isTrip){
   lastDisplay=night+':'+isTrip;phone.display(night,isTrip);
 }
}
function visibleStops(){
 if(!state.valid)return [];
 if(isTrip)return state.stops;
 return examples.filter(s=>!skipped.has(s.lon)&&!state.demoStops?.includes(s)&&s.at>state.progress+.1).map(s=>({...s,distance:s.at-state.progress}));
}
const full=()=>state.capacity*state.efficiency;
const arrival=d=>state.soc-d/full()*100;
const forecast=()=>batteryPending()?NaN:state.arrival??arrival(state.miles);
function stopPct(s){
 if(batteryPending())return NaN;
 if(s.arrival!=null)return s.arrival;
 const prev=activePlan()?.rows.filter(v=>v.distance<s.distance).at(-1);
 return prev?Math.max(prev.arrival,prev.target)-(s.distance-prev.distance)*100/full():arrival(s.distance);
}
// A descent can restore charge after an earlier low point. Check the whole leg.
const enoughFor=x=>!Number.isFinite(x.requiredPct)||state.soc+1e-5>=x.requiredPct;
const directSafe=()=>state.valid&&!batteryPending()&&enoughFor(state)&&forecast()>=arrivalReserve();
const reachesNow=s=>!batteryPending()&&s.reachable!==false&&enoughFor(s)&&direct(s)>=state.reserve;
const safeApproach=s=>stopPct(s)>=state.reserve&&(s.reachableWithStops??(s.reachable!==false&&enoughFor(s)));
const reachable=s=>safeApproach(s)&&s.free!==0;
const multiplier=()=>state.metric?1.609344:1;
const unit=()=>state.metric?'km':'mi';
function dist(d){
 let n=d*multiplier();return (n<10?n.toFixed(1):Math.round(n))+' '+unit();
}
function turnDistance(m){
 if(m<28)return 'Now';
 if(state.metric)return m<1000?Math.round(m/10)*10+' m':dist(m/1609.344);
 return m<805?Math.round(m*1.09361/10)*10+' yd':dist(m/1609.344);
}
function duration(m){m=Math.round(m);return (m>=60?Math.floor(m/60)+' hr ':'')+m%60+' min'}
function demoTurn(){
 let turns=[[2.6,'Keep left for the A40','left'],[12.3,'Continue onto M40','straight'],[40.9,'Exit left onto A40','left'],[48.2,'Roundabout, exit 2','roundabout'],[51.3,'Turn right toward Oxford','right'],[54.24,'Arrive in Oxford','flag']];
 let [at,turn,side]=turns.find(t=>t[0]>state.progress)||turns.at(-1);
 return {metres:(at-state.progress)*1609.344,turn,side};
}
function demoSpeech(text){
 const message=new SpeechSynthesisUtterance(text);
 message.rate=.85;
 speechSynthesis.speak(message);
}
function guidance(){
 if(isTrip)return turnBoard(state);
 const s=state,t=isTrip?s:demoTurn();
 const arrow=['rotary','roundabout'].includes(t.kind)?'roundabout':t.kind==='arrive'||t.side==='flag'||t.kind==='charging stop'?'flag':t.side==='roundabout'?'roundabout':t.side?.includes('left')?'left':t.side?.includes('right')?'right':'straight';
 $('directions').innerHTML=`<span class="turnIcon">${turnSymbol(s.valid?arrow:'live',46)}</span><div class="grow"><b>${s.valid?turnDistance(t.metres||0):'Wayline'}</b><div class="maneuver">${escapeText(s.valid?t.turn||'Continue':s.status||'Updating route')}</div></div><button id="sound" aria-label="Toggle spoken directions">${icon(s.muted?'silent':'sound',24)}</button>`;
 $('sound').onclick=()=>{
   if(isTrip){phone.mute(!state.muted);return}
   state.muted=!state.muted;
   if(!state.muted && window.speechSynthesis) demoSpeech(t.turn);
   if(state.muted)window.speechSynthesis?.cancel();
   guidance();
 };
}
function supply(s){
 return (s.count?s.count+' CCS':'CCS count unknown')+' · '+availability(s);
}
function stopRow(s,i,position=i,all=false){
 const p=stopPct(s),safe=reachable(s);
 const label=batteryPending()?'Range pending':p<0?'Out of range':!safeApproach(s)?'Low reserve':s.free===0?(all?Math.floor(p)+'% arrival':'+'+dist(s.extra)):state.via?(!reachesNow(s)?'After top-up':fallbackPosition(s)):all?Math.floor(p)+'% arrival':position===0?(isTrip?'Nearby':'Next'):s.free>0?'Backup':'Unconfirmed';
 return `<button class="stop ${safe?'':'unreachable'}" data-stop="${i}">${networkTile(s)}<span class="grow">${siteTitle(s)}${all?siteAddress(s):''}${siteLine(s,all)}</span><span class="endInfo"><b>${dist(s.distance)}</b><small class="${safe?'':'amber'}">${label}${safe&&!all&&label!=='After top-up'?' · +'+dist(s.extra):''}</small>${all?'<small>+'+dist(s.extra)+'</small>':''}</span>${icon('next',16)}</button>`;
}
function charging(all=false){
 const stops=visibleStops();
 if(!state.valid)return state.via?'<button class="link" data-cancel>Clear stops and retry</button>':'<p>Waiting for a current route.</p>';
 let msg='';
 if(all && (isTrip?state.skipped:skipped.size))msg+='<button class="link" data-restore>Restore skipped chargers</button>';
 if(state.via&&!all)msg+=nextCharge();
 if(state.chargeStatus)msg+=`<button class="link" data-retry>${escapeText(state.chargeStatus)}</button>`;
 else if(!stops.length&&!state.via&&!(all&&favouritesOnly))msg+='<p>No nearby CCS stations on this stretch.</p>';
 if(!state.via&&!directSafe()&&!stops.some(reachable))msg+='<div class="note amber">No stop confirmed within reserve. Check nearby charging.</div>';
 const indices=stops.map((_,i)=>i);
 if(all){
   const choices=indices.map(i=>({site:stops[i],html:()=>stopRow(stops[i],i,i,true)}));
   for(const [i,site] of (activePlan()?.rows||[]).entries()){
     choices.push({site,html:()=>nextCharge(i,true)});
   }
   sortSites(choices);
   return msg+choices.filter(x=>!favouritesOnly||starred(x.site.id)).map(x=>x.html()).join('');
 }
 {
   const primary=state.fallbacks?.primary;
   const score=s=>!reachable(s)?0:state.via&&!reachesNow(s)?1:s.free>0?3:2;
   const priority=s=>!state.via&&primary&&s.lat===primary.lat&&s.lon===primary.lon?4:state.via?score(s):Number(reachable(s));
   indices.sort((i,j)=>priority(stops[j])-priority(stops[i]));
 }
 return msg+indices.slice(0,state.via?1:2).map((i,n)=>stopRow(stops[i],i,n)).join('');
}
function eco(){
 if(isTrip)return state.ceiling;
 let budget=state.capacity*(state.soc-state.reserve)/100;
 for(let v=70;v>=50;v-=5){
   const k=v*1.609344;
   if((activePlan()?.rows[0]?.distance??state.miles)*1.609344*(.075+.0000089*k*k)*3.7/state.efficiency<=budget)return v;
 }
 return 0;
}
let lastBatteryPulse=-1;
// Keep unchanged controls mounted, including across successive GPS and iDrive samples.
function panelHTML(el,html){
 if(el._panel===html&&el.firstChild===el._panelFirst)return;
 el.innerHTML=html;el._panel=html;el._panelFirst=el.firstChild;
}
function render(){
 if(!isTrip){
   $('driveStops').hidden=true;
   $('focus').hidden=false;
   $('traffic').hidden=false;
   if(state.reserveUnit&&state.reserveUnit!=='pct')state.reserve=Math.ceil(state.reserveAmount*100/(state.reserveUnit==='km'?1.609344:1)/full());
   simulation();state.fallbacks=demoBackups();
 }
 lighting();
 const preview=!isTrip&&!!phone;
 document.body.classList.toggle('onTrip',isTrip||preview);
 const holder=(isTrip||preview)?$('telemetry'):document.querySelector('header');
 if($('car').parentElement!==holder)holder=== $('telemetry')?holder.prepend($('car')):holder.append($('car'));
 guidance();trafficPanel();
 const tripPlan=activePlan(),withCharge=tripPlan?.possible;
 const s=state,p=withCharge?tripPlan.finalPct:forecast(),short=p<0,low=withCharge?p<arrivalReserve():!directSafe(),arrived=s.miles<.025;
 const minutes=s.minutes+(withCharge?tripPlan.minutes:0),range=p*full()/100*multiplier(),eta=new Date(Date.now()+minutes*60000).toLocaleTimeString('en-GB',{hour:'2-digit',minute:'2-digit'});
 const speed=eco(),cap=chargeMode(s)?receivingCharge(s)?s.kw.toFixed(1)+' kW':heldCharge(s)?heldCharge(s).toFixed(1)+' kW last':'At charger':speed===0?'Charge needed':speed>0?speed+(s.metric?' km/h':' mph'):'Local roads';
 $('car').innerHTML=batteryPending()?'BMW i3':'i3 '+battery(s.soc)+'<b>'+s.soc.toFixed(1)+'%</b>'+icon('down',13);
 dashboardLevel(s);
 if(isTrip&&s.live&&s.readingAt>lastBatteryPulse){
   lastBatteryPulse=s.readingAt;
   if(s.readingAge===0&&!matchMedia('(prefers-reduced-motion: reduce)').matches)
     $('car').querySelector('svg')?.animate?.([{opacity:1},{opacity:.62},{opacity:1}],{duration:950,easing:'ease-in-out'});
 }
 $('mode').innerHTML=isTrip?batteryPending()?'Reading battery…':s.readingAge>=60&&!s.live?'SOC stale':meter()||icon('live')+escapeText(s.live?s.source:s.projection?'Battery':s.source.includes('stale')?'iDrive unavailable':'Estimated'):icon(playing?'pause':'play',15)+(playing?'Pause demo':'Play demo');
 $('focus').innerHTML=icon(following()?'fit':'focus',21);
 $('focus').setAttribute('aria-label',mapAction());
 if(!isTrip){
   $('destination').innerHTML=`<div class="row"><div class="grow"><h1 class="trim">${escapeText(s.name.split(',')[0])}</h1><div class="sub">${s.valid?arrived?'Near destination':dist(s.miles)+' <i></i> '+duration(minutes)+' <i></i> ETA '+eta:escapeText(s.status)}</div></div><button class="round" id="edit" aria-label="Change destination">${icon('edit',19)}</button></div>`;
   $('edit').onclick=plan;
 }
 if(!isTrip)$('prediction').hidden=false;
 $('prediction').className=batteryPending()?'pending':short?'bad':low?'warn':'';
 if(!isTrip||batteryPending())$('prediction').innerHTML=batteryPending()?`<h3>${escapeText(s.ble)}</h3><div class="sub">Range and charging predictions need a verified BMW reading.</div><button class="link" id="tryBLE">BMW iDrive · check connection</button>`:s.valid?`<div class="row"><div class="grow"><div class="hint">${withCharge?'After '+countStops(tripPlan.rows.length):short?'Range shortfall':'Range at arrival'}</div><div class="big">${short?Math.ceil(-range):Math.floor(range)}<span class="unit"> ${unit()}${short?' short':''}</span></div></div>
 <button id="economy"><small>${chargeMode(s)?'Check battery':tripPlan?'Max to next stop':'Max for reserve'}</small><b>${cap}</b></button></div>
 <div class="track"><span class="used" style="width:${s.soc}%"></span><span class="left" style="width:${Math.max(0,p)}%"></span><i style="left:${Math.min(100,s.reserve)}%"></i></div>
 <div class="row key"><strong>${short?'Charge needed':Math.floor(p)+'% at arrival'} · ${reserveLabel()} reserve</strong><span>${s.terrain?icon('hill',16)+' +'+s.ascent+' m':'Elevation unknown'}</span></div>`:
 `<h3>${escapeText(s.status)}</h3><div class="sub">${escapeText(s.ble)}</div><button class="link" data-retry>Check again</button>`;
 if($('tryBLE'))$('tryBLE').onclick=retryReader;
 const economyClick=chargeMode(s)?openCharge:()=>openSheet('energy','Motorway speed estimate',`<h2>${cap}</h2><p>Highest modelled motorway cruise speed that leaves ${s.via?reserveLabel():arrivalLabel()} at ${escapeText(s.via||s.name)}. Follow posted limits and conditions. Never speed up to meet this estimate.</p><div class="note">${s.terrain?'Elevation · '+s.ascent+' m up, '+s.descent+' m down':'Elevation unavailable'}<br>${s.use!=null?s.use.toFixed(1)+' kWh predicted at current cruise estimate':'Simulated energy use'}<br>${efficiencyText(s.efficiency,efficiencyChoice())} · ${Number(s.capacity.toFixed(2))} kWh usable</div><p>Cruise estimate is ${s.pace??70} ${s.metric?'km/h':'mph'}. The forecast uses i3 speed tests and your consumption. Wind, temperature, hills and traffic can change it. A lower ceiling means you may need to slow down where appropriate or charge.</p>`);
 if(!isTrip&&$('economy'))$('economy').onclick=economyClick;
 const liveStop=isTrip&&s.valid&&!s.review&&!s.chargeStatus&&!batteryPending()&&!!(onwardSite()||s.chargingNow);
 const chargeHeading=isTrip&&!s.review?'':`<div class="heading"><button class="link" data-plan id="routePlan">${icon('bolt',17)} ${s.plan?.rows.length?(s.plan.active?s.plan.possible?'Planned':'Check plan':'Suggested')+' · '+countStops(s.plan.rows.length):'Charge plan'}</button><button class="link" id="more" aria-label="Browse chargers and fallbacks${fallbackAccess(s.fallbacks)}">${fallbackLabel()} ${icon('next',14)}</button></div>`;
 if(liveStop){
   const alert=s.chargingNow?'':s.decision?decisionCard(s.decision):s.faster?fasterCard(s.faster):'';
   panelHTML($('charging'),nextChargerCard()+crossingCard(s,true)+alert+chargeHeading);
 }else $('charging').innerHTML=chargeHeading+charging();
 if($('more'))$('more').onclick=allStops;
 if(isTrip){
   liveActions(s);
   drivePanel(s,p,range,eta,minutes,cap,tripPlan,economyClick,liveStop);
   $('map').style.setProperty('--board',($('directions').offsetHeight+22)+'px');
 }
 else{
   $('actions').innerHTML=`<button class="primary" id="go">Plan a trip ${icon('arrow',20)}</button><button id="openCarFeed" class="round" aria-label="BMW iDrive readings">${icon('car',23)}</button>`;
   $('go').onclick=plan;
   if(preview){
     $('directions').className='';
     $('directions').querySelector('.maneuver').prepend('Demo · ');
     $('roadSpeed').hidden=true;
     $('map').style.setProperty('--board',($('directions').offsetHeight+22)+'px');
     drivePanel(s,p,range,eta,minutes,cap,tripPlan);
     $('go').innerHTML='Plan a real trip '+icon('arrow',19);
   }
 }
 if($('openCarFeed'))$('openCarFeed').onclick=openDiagnostics;
 const moving=isTrip && s.speed>7;
 if($('preferences')?.open&&$('preferences').dataset.page==='trimPrefs')showEfficiency();
 document.body.classList.toggle('driving',moving);
 if($('chargerMap')?.open)syncChargerMap();
 if($('corridor')?.open)refreshCorridor();
 if(modal==='review')drawReview();
 if(modal==='itinerary')drawPlan();
 if(modal==='trip')refreshRecalc();
 if(modal)refreshObdButtons();
 if(modal==='stops')refreshSites();
 if(modal==='detail')updateDetail();
 if(modal==='car' && isTrip){
   learning();$('adapterStatus').textContent=adapterSummary(s);
   if(s.live&&Number.isFinite(s.soc))$('soc').value=s.soc.toFixed(1);
   $('soc').disabled=s.live;
 }
 updateChargeUI(moving);
 checkReservePopup();
 refreshMap();
}

function step(distance=.27){
 if(!playing || isTrip)return;
 let d=Math.min(distance,state.miles);
 state.demoStep={from:state.progress,start:performance.now()};
 state.progress+=d;state.miles-=d;state.minutes=74*state.miles/tripLength;
 state.here=routePoint(sample,state.progress);
 state.soc=Math.max(0,state.soc-100*d/full());
 if(state.demoStops?.length&&state.progress>=state.demoStops[0].at){
   state.soc=Math.max(state.soc,state.plan.rows[0].target);
   state.demoStops.shift();
 }
 if(state.miles<=.01)playing=false;
 const now=demoTurn();
 if(!state.muted && state.lastTurn!==now.turn && window.speechSynthesis){
   demoSpeech(now.turn);state.lastTurn=now.turn;
 }
 render();
}
// Keep the control under a finger stable until Android dispatches its click.
let holdingControl=false,heldUpdate=false;
document.addEventListener('pointerdown',e=>{
 if(isTrip && e.isPrimary && e.target.closest('button,summary'))holdingControl=true;
},true);
function releaseControl(){
 if(!holdingControl)return;
 holdingControl=false;
 if(heldUpdate){heldUpdate=false;setTimeout(sync,0)}
}
for(const event of ['pointerup','pointercancel','blur'])window.addEventListener(event,releaseControl);
function sync(){
 if(!mapReady||!phone)return;
 if(holdingControl){heldUpdate=true;return}
 const incremental=typeof phone.stateSince==='function';
 if(incremental&&document.hidden)return;
 const seen=incremental&&isTrip?state._update||0:0;
 const json=incremental?phone.stateSince(seen):phone.state();
 if(json&&json!==lastSnapshot){
   const next=JSON.parse(json);
   if(seen&&next.tripId===state.tripId){
     if(!('line' in next))next.line=state.line;
     if(!('plot' in next))next.plot=state.plot;
   }
   const started=waitingTrip&&next.tripId===waitingTrip;
   if(started){
     clearTimeout(startWatch);waitingTrip='';
     back(true);
   }
   const reviewNow=next.review&&(started||!isTrip||state.tripId!==next.tripId);
   if(!next.review&&modal==='review')back(true);
   const movingOff=next.speed>7&&!(state.speed>7);
   const newRoute=next.valid&&(!state.valid||next.routeVersion!==state.routeVersion);
   const resumed=(state.maps||state.external)&&!next.maps&&!next.external;
   if(started||!isTrip||state.tripId!==next.tripId||movingOff&&!gesture&&!manualView||newRoute||resumed||!next.valid)followCar();
   playing=false;isTrip=true;lastSnapshot=json;state=next;render();if(reviewNow)reviewTrip();
 }else if(!json&&isTrip&&(!incremental||json==='')){
   isTrip=false;state=demo();lastSnapshot='';followCar();back(true);render();plan();
 }
 if(isTrip&&phone.fromCheckIn?.(state.tripId)&&state.external&&!state.review&&state.crossing&&state.booking){
   back(true);bookingDialog();return;
 }
 if(isTrip&&phone.fromCard?.(state.tripId)&&state.external&&!state.review){
   back(true);
   if(reserveProblem())showDecision();
   else if((state.chargingNow||state.chargeStats)&&state.speed<=7&&!state.decision?.urgent)openCharge();
   else if(state.valid){
     if(state.faster)$('traffic').click();
     else openCorridor(true);
   }
 }
}
$('mode').onclick=()=>{
 if(isTrip)return openBatteryCard();
 if(state.miles<.1){state=demo();skipped.clear()}
 playing=!playing;if(playing)followCar();render();
};
$('focus').onclick=toggleMapView;
document.addEventListener('visibilitychange',()=>{
 if(!document.hidden&&isTrip){followCar();sync();render()}
 else if(!document.hidden&&mapReady)checkParkedCharge();
});
$('credits').onclick=()=>{if(phone)phone.credits();else window.open('https://www.openstreetmap.org/copyright','_blank','noopener')};
function openSheet(key,title,body){
 $('settingsButton')?.remove();
 if(modal==='plan')stopDiscovery();
 $('overlay').classList.remove('landing');$('close').innerHTML=icon('close');$('close').ariaLabel='Close';
 document.querySelector('article').classList.toggle('reviewSheet',key==='review');
 modal=key;refreshMap();$('overlay').hidden=false;document.body.style.overflow='hidden';
 $('sheetTitle').textContent=title;
 $('sheet').dataset.view=key;document.querySelector('main').inert=true;
 $('sheet').innerHTML=body+'<div id="error" role="alert"></div>';
 document.querySelector('article').scrollTop=0;
 if(key!=='plan')$('close').focus({preventScroll:true});
}
function back(force=false){
 if($('diagnostics')?.open){$('diagnostics').close();if(!force)return true}
 if($('bookingDialog')?.open){$('bookingDialog').close();if(!force)return true}
 if(!force&&$('sharePlace').open){discardPlace();return true}
 if($('chargerMap')?.open){if(force)$('chargerMap').close();else{mapBack();return true}}
 if($('corridor')?.open){
   if(!force&&$('corridor').site){leaveChoice($('corridor'));return true}
   $('corridor').close();if(!force)return true
 }
 if($('cardEditor')?.open){$('cardEditor').close();if(!force)return true}
 if($('historyDialog')?.open){$('historyDialog').close();if(!force)return true}
 if($('preferences')?.open){
   if(!force){leavePreferences();return true}
   $('preferences').close();
 }
 if(!modal)return false;
 if(!force&&modal==='review'&&choosingFirst){choosingFirst=false;drawReview();document.querySelector('article').scrollTop=0;return true}
 if(!force&&modal==='detail'&&fromChargersAhead){allStops(true);return true}
 if(modal==='plan'){
   if(waitingTrip&&force!==true)return true;
   if(force!==true&&$('editSearch')){clearDestination();revealDestination();return true}
   if(force!==true&&$('overlay').classList.contains('landing')){stopDiscovery();return false}
   stopDiscovery();$('overlay').classList.remove('landing');
   if($('tom'))$('tom').value='';
 }
 modal='';refreshMap();document.querySelector('main').inert=false;$('overlay').hidden=true;document.body.style.overflow='';return true;
}
$('close').innerHTML=icon('close');$('close').onclick=()=>back(!waitingTrip);
$('overlay').onclick=e=>{if(e.target===$('overlay'))back()};
document.addEventListener('keydown',e=>{if(e.key==='Escape'){e.preventDefault();back()}});
document.addEventListener('click',e=>{
 const target=e.target.closest('[data-stop]');
 if(e.target.closest('[data-cancel]'))phone.via(0,0,true);
 if(e.target.closest('[data-restore]')){
   if(isTrip)phone.restore();else skipped.clear();
   sync();render();
 }
 if(target&&state.review)return reviewTrip();
 if(target)details(visibleStops()[+target.dataset.stop]);
 if(e.target.closest('[data-retry]')&&phone)phone.retry();
});
function navigate(p){if(phone){if(p===state && (state.via||state.shuttle))phone.viaMaps();else phone.navigate(p.lat,p.lon)}}
function allStops(restore=false){
 if(restore!==true){siteOrder='distance';favouritesOnly=false}
 openSheet('stops','Chargers ahead',`${browseLink()}<div class="siteTabs"><button data-order="distance">On route</button><button data-order="count">Largest</button><button data-order="free">Most free</button></div>
 <div class="aheadSummary"><div id="siteSummary" role="status"></div>
 <button id="aheadSaved" type="button" aria-pressed="false" ${isTrip?'':'hidden'}>${favGlyph(17)} Favourites <span id="aheadCount"></span></button></div>
 <p class="siteHint" id="siteGuide"></p>
 <p class="siteHint" hidden id="teslaStatus">Tesla access list unavailable. Superchargers excluded.</p><div id="list"></div><div id="aheadOutside"></div><div id="fallbackSummary"></div>
 <p>Counts cover CCS connectors, which can share charging bays. The list samples sites within ${routeLimit(state.siteRadius??.65)} of the route adding at most ${routeLimit(state.maxDetour??1.25)}. Check access before relying on a site.</p>
 <button class="secondary" id="near">Search nearby in Maps</button>`);
 $('aheadSaved').onclick=()=>{favouritesOnly=!favouritesOnly;refreshSites()};
 for(const b of document.querySelectorAll('[data-order]'))b.onclick=()=>{siteOrder=b.dataset.order;refreshSites()};
 refreshSites();
 if(restore===true)document.querySelector('article').scrollTop=chargerListScroll;
 $('near').onclick=()=>{if(phone)phone.nearby();else window.open('https://www.google.com/maps/search/?api=1&query=CCS+charging+station','_blank','noopener')};
}
let fromChargersAhead=false,chargerListScroll=0;
function details(s){
 if(!s)return;
 fromChargersAhead=modal==='stops';
 chargerListScroll=fromChargersAhead?document.querySelector('article').scrollTop:0;
 clearFacilities();currentStop=s;openSheet('detail',s.name,'<div id="detail"></div>');updateDetail();
}
function updateDetail(){
 const s=visibleStops().find(v=>v.lon===currentStop.lon && v.lat===currentStop.lat);
 if(s&&batteryPending()){
   $('detail').innerHTML=`<div class="row siteDetail">${networkTile(s)}<div class="grow">${siteTitle(s)}${siteLine(s,true)}</div></div>${serviceLine(s)}${starControl(s)}${teslaAccessNote(s)}<p>${dist(s.distance)} away. Waiting for a battery reading to check reachability.</p><button class="secondary" id="awaitBattery">Battery &amp; adapter</button>`;
   $('awaitBattery').onclick=car;return;
 }
 if(!s){$('detail').innerHTML='<p>This station is no longer ahead on your route.</p>';return}
 const p=stopPct(s),required=s.target??Math.ceil(arrivalReserve()+(state.miles+s.extra-s.distance)*100/full());
 const fallback=visibleStops().find(t=>reachesNow(t)&&t.free>0&&t.distance>s.distance+.12&&(t.lon!==s.lon||t.lat!==s.lat));
 $('detail').innerHTML=`<div class="row siteDetail">${networkTile(s)}<div class="grow">${siteTitle(s)}${siteLine(s,true)}</div></div>${serviceLine(s)}${starControl(s)}${teslaAccessNote(s)}
 <h3>${s.count>=LARGE_SITE?'Large site · ':''}${dist(s.distance)} away</h3>${s.report?'':`<p>${isTrip?'No fresh occupancy report':'Simulated availability'}</p>`}<h3>${p<0?'Out of range':Math.floor(p)+'% at the charger'}</h3>
 <p>${p>=0 && !safeApproach(s)?'Below reserve on the way to this charger. ':''}${state.via?"Estimates include earlier planned charges. ":""}${required>100?'Another charging stop will be needed.':'Leave with at least '+Math.max(arrivalReserve(),required)+'% to target your reserve at the destination.'}</p>
 <div class="note">${stopCost(s)}${isTrip?`i3 limit ${carLimit()} kW · up to ${siteLimit(s)} kW here.${s.teslaSite?'':' Check access and availability.'}`:'Demo station. Location and power are illustrative.'}${fallback?'<br>Alternative within reserve · '+escapeText(fallback.name)+' ('+dist(fallback.distance)+')':''}</div>
 ${nextSiteAction(s)}
 ${isTrip && reachable(s)?'<button id="via" class="primary">Add charging stop</button>':''}
 ${isTrip?chargerInfo(s):''}${!isTrip||p<0||s.free===0?'<button id="choose" class="primary">'+(!isTrip?'Plan a real trip':'Search nearby instead')+'</button>':''}${isTrip?siteExtras(s):''}<button class="secondary" id="skip">Skip this charger</button><button class="link" id="others">Other chargers</button>`;
 if($('via'))$('via').onclick=()=>{phone.via(s.lat,s.lon,false);followCar();back(true)};
 if($('choose'))$('choose').onclick=()=>!isTrip?plan():phone.nearby();
 $('skip').onclick=()=>{
   if(isTrip)phone.skip(s.lat,s.lon);else skipped.add(s.lon);
   back();sync();render();
 };
 $('others').onclick=()=>allStops(fromChargersAhead);
}
