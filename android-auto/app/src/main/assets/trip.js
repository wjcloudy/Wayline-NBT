// Charging stops and incidents share the current trip's route distances.
const activePlan=()=>state.plan?.active?state.plan:null;
const countStops=n=>n+' stop'+(n===1?'':'s');
const pct=n=>!Number.isFinite(n)?'—':n<0?'Out of range':Math.floor(n)+'%';
// A departure target is a minimum. Never depict an instruction to discharge.
function noTopUp(s){
 return !s.tooFar&&s.safe!==false&&Number.isFinite(s.arrival)&&s.arrival<=100&&
   Number.isFinite(s.target)&&s.target>0&&s.target<=100&&s.arrival>=s.target;
}
function visitLevel(s,withTime=false){
 const level=pct(s.arrival);
 if(s.tooFar||s.target>100)return 'Next leg too far';
 if(!Number.isFinite(s.arrival)||s.arrival<0||!Number.isFinite(s.target)||s.target<=0)return level;
 if(s.arrival>=s.target)return level+(noTopUp(s)?' · No charge needed':' · Check next leg');
 return level+' → '+s.target+'%'+(withTime&&s.minutes>0?' · '+s.minutes+' min':'');
}
function leaveLevel(s){
 if(s.tooFar||s.target>100)return 'Too far';
 if(!(s.target>0)||!Number.isFinite(s.arrival)||s.arrival<0)return '—';
 return pct(Math.max(s.arrival,s.target));
}
// A top-up away from the planned stop does not complete that stop.
function onwardSite(){
 return state.plan?.rows[state.chargingNow?1:0];
}
function chargerName(site){
 return [site.brand,site.name!==site.brand?site.name:''].filter(Boolean).join(' · ')||'CCS charger';
}
function legEstimate(site){
 if(reachesNow(site))return pct(direct(site))+(chargeMode(state)?' if leaving now':' on arrival');
 if(site.requiredPct>100)return 'Out of range';
 if(chargeMode(state)&&site.requiredPct>state.soc)return 'Need '+Math.ceil(site.requiredPct)+'% to leave';
 return 'Below reserve';
}
function nextChargerCard(){
 if(!isTrip||state.review||!state.valid||batteryPending())return '';
 const site=onwardSite(),set=site&&state.plan.active;
 if(!site)return `<button type="button" data-next-charger class="nextCharger empty">${icon('plug',22)}<span>Choose next charger</span>${icon('next',18)}</button>`;
 const label=set?'Next charger':'Suggested charger';
 const eta=Number.isFinite(site.etaMinutes)?new Date(Date.now()+site.etaMinutes*60000).toLocaleTimeString('en-GB',{hour:'2-digit',minute:'2-digit'}):'';
 return `<button type="button" data-next-charger class="nextCharger${eta?' timed':''}">
 ${eta?`<span class="nextTiming"><time><small>ETA</small> ${eta}</time><b>${label} · ${dist(site.distance)}</b></span>`:''}
 ${networkTile(site)}<span class="nextBody">
 ${eta?'':`<small>${label} · ${dist(site.distance)}</small>`}
 <strong class="trim">${escapeText(chargerName(site))}</strong>
 <span class="trim${!reachesNow(site)||site.free===0?' amber':''}">${legEstimate(site)} · ${availability(site)}</span></span>
 <span class="nextAction"><b>${set?'Change':'Choose'}</b></span></button>`;
}
function nextCharge(i=0,all=false){
 const p=activePlan(),s=p?.rows[i];
 if(!s)return '';
 const location=s.brand&&s.name&&s.name!==s.brand?s.name:'';
 const liveLine=location?`<small class="trim"><span class="${s.free>0?'ok':''}">${availability(s)}</span> · ${escapeText(location)}</small>`:siteLine(s);
 return `<button class="stop planned" data-plan>${networkTile(s,i+1)}<span class="grow">${siteTitle(s)}${all?siteAddress(s):''}
 ${all&&s.report?siteLine(s,true):s.safe?(all?siteLine(s):liveLine):'<small class="amber">'+(s.full?'None free':'Check this leg')+'</small>'}</span>
 <span><b>${dist(s.distance)}</b><small>${visitLevel(s)}</small>${all?'<small>Planned</small>':''}</span>${icon('next',16)}</button>`;
}
function showPlan(){
 if(state.review)return reviewTrip();
 openSheet('itinerary','Charge plan','<div id="itinerary"></div>');
 drawPlan();
}
function drawPlan(){
 const plan=state.plan,rows=plan?.rows||[],active=plan?.active;
 let body='';
 if(batteryPending())body=state.obdPaused?'':'<p>Waiting for the i3 battery to calculate charge stops.</p>';
 else if(!state.valid)body='<p>Waiting for a current route.</p>';
 else if(!rows.length){
   body=directSafe()?`<h3>Direct to ${escapeText(state.name)}</h3><p>${pct(forecast())} predicted at arrival. No charging needed.</p>`:
   `<p class="amber">${escapeText(state.chargeStatus||'No complete route within reserve. Check other charging options before continuing.')}</p>`;
 }else{
   body=`<div class="planHero"><div>${active?'On route':'Suggested'} · ${countStops(rows.length)}</div><strong>~${duration(plan.minutes)} charging</strong><div>${planCost(plan)}</div>
    <div>${plan.possible?pct(plan.finalPct)+' at destination if you meet each target':'Check each leg before continuing'}</div></div>`;
   body+=browseLink();
   for(const [i,s] of rows.entries()){
     body+=`<div class="leg">${state.pinned?.includes(s.id)?'<b class="ok">Chosen stop</b>':''}<div class="row">${networkTile(s,i+1)}<div class="grow">${siteTitle(s)}${siteAddress(s)}${siteLine(s,true)}</div>
       ${active&&isTrip&&!(state.chargingNow&&i===0)?`<button class="link" data-remove="${escapeText(s.id)}">Remove</button>`:''}</div>
       <div class="legStats"><span>Drive<b>${dist(s.leg)}</b></span><span>Arrive<b>${pct(s.arrival)}</b></span><span>Charge<b>${noTopUp(s)?'None':duration(s.minutes)}</b></span><span>Leave at<b>${leaveLevel(s)}</b></span></div>
       <div class="sub">${siteLimit(s)} kW limit for this stop</div>${stopCost(s)}${starControl(s)}${teslaAccessNote(s)}${chargerInfo(s)}${s.safe?'':`<strong class="amber">${s.full?'No free ports reported':s.tooFar?'Next leg exceeds battery capacity':'Below reserve on the way to this stop'}</strong>`}</div>`;
   }
   body+=`<div class="row"><b>${escapeText(state.name)}</b><b>${dist(Math.max(0,state.miles-rows.at(-1).distance))} last leg</b></div>
   <p>${active?'Direct without charging · '+pct(forecast())+'. ':''}Targets include up to 3% extra above reserve. Charging times are estimates. Check site access and availability.</p>`;
   if(!active&&plan.possible)body+='<button class="primary" data-apply>Route through these stops</button>';
 }
 if(!rows.length)body+=browseLink();
 if(state.mapsPending&&state.valid&&plan?.possible&&(active||!rows.length&&directSafe())){
   const note=state.mapsNextOnly?'Only the next leg will be sent. Return here after charging to send the following leg.':'Check the new route in Maps and tap Start if prompted.';
   const charge=state.chargingNow&&state.soc<rows[0]?.target;
   body=`<div class="mapsUpdate"><p>Google Maps still has the previous route. ${charge?'Charge to '+rows[0].target+'% before leaving. ':''}${note}</p><button class="primary" data-update-maps>Update Google Maps ${icon('arrow',18)}</button></div>`+body;
 }
 if(isTrip&&(state.maps||state.external)&&state.valid&&!batteryPending()&&!active&&!directSafe()){
   body='<div class="note amber"><strong>Charging needed to keep your reserve</strong><br>'+pct(forecast())+' direct · '+arrivalLabel()+' reserve</div>'+body;
   body+='<button class="secondary" id="findNearby">Search nearby in Maps</button>';
 }
 if(active||state.via)body+='<button class="link clearPlan" data-clear>Clear remaining stops</button>';
 if(!isTrip&&!active)body+='<button class="primary" data-demo>Try two charging stops</button>';
 if(!batteryPending())body+='<button class="secondary" data-charge>Charge status</button>';
 body+='<button class="secondary" data-browse>Browse chargers</button>';
 $('itinerary').innerHTML=nextChargerCard()+recalcControl()+(isTrip&&state.valid?overviewButton():'')+obdControl()+body;
 if($('findNearby'))$('findNearby').onclick=()=>phone.nearby();
}
function fasterCard(d){
 const review=d.extra>0||state.maps||state.external;
 const charge=Math.round(d.newCharge-d.oldCharge);
 const reason=d.live?'Traffic':'Estimate · traffic off';
 const difference=charge===0?'same charge time':(charge>0?'+':'')+charge+' min charging';
 return `<div class="fastCard"><button type="button" data-faster="details" class="fastIntro">
 <strong>Save ~${d.gain} min</strong><span>${escapeText(d.via||'Alternative route')} · ${dist(d.fork)} ahead</span>
 <small>${reason} · ${difference}</small></button>
 <button type="button" class="fastStay" data-faster="keepRoad" data-id="${escapeText(d.id)}">Keep</button>
 <button type="button" class="fastUse" data-faster="${review?'details':'faster'}" data-id="${escapeText(d.id)}">${review?'Review':'Use'}</button></div>`;
}
function fasterDetails(s){
 const d=s.faster;
 if(!d)return s.fasterRoutes?`<p class="routeCheck">${s.checkingRoads?'Comparing driving and charging times…':s.checkAge>=0&&s.checkAge<600?escapeText(s.routeCheck)+' · '+Math.floor(s.checkAge/60)+' min ago':'Faster route checks on'}${s.trafficEnabled?'':' · Traffic off'}</p>`:'';
 const maps=s.maps||s.external;
 const row=(label,u,v)=>`<div><span>${label}</span><span>${u}</span><b>${v}</b></div>`;
 const source=d.live?'TomTom incidents · '+(d.age<60?'just now':'1 min ago')+' · next '+dist(Math.min(45,s.miles)):'Traffic off · driving and charging estimates only';
 return `<div class="fastDetail"><h3>Save ~${d.gain} min via ${escapeText(d.via||'another road')}</h3>
 <p>${source}. Charging queues excluded.</p>
 <div class="driveCompare">${row('Remaining','Current','New')}
 ${row('Driving',duration(d.before-d.oldDelay-d.oldCharge),duration(d.after-d.newDelay-d.newCharge))}
 ${d.live?row('Traffic','+'+d.oldDelay+' min','+'+d.newDelay+' min'):''}
 ${row('Charging',d.oldCharge+' min',d.newCharge+' min')}${row('Total',duration(d.before),duration(d.after))}</div>
 <p>${d.extra?'Adds '+countStops(d.extra)+' · ':'Confirmed stops kept · '}${pct(d.arrival)} at destination.</p>
 ${d.extra?d.rows.map(r=>`<p><b>${escapeText(r.brand||r.name)}</b> · ${escapeText(r.name)}<br>${visitLevel(r,true)}</p>`).join(''):''}
 ${maps?'<p>Google Maps chooses its own roads. After accepting, tap Update Google Maps to send the stops.</p>':''}
 <button class="primary" data-faster="faster" data-id="${escapeText(d.id)}">Use faster route</button>
 <button class="link" data-faster="keepRoad" data-id="${escapeText(d.id)}">Keep current route</button></div>`;
}
document.addEventListener('click',e=>{
 const b=e.target.closest('[data-faster]');if(!b||!isTrip||!state.faster)return;
 const choice=b.dataset.faster;
 if(choice==='details'){$('traffic').click();return}
 if(state.faster.id!==b.dataset.id)return;
 phone.editPlan(choice,b.dataset.id);
 if(modal==='traffic')back();
});
function incidentDistance(x){
 if(!Number.isFinite(x.distance))return 'Location unknown';
 if(x.distance<.015)return x.matched?'Here':'Nearby';
 const label=turnDistance(x.distance*1609.344);
 return x.matched?label+' ahead':'Near route · '+label;
}
function incidentDelay(x){
 if(!(x.delay>0))return 'Delay unknown';
 return x.delay<60?'<1 min delay':'+'+duration(x.delay/60);
}
function trafficBadge(t){
 const button=$('traffic'),items=t?.items||[];
 // A nearby side road must not obscure the next incident on our route.
 const item=items.find(x=>x.matched)||items[0];
 button.classList.toggle('hasReport',!!item);
 if(!item){
   const text=t?t.delay?' +'+t.delay+' min':'':state.trafficStatus==='Traffic key needed'?' off':' —';
   button.innerHTML=`<i class="${t?.delay?'incident':t?'checked':''}"></i>Traffic${text}`;
   button.removeAttribute('aria-label');
   return;
 }
 const name=item.text||'Traffic incident',details=incidentDistance(item)+' · '+incidentDelay(item);
 button.setAttribute('aria-label','Traffic. '+name+'. '+details+(item.matched?'':'. Excluded from ETA'));
 button.innerHTML=`<span><b><i class="incident"></i>${escapeText(name)}</b><small>${escapeText(details)}</small></span>`;
}
function trafficPanel(){
 const t=state.traffic;
 if(!state.trafficEnabled)resetFlow();
 $('credits').textContent=(isTrip&&(t||showFlow)?'© TomTom · ':'')+(isTrip&&state.speedLimit?'Valhalla · ':'')+'OpenFreeMap · © OpenMapTiles · © OpenStreetMap';
 trafficBadge(t);
 if(modal!=='traffic')return;
 let html=fasterDetails(state);
 html+=state.trafficStatus?`<h3>${escapeText(state.trafficStatus)}</h3>`:'';
 if(state.trafficEnabled){
   if(state.pollMinutes)html+=`<p>Checking every ${state.pollMinutes===1?'minute':state.pollMinutes+' minutes'}${state.trafficUsage?.saving?' · Saving requests':''}</p>`;
   else if(state.review&&!state.trafficUsage?.paused)html+='<p>Automatic checks start with navigation.</p>';
   html+=`<button class="secondary" id="flow">${showFlow?'Hide':'Show'} traffic flow</button><p id="flowStatus">${escapeText(flowStatus)}</p><p>Yellow and red indicate slower roads. Flow tiles use your TomTom quota as you move and refresh every two minutes.</p>`;
 }
 if(!t&&state.trafficEnabled)html+='<p>No incident delay is included in the ETA.</p>';
 else if(!t)html+='<p>Start a trip with a TomTom key enabled for Traffic API under Traffic &amp; data. No traffic delay is included.</p>';
 else{
   html+=`<p>${isTrip?'TomTom · updated '+Math.floor(t.age/60)+' min ago':'Simulated incidents'} · next ${dist(Math.min(45,state.miles))}</p>
   <h3>${t.delay?'+'+t.delay+' min in ETA':t.items.length?'Incidents nearby':'No matching incidents reported'}</h3>`;
   for(const x of [...t.items].sort((a,b)=>Number(b.matched)-Number(a.matched)))html+=`<div class="leg"><strong>${escapeText(x.text)}</strong><div class="sub">${escapeText(incidentDistance(x))} · ${escapeText(incidentDelay(x))}${x.matched?'':' · Excluded from ETA'}</div></div>`;
   html+='<p>Orange and red mark reported incidents near your route. Only matched stretches add delay to ETA. Reports can cover nearby roads and omit other congestion. Wayline waits for your approval before changing roads.</p>';
 }
 $('reports').innerHTML=html+trafficMeter(state.trafficUsage);
 if($('flow'))$('flow').onclick=()=>{
    if(showFlow)resetFlow();else showFlow=true;
    back();render();
 };
}
$('traffic').onclick=()=>{openSheet('traffic','Traffic ahead','<div id="reports"></div>');trafficPanel()};
function learning(){
 const s=state;
 if(!$('learning')||!isTrip||!s.baseline)return;
 $('learning').innerHTML=`<h3>${escapeText(s.profile)} · efficiency</h3>
 <p>Energy use vs the i3 model</p>
 <div class="row">Current forecast <b>${trimPercent(s.effective||s.baseline)}</b></div>
 <div class="row">This trip · ${dist(s.shortMiles)} <b>${s.shortMiles?trimPercent(s.recent):'Waiting'}</b></div>
 <div class="row">Long term · ${dist(s.learnedMiles)} <b>${s.learnedMiles?trimPercent(s.baseline):'Waiting'}</b></div>
 <p>${efficiencyText(s.efficiency,efficiencyChoice())} equivalent. ${s.live?'Learning from consistent battery drops on route.':'Learning paused until live readings resume.'} Changing the starting efficiency resets this car’s history.</p>`;
}
document.addEventListener('click',e=>{
 const b=e.target.closest('button');if(!b)return;
 if(b.hasAttribute('data-update-maps'))return openMaps();
 if(b.hasAttribute('data-plan'))return showPlan();
 if(b.hasAttribute('data-browse'))return allStops();
 if(b.hasAttribute('data-demo')){state=demo();state.soc=31;state.demoStops=examples.slice(0,2);skipped.clear();playing=false;followCar();render();return}
 if(!b.matches('[data-clear],[data-apply],[data-remove]'))return;
 if(b.dataset.remove&&state.pinned?.includes(b.dataset.remove)){
   openCorridor();
   const dialog=$('corridor');
   if(dialog)Array.from(dialog.querySelectorAll('[data-choose]')).find(el=>el.dataset.choose===b.dataset.remove)?.click();
   return;
 }
 if(isTrip)phone.editPlan(b.hasAttribute('data-clear')?'clear':b.dataset.remove?'remove':'apply',b.dataset.remove||'');
 else state.demoStops=[];
 back();render();
});
function simulation(){
 const start=28,end=35;
 const delay=Math.max(0,Math.round(6*(end-Math.max(start,state.progress))/(end-start)));
 state.traffic={age:0,delay,items:state.progress>=end?[]:[{start,end,delay:360,distance:Math.max(0,start-state.progress),matched:true,text:'M40 · Slow traffic'}]};
 state.minutes=74*state.miles/tripLength+delay;
 const stops=state.demoStops||[];
 if(!stops.length){state.plan=null;state.via='';return}
 let pos=state.progress,charge=state.soc,minutes=0;
 const rows=stops.map((s,i)=>{
    const leg=s.at-pos,arrival=charge-leg*100/full(),target=Math.min(100,Math.ceil((stops[i+1]?state.reserve:arrivalReserve())+3+((stops[i+1]?.at??tripLength)-s.at)*100/full()));
    charge=Math.max(arrival,target);pos=s.at;
    const time=charge>arrival?3+chargeMinutes(Math.max(0,arrival),charge,.95*siteLimit(s)):0;minutes+=time;
    return {...s,leg,distance:s.at-state.progress,arrival,target,minutes:time,safe:arrival>=state.reserve};
 });
 state.plan={active:true,rows,minutes,possible:rows.every(r=>r.safe)&&charge-(tripLength-pos)*100/full()>=arrivalReserve(),finalPct:charge-(tripLength-pos)*100/full()};
 state.via=rows[0].brand;
}
