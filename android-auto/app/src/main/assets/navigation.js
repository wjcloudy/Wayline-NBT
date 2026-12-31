// A glanceable driving view. Google Maps keeps its own turn instructions.
const arrivalReserve=()=>state.destinationReserve??(state.destinationPct||state.reserve);
const arrivalLabel=()=>state.destinationPct?state.destinationPct+'%':reserveLabel();
Object.assign(paths,{
 uturn:'M18 22V8a6 6 0 0 0-12 0v9m-4-4 4 5 4-5',
 route:'M5 17V9a4 4 0 0 1 4-4h6a4 4 0 0 1 4 4v6M5 17a2 2 0 1 0 0 4 2 2 0 1 0 0-4M15 12l4 4 4-4',
 radar:'M3 12a9 9 0 0 1 18 0v4H3v-4M12 13l4-5',
 share:'M12 15V3m-5 5 5-5 5 5M5 14v6h14v-6'
});
// One continuous silhouette keeps the arrowhead clear of the bend.
function turnSymbol(arrow,size){
 if(arrow==='fork'||arrow==='veer'){
   // Keep the unused road separate from the arrowhead, even at small sizes.
   return `<svg viewBox="0 0 48 48" width="${size}" height="${size}" aria-hidden="true" stroke="none" fill="currentColor">
     ${arrow==='fork'?'<path opacity=".42" d="M12 35V31C12 22 5 20 5 9V4H11V9C11 17 18 21 18 31V35Z"/>':''}
     <path d="M11 45V34Q11 26 17 20L27 10L20 3L44 2L43 26L33 16L23 26Q19 30 19 35V45Z"/>
   </svg>`;
 }
 if(arrow!=='left'&&arrow!=='right')return icon(arrow,size);
 const transform=arrow==='right'?'translate(48 0) scale(-1 1)':'';
 return `<svg viewBox="0 0 48 48" width="${size}" height="${size}" aria-hidden="true" fill="currentColor" stroke="none">
   <path transform="${transform}" d="M2 15 19 1v10h10c9 0 15 6 15 15v19h-8V26c0-5-2-7-7-7H19v10Z"/></svg>`;
}
function roundSymbol(s){
 const n=Number.isInteger(s.roundExit)&&s.roundExit>0?s.roundExit:'';
 const flip=s.drivingSide==='right'?-1:1;
 return `<svg viewBox="0 0 60 60" width="60" height="60" aria-hidden="true">
 <g transform="translate(30 27) scale(${flip} 1)" fill="none" stroke="currentColor" stroke-width="5" stroke-linejoin="round" stroke-linecap="round">
 <path d="M0 29V20a20 20 0 1 1 15-7m-1-10 1 10 10-1"/></g>
 <text x="30" y="34" text-anchor="middle" stroke="none" fill="currentColor" font-size="21" font-weight="700">${n}</text></svg>`;
}
function turnBoard(s){
 const stats=s.chargeStats;
 const held=heldCharge(s);
 if(receivingCharge(s)||(held&&!s.decision?.urgent)){
   const check=s.plan?.possible===false||(!s.plan?.active&&!directSafe())||s.decision?.urgent;
   const time=stats.minutes===0?stats.target+'% reached'+(check?' · Check charge plan':''):stats.minutes>0?'~'+duration(stats.minutes)+' to '+stats.target+'%':held?'Waiting for update':'Live battery power';
   const el=$('directions');
   el.className='viaGoogle';
   panelHTML(el,`<div class="turnIcon">${icon('bolt',25)}</div><div class="grow"><div class="turnTop"><b>${held?'Last reading':'Charging'} · ${(held||s.kw).toFixed(1)} kW</b></div><div class="maneuver">${time}</div></div>`);
   return;
 }
 const maps=s.external||s.maps||s.review;
 let arrow='straight',mirror=false;
 const side=s.side||'',round=['rotary','roundabout'].includes(s.kind);
 if(!s.valid)arrow='live';
 else if(['arrive','charging stop'].includes(s.kind))arrow='flag';
 else if(side==='uturn'){arrow='uturn';mirror=s.drivingSide==='left'}
 else if(['off ramp','fork'].includes(s.kind)||side.includes('slight')){
   arrow=s.kind==='fork'?'fork':'veer';mirror=side.includes('left');
 }else if(side.includes('left'))arrow='left';
 else if(side.includes('right'))arrow='right';
 const title=s.review?'Route preview':maps?s.external?'Google Maps':s.valid&&!batteryPending()&&!directSafe()&&!s.via?'Check charging stops':'Trip overview':s.valid?turnDistance(s.metres||0):'Wayline';
 const detail=s.review?'Navigation hasn’t started':maps?s.valid?'Range follows Wayline’s route':s.status:s.valid?s.turn:s.status;
 const sign=s.valid&&!s.chargingNow&&s.sign&&!detail?.includes(s.sign)?s.sign:'';
 const lanes=!maps&&s.valid&&!s.chargingNow&&/^[01]{2,8}$/.test(s.lanes||'')&&s.lanes.includes('1');
 const then=!s.chargingNow&&s.following&&s.metres<650&&s.nextMetres>0&&s.nextMetres<400?s.following:'';
 const extra=lanes?`<div class="laneGroup" aria-label="Use lanes ${[...s.lanes].flatMap((v,i)=>v==='1'?[i+1]:[]).join(', ')} from the left">${[...s.lanes].map(v=>`<span class="${v==='1'?'selectedLane':''}">${icon('straight',21)}</span>`).join('')}</div>`:
   then&&!maps&&s.valid?`<span class="trim">Then · ${escapeText(then)}</span>`:'';
 const el=$('directions');
 el.className=maps?'viaGoogle':!s.valid?'seeking':'';
 panelHTML(el,`<div class="turnIcon" style="transform:scaleX(${mirror?-1:1})">${round&&s.valid&&!maps?roundSymbol(s):turnSymbol(maps?'nav':arrow,maps?25:54)}</div>
 <div class="grow"><div class="turnTop"><b>${title}</b>${!maps&&!s.chargingNow&&s.exit&&s.valid?`<span class="trim">Exit ${escapeText(s.exit)}</span>`:''}</div>
 <div class="maneuver">${escapeText(detail||'Updating route')}</div>${!maps&&sign?`<div class="roadSign trim">${escapeText(sign)}</div>`:''}</div>
 ${maps?s.valid?`<button type="button" data-overview class="boardOverview">${icon('fit',18)}Overview</button>`:'':`<button id="sound" aria-label="${s.muted?'Enable':'Mute'} spoken directions" aria-pressed="${!s.muted}">${icon(s.muted?'silent':'sound',24)}</button>`}
 ${extra?`<div id="afterTurn">${extra}</div>`:''}`);
 if($('sound'))$('sound').onclick=()=>phone.mute(!s.muted);
}
function decisionCard(d){
 const free=d.partial?availability(d):d.free>=0?d.free+'/'+d.count+' free':'Free unknown';
 return `<button id="recommend" class="${d.urgent?'urgent':''}">${icon(d.urgent?'warn':'bolt',23)}<span class="grow"><b>${escapeText(d.title)}</b><small class="trim">${escapeText(d.name)} · ${dist(d.miles)} · ${d.turnOff?'Exit ~'+dist(d.turnOff):free}</small></span>${icon('next',19)}</button>`;
}
let warnedStop='',recoveredAt=0;
function reserveProblem(){
 return isTrip&&state.valid&&!state.review&&!state.chargingNow&&!batteryPending()&&
   state.decision?.cause==='reserve'&&activePlan()&&onwardSite()?.id;
}
function checkReservePopup(){
 const id=reserveProblem();
 if(!id){
   if(!isTrip||!activePlan()||state.review){warnedStop='';recoveredAt=0}
   else if(warnedStop&&state.valid&&!batteryPending()&&onwardSite()&&reachesNow(onwardSite())){
     if(!recoveredAt)recoveredAt=Date.now();
     if(Date.now()-recoveredAt>=120000)warnedStop='';
   }else recoveredAt=0;
   return;
 }
 recoveredAt=0;
 if(document.hidden||modal||state.editing||state.chargeStats?.receiving||document.querySelector('dialog[open]'))return;
 const key=state.tripId+'|'+id;
 if(key===warnedStop)return;
 showDecision();
}
function showFallbackChoices(d){
 const current=onwardSite(),box=$('proposal');
 const sites=routeSites().filter(s=>s.id!==current.id&&s.distance>0&&nextEligible(s)&&reachesNow(s));
 const score=s=>s.id===d.replace?0:s.free>0?1:2;
 sites.sort((a,b)=>score(a)-score(b)||a.distance-b.distance);
 const why=direct(current)>=0&&direct(current)<state.reserve&&current.requiredPct>state.soc&&current.requiredPct<=100
   ?`At your planned speed you need at least ${Math.ceil(current.requiredPct)}% here. You have ${Math.floor(state.soc)}%.`:d.why;
 const row=s=>`<button type="button" class="fallbackSite" data-next-charger="${escapeText(s.id)}">
   ${networkTile(s)}<span class="grow"><b>${escapeText(chargerName(s))}</b>
   <small>${dist(s.distance)} · ${pct(direct(s))} arrival · ${availability(s)}</small>
   <small>${s.count?s.count+' CCS · ':''}${escapeText(detourText(s)||'Detour unknown')}</small></span>${icon('next',19)}</button>`;
 const html=`<div class="riskSummary"><strong>${escapeText(chargerName(current))} · ${dist(current.distance)}</strong>
   <b>${escapeText(d.title)}</b><span>${escapeText(why||'')}</span>
   ${d.slowerCruise?`<strong>If safe, slow to ${d.slowerCruise} ${state.metric?'km/h':'mph'} or less to help keep your reserve.</strong>`:''}</div>
   ${sites.length?`<h3>Reachable with ${reserveLabel()} reserve</h3>
   ${sites.slice(0,3).map(row).join('')}
   <p>Tap a charger to check the revised route.</p>
   ${sites.length>3?`<button class="secondary" data-next-charger>All ${sites.length} reachable chargers</button>`:''}`:
   `<h3>No other route charger in reach with reserve</h3>
    <p>Check nearby charging before continuing.</p><button class="secondary" id="fallbackSearch">Search nearby in Google Maps</button>`}
   <button class="link" data-plan>Review charge plan</button>`;
 if(box._html!==html){box.innerHTML=box._html=html}
 if($('fallbackSearch'))$('fallbackSearch').onclick=()=>phone.nearby();
}
function showDecision(){
 const d=state.decision;
 if(!d)return;
 const id=reserveProblem();
 if(id)warnedStop=state.tripId+'|'+id;
 openSheet('recommend',id?'Charger alternatives':d.title,'<div id="proposal"></div>');
 if(id)$('proposal').dataset.stop=id;
 showProposal();
}
function showProposal(){
 const d=state.decision;
 if($('proposal').dataset.stop){
   if($('proposal').dataset.stop===reserveProblem())return showFallbackChoices(d);
   if(!$('corridor')?.open)back();
   return;
 }
 if(!d){$('proposal').innerHTML='<p>Conditions changed. Check the latest charge plan.</p><button class="secondary" data-plan>Charge plan</button>';return}
 const availabilityText=d.partialAlt?availability({free:d.available,partial:true,unknownPorts:d.unknownAlt}):d.available>=0?d.available+'/'+d.ports+' free':'Free count unknown';
 $('proposal').innerHTML=`<h3>${escapeText(d.name)} · ${dist(d.miles)}</h3>
 ${d.why?`<p class="note amber">${escapeText(d.why)}</p><button class="secondary" data-next-charger>Choose another charger</button>`:''}
 <p>${d.turnOff?'Wayline exit in ~'+dist(d.turnOff)+'. ':''}${d.open||0} later sites reporting free · ${d.unknown||0} with unknown availability. Estimates follow Wayline’s route. Site distances are approximate and the turn-off may come earlier.</p>
 ${d.replace?`<div class="note"><strong>Switch from ${escapeText(state.via||'current stop')} to ${escapeText(d.alternative)}</strong><br>${dist(d.distance)} · ${availabilityText}<br>${pct(d.arrival)} arrival · +${dist(d.extra)} detour</div>
 <p>Check the recalculated legs before leaving. ${state.maps||state.external?'Send the new route to Maps after confirming.':''}</p><button class="primary" id="swap">Replace next stop</button>`:''}
 <button class="secondary" data-plan>Review charge plan</button><button class="link" id="dismissAlert">Dismiss for 5 minutes</button>`;
 if($('swap'))$('swap').onclick=()=>{phone.editPlan('replace',d.replace);back()};
 $('dismissAlert').onclick=()=>{phone.editPlan('dismiss',d.key);back()};
}
// Keep the MAX ring above the red sign when the map has vertical room.
if(window.ResizeObserver){
 const positionSpeed=new ResizeObserver(()=>{
   const available=$('map').clientHeight-$('directions').offsetHeight;
   $('roadSpeed').classList.toggle('inlineCap',available<265);
 });
 for(const id of ['map','directions'])positionSpeed.observe($(id));
}
let speedTimer;
function speedDisplay(s){
 const card=$('roadSpeed');
 clearTimeout(speedTimer);
 card.hidden=true;
 if(!isTrip||!s.valid||s.aboard||s.chargingNow||s.maps||s.external||!Number.isFinite(s.speedUntil)||s.speedUntil<=Date.now()){card.replaceChildren();return}
 const limit=Number.isInteger(s.speedLimit)&&s.speedLimit>0&&
   (s.limitUnit==='mph'?s.speedLimit<=70:s.limitUnit==='km/h'&&s.speedLimit<=130);
 const metric=limit?s.limitUnit==='km/h':s.metric;
 const unit=metric?'km/h':'mph';
 const value=Math.round(s.speed*(metric?1:1/1.609344));
 const speed=s.speedFresh&&Number.isFinite(value)&&s.speed>=5;
 if(!limit&&!speed){card.replaceChildren();return}
 // The reserve ceiling uses trip units. Match the sign's local units and
 // round down before displaying it, including when crossing the Channel.
 const converted=s.roadCeiling??s.ceiling*(metric===!!s.metric?1:metric?1.609344:1/1.609344);
 const cap=limit&&!batteryPending()&&!chargeMode(s)&&!s.review&&!s.editing&&!s.motionBlocked&&
   s.positionFresh&&s.speedFresh&&s.live&&s.batteryKnown&&s.limitsEnabled!==false&&Number.isFinite(converted)?
   Math.min(s.speedLimit,Math.floor(converted)):0;
 panelHTML(card,(speed?`<span aria-label="GPS speed ${value} ${unit}"><strong>${value}</strong>${unit}</span>`:'')+
   (limit?`<b class="speedSign" aria-label="Mapped limit ${s.speedLimit} ${unit}">${s.speedLimit}</b>`:'')+
   (cap>0?`<button class="speedCap" aria-label="Range max ${cap} ${unit}"><small>MAX</small><b>${cap}</b></button>`:'')+
   (limit&&!speed?`<small>${unit}</small>`:''));
 if(cap>0)card.querySelector('.speedCap').onclick=()=>openSheet('energy','Range speed estimate',
   `<p>The green MAX is the lower of the mapped speed limit and the motorway speed estimated to keep ${s.via?reserveLabel():arrivalLabel()} in reserve at ${escapeText(s.via||s.name)}.</p>
   <p>Follow road signs and conditions. Mapped limits may miss temporary restrictions. You don’t need to speed up to match MAX.</p>
   <button class="secondary" data-trend>Route energy</button>`);
 card.hidden=false;
 speedTimer=setTimeout(()=>{card.hidden=true;card.replaceChildren()},Math.min(4000,s.speedUntil-Date.now()));
}
function drivePanel(s,p,range,eta,minutes,cap,accepted,ecoClick=$('economy')?.onclick,liveStop=false){
 const valid=s.valid,ready=valid&&!batteryPending();
 const stops=valid&&!focused&&!s.review&&activePlan()?.rows;
 stopStrip($('driveStops'),stops||[]);
 const short=p<0;
 const strip=$('destination');
 const road=!valid?'Destination':s.crossingMiles>0?dist(s.crossingMiles)+' crossing':s.road&&!s.external?s.road:'Destination';
 const incomplete=ready&&s.plan?.rows.length&&!accepted?.possible&&!s.review;
 panelHTML(strip,`<div class="driveTime">${incomplete?'<strong class="driveOnly">Drive only</strong>':`<strong>${valid?eta:'—'}</strong>`}<span>${valid?duration(minutes)+' · '+dist(s.miles):'ETA pending'}</span></div>
 <button class="drivePlace" id="edit" aria-label="Destination ${escapeText(s.name)}"><span class="trim">${escapeText(s.name.split(',')[0])}</span><small class="trim">${escapeText(road)}</small></button>`);
 $('edit').onclick=plan;
 const navigating=isTrip&&!s.review;
 const directRisk=navigating&&ready&&!onwardSite()&&!directSafe();
 $('prediction').hidden=navigating&&ready&&!directRisk;
 if(navigating&&ready){
   panelHTML($('prediction'),directRisk?`<button class="directRisk" data-plan>${icon('bolt',18)} ${short?'Charge needed':p>=arrivalReserve()?'Check leg · reserve at risk':'Below destination reserve'} ${icon('next',17)}</button>`:'');
 }else if(ready){
   const level=short?'':Math.floor(p)+'%';
   const estimate=cap==='Charge needed'?'Needed':cap;
   const reserveRisk=!short&&!accepted?.possible&&!directSafe();
   const displayRange=short?Math.ceil(-range):Math.floor(range);
   $('prediction').innerHTML=`<button id="trend" class="${displayRange>=100&&!short?'longRange':''}">
     <span><small>${accepted?.possible?'After '+countStops(accepted.rows.length):short?'Range shortfall':reserveRisk?(p>=arrivalReserve()?'Check leg':'Below reserve'):'At arrival'}</small>
     <b>${displayRange} <i>${unit()}</i> <span class="arrivalPct">${level}</span></b></span>
     <span><small>${short?'Target':'Reserve'}</small><em>${arrivalLabel()}</em></span></button>
   <button id="economy"><small>${chargeMode(s)?'Charge status':cap==='Charge needed'?'Charging':cap==='Local roads'?'Road type':s.via?'Cap to stop':'Cruise cap'}</small><b class="${estimate.length>9?'wordCap':''}">${estimate}</b></button>`;
   const next=onwardSite();
   if(next&&incomplete){
     // A direct-to-destination deficit says nothing about the next charging leg.
     $('prediction').className=reachesNow(next)&&next.free!==0?'':'warn';
     $('trend').innerHTML=`<span><small>At charger</small><b>${direct(next)<0?'—':pct(direct(next))}</b></span>
       <span><small>Reserve</small><em>${reserveLabel()}</em></span>`;
   }
   $('economy').onclick=ecoClick;
   $('trend').onclick=isTrip?openTrend:car;
 }else if(!valid&&!batteryPending()){
   $('prediction').innerHTML=`<div class="row routeWait">${icon('route',23)}<span>Range and charging estimates paused until the route updates.</span></div>`;
 }
 const list=$('charging');
 const faster=s.valid&&!s.chargingNow&&!s.decision&&s.faster;
 const hasAlert=faster||s.valid&&s.decision&&!s.chargingNow;
 if(hasAlert&&!liveStop)list.insertAdjacentHTML('afterbegin',faster?fasterCard(faster):decisionCard(s.decision));
 if($('recommend'))$('recommend').onclick=showDecision;
 if(modal==='recommend')showProposal();
 if(modal==='trend')drawTrend();
 if(!liveStop){
 const rows=list.querySelectorAll('.stop');
 const card=nextChargerCard();
 if(!s.review&&s.booking&&s.crossing)list.insertAdjacentHTML('afterbegin',crossingCard(s,true));
 for(const row of [...rows].slice(hasAlert||card&&(onwardSite()||s.chargingNow)?0:1))row.remove();
 if(card)list.insertAdjacentHTML('afterbegin',card);
 if(hasAlert||!valid)list.querySelectorAll('p,.note').forEach(el=>el.remove());
 if(list.querySelector('.note.amber')){
   list.querySelector('p')?.remove();
   if(list.querySelector('.stop'))list.querySelector('.note.amber').remove();
   list.querySelector('[data-retry]')?.remove();
 }
 if(!valid&&list.querySelector('.heading'))list.querySelector('.heading').hidden=true;
 if(list.querySelector('.stop'))list.querySelector('[data-retry]')?.remove();
 }
 const hasOverview=s.maps||s.external||s.review;
 $('focus').hidden=!valid||isTrip&&!pan&&zoom===1&&(hasOverview?following():$('go').dataset.toggle==='true');
 speedDisplay(s);
 $('traffic').hidden=!valid||!(s.trafficEnabled||s.traffic||s.faster);
 $('mode').classList.toggle('meterLive',!!meter());
 const action=s.review?'Battery settings':'Open route energy';
 $('car').setAttribute('aria-label',action+', '+$('car').textContent);
 $('mode').setAttribute('aria-label',action+', '+$('mode').textContent);
 $('focus').title=mapAction();
}
if(window.ResizeObserver)new ResizeObserver(()=>{
 if(isTrip){$('map').style.setProperty('--board',($('directions').offsetHeight+22)+'px');refreshMap()}
}).observe($('directions'));
