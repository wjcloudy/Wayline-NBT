// Route-relative sites. Favourites are keyed to one location, never the operator.
function starred(id){return !!prefs.starred?.[id]}
function matchesCharger(s,q){
 const text=findText([s.name,s.brand,s.service].join(' '));
 return findText(q).split(/[\s,]+/).every(part=>{
   if(text.includes(part))return true;
   // Allow a single transposed letter pair in a long place name.
   if(part.length>=6&&part.length<=text.length&&/^[a-z]+$/.test(part)){
     for(let i=1;i<part.length;i++)if(text.includes(part.slice(0,i-1)+part[i]+part[i-1]+part.slice(i+1)))return true;
   }
   return false;
 });
}
function accessLabel(s){
 if(s.access==='confirmedBoth')return 'Both directions · ATMB';
 return s.access==='both'?'Both directions likely':s.access==='oneSide'?'Likely one side only':s.access==='detour'?'Longer detour in reverse':'Reverse access unknown';
}
function serviceLabel(s){
 return s.motorwayService?'Motorway services':s.service?'Service area':'';
}
function serviceLine(s){
 if(!s.service)return '';
 return `<span class="serviceTag">${serviceLabel(s)} · ${accessLabel(s)}</span>`;
}
const favGlyph=(size=22)=>`<span aria-hidden="true" class="favGlyph">${icon('star',size)}</span>`;
function starControl(s,compact=false,browsing=false){
 if(!s.id||(!isTrip&&!browsing))return '';
 const on=starred(s.id),text=on?'Remove favourite':'Add favourite';
 return `<button type="button" class="siteStar" data-star="${escapeText(s.id)}" aria-pressed="${on}" aria-label="${text} · ${escapeText(s.name)}">${favGlyph()}${compact?'':text}</button>`;
}
function savedChargers(){
 const rows=Object.entries(prefs.starred||{});
 $('savedPrefs').innerHTML=`<button type="button" class="openCorridor" data-atlas>${icon('atlas',21)} Browse charger map ${icon('next',18)}</button>`+
 (rows.length?'<p>Tap a site to see it on the map. Tap the gold star to remove it.</p>'+rows.map(([id,s])=>`<div class="savedSite"><button type="button" class="savedLocation" data-atlas="${escapeText(id)}">${networkTile(s)}<span class="grow"><b>${escapeText(s.brand||'CCS')}</b><small>${escapeText(s.name)}</small></span></button>${starControl({...s,id},true,true)}</div>`).join(''):'<p>Tap the star beside a site on the map or in Route chargers. A favourite has the same priority as a preferred network.</p>');
}
// Distances are perpendicular to the route. The road detour is a separate measurement.
let searchTrip,searchBand=4;
function radiusBand(){
 if(searchTrip!==state.tripId){searchTrip=state.tripId;searchBand=state.expandedSearch?5:4}
 return searchBand;
}
function searchDistances(){return state.metric?[.5,1,2,3,4,8]:[.25,.65,1,1.5,2.5,5]}
function withinSearch(s){
 return s.atStart||!Number.isFinite(s.offset)||s.offset*multiplier()<=searchDistances()[radiusBand()];
}
function distancePicker(){
 const band=radiusBand();
 return `<label class="offRouteLimit"><span>Max off route</span>
 <select aria-label="Maximum straight-line distance from route" data-radius>${searchDistances().map((d,i)=>`<option value="${i}"${band===i?' selected':''}>${d} ${unit()}</option>`).join('')}</select></label>`;
}
function distanceStatus(){
 const outer=radiusBand()===5;
 if(outer&&state.outerFailed)return '<button type="button" class="link" data-retry-radius>Wider search failed · Retry</button>';
 return state.searching||state.wideBusy&&radiusBand()>1||outer&&state.outerBusy?'Checking road access…':'';
}
function setSearchBand(index){
 const changed=(radiusBand()===5)!==(index===5);
 searchBand=index;
 if(changed)phone?.searchFarther?.(state.tripId,state.routeVersion,index===5);
 const dialog=$('corridor');
 if(dialog?.open){refreshCorridor();dialog.scrollTop=0}
 if(choosingFirst)drawReview();
}
document.addEventListener('change',e=>{
 if(e.target.matches('[data-radius]'))setSearchBand(Number(e.target.value));
});
document.addEventListener('click',e=>{
 if(e.target.closest('[data-retry-radius]'))phone?.searchFarther?.(state.tripId,state.routeVersion,true);
});
function routeSites(){
 const byId=new Map();
 for(const s of [...(state.firstDetours||[]),...(state.stops||[])])if(s.id&&!s.atStart)byId.set(s.id,s);
 for(const [i,s] of (state.plan?.rows||[]).entries()){
   if(s.id)byId.set(s.id,{...byId.get(s.id),...s,number:i+1});
 }
 return [...byId.values()].sort((a,b)=>a.distance-b.distance);
}
function browseLink(){
 return isTrip&&state.valid?`<button type="button" class="openCorridor" data-corridor>${icon('plug',21)} Browse route chargers ${icon('next',18)}</button>`:'';
}
// Keep occupancy out of the range test. A full site is still useful to inspect.
function nextInRange(site){
 if(site.atStart||state.chargingNow&&site.number===1)return false;
 return reachesNow(site)||chargeMode(state)&&(site.requiredPct<=100||site.slowerMph>0);
}
function nextEligible(site){
 return site.free!==0&&nextInRange(site);
}
function slowerSpeed(s){
 return Math.round(s.slowerMph*multiplier())+(state.metric?' km/h':' mph');
}
function choiceEstimate(s){
 return s.slowerMph&&s.requiredPct>100?'Need '+s.slowerPct+'% at '+slowerSpeed(s):legEstimate(s);
}
// Compare direct legs with the same departure charge. requiredPct already
// includes the reserve and the lowest point on the way to each charger.
function departureCharge(){
 if(!chargeMode(state)||state.review)return state.soc;
 const target=state.chargeStats?.target||(state.chargingNow&&activePlan()?.rows[0]?.target)||state.preferredTarget||80;
 return Math.max(state.soc,Math.min(100,target));
}
function routeProgress(s){return s.along??s.distance}
function rankLegSites(sites,departure=departureCharge()){
 const budget=Math.max(0,departure-state.reserve);
 const rows=sites.map(site=>{
   const need=site.requiredPct??(state.soc-direct(site)+state.reserve);
   const remaining=departure-need;
   const along=routeProgress(site);
   // A large access loop should never make a short leg look like a long one.
   const score=along-Math.min(along*.25,site.extra||0);
   return {site,need,remaining,along,score};
 });
 const furthest=rows.reduce((best,r)=>r.remaining>=-1e-5&&r.site.free!==0&&!r.site.atStart?Math.max(best,r.along):best,0);
 for(const r of rows){
   const s=r.site;
   r.group=s.atStart?'Charging here':s.free===0?'Full now':
     r.need>100?'Lower speed needed':r.remaining< -1e-5?'Charge longer':
     r.along>=furthest*.75&&r.remaining<=budget*.25?'Near range limit':'Earlier options';
 }
 const order=['Charging here','Near range limit','Charge longer','Earlier options','Lower speed needed','Full now'];
 // If the whole available set falls short of the last quarter of the leg,
 // lead with the furthest reachable sites before asking for a longer charge.
 if(!rows.some(r=>r.group==='Near range limit')){
   for(const r of rows)if(r.group==='Earlier options'&&r.along>=furthest*.75)r.group='Furthest in reach';
   order.splice(1,0,'Furthest in reach');
 }
 rows.sort((a,b)=>order.indexOf(a.group)-order.indexOf(b.group)||
   (a.group==='Charge longer'?a.need-b.need:0)||b.score-a.score||b.along-a.along);
 return rows;
}
function rangeHeading(rows,i){
 const group=rows[i].group;
 if(group===rows[i-1]?.group||group==='Charging here')return '';
 const target=departureCharge();
 const context=(group==='Near range limit'||group==='Furthest in reach')&&target>state.soc?' · at '+Math.round(target)+'%':'';
 return `<h3 class="detourTitle">${group}${context}</h3>`;
}
function nextSiteAction(site){
 if(!site?.id||!isTrip||!state.valid||batteryPending())return '';
 if(state.routeReview)return '<small>Confirm your route to choose a charger.</small>';
 const current=activePlan()&&onwardSite();
 if(site.id===current?.id)return '<button type="button" class="siteNext" data-next-charger>Change next charger</button>';
 if(site.atStart||state.chargingNow&&site.number===1)return '';
 const later=site.number&&activePlan()?`<button type="button" class="siteNext" data-change-stop="${escapeText(site.id)}">Change stop ${site.number}</button>`:'';
 if(site.free===0)return later||'<small class="nextReason">No free connectors reported</small>';
 if(!nextEligible(site))return later||`<small class="nextReason">Can't be next · ${legEstimate(site)}</small>`;
 return later+`<button type="button" class="siteNext" data-next-charger="${escapeText(site.id)}">Choose as next charger ${icon('next',16)}</button>`;
}
function laterOption(dialog,site){
 const rows=activePlan()?.rows,i=dialog.later;
 if(!site||site.number||!rows||rows[i]?.id!==dialog.oldSite||i<=(state.chargingNow?1:0))return false;
 const mile=site.along??site.distance;
 return mile>rows[i-1].distance&&mile<(rows[i+1]?.distance??state.miles);
}
function openCorridor(fromMaps=false,choosingNext=false,oldSite=''){
 if(!isTrip||!state.valid||$('corridor')?.open)return;
 // A second overlay tap can arrive before the previous dialog's close event.
 $('corridor')?.remove();
 const dialog=document.createElement('dialog');
 dialog.choosingNext=choosingNext;
 dialog.later=oldSite?activePlan()?.rows.findIndex(s=>s.id===oldSite):-1;
 dialog.oldSite=oldSite;
 const title=oldSite?'Change stop '+(dialog.later+1):choosingNext?'Choose next charger':'Route chargers';
 dialog.id='corridor';dialog.setAttribute('aria-label',title);
 dialog.innerHTML=`<div class="routeBrowserTop"><div class="row"><h2>${title}</h2>${choosingNext?'':`<button type="button" class="routeAtlas" data-atlas="route">${icon('atlas',18)}Map</button>`}<button type="button" class="round" aria-label="Close route chargers">${icon('close',20)}</button></div>
 <div id="siteFilters"><div class="searchLimits"><input type="search" id="siteQuery" placeholder="Name or network" aria-label="Search route chargers"><div id="siteDistance"></div></div>
 <div class="siteTabs"><button data-filter="all">All sites</button>${choosingNext?'':'<button data-filter="planned">Planned</button>'}<button data-filter="services">Services</button><button data-filter="saved">Favourites</button></div></div></div>
 <div id="stopChoice" hidden></div><div id="siteResults">
 ${fromMaps?'<div class="row mapReturn"><button type="button" class="link" id="unchangedMaps">Return to Maps</button><button type="button" class="link" data-overview>Overview</button><button type="button" class="link" id="cardPlan">Charge plan</button></div>':''}
 <div id="distanceStatus" role="status"></div><div id="nextContext"></div><div id="routeSiteCount"></div><div id="routeSiteList"></div><div id="corridorOutside"></div>
 <p>Max off route measures straight-line distance. The detour includes driving back to the route. Longer detours are sampled over the next ${dist(140)}. Access is estimated from road data unless a motorway operator is named. Check signs and any restrictions.</p></div>`;
 document.body.append(dialog);
 if(fromMaps){
   $('unchangedMaps').onclick=()=>{dialog.close();returnToMaps()};
   $('cardPlan').onclick=()=>{dialog.close();showPlan()};
 }
 dialog.onclose=()=>{if(dialog.request)phone.cancelEdit(dialog.request);dialog.remove()};
 dialog.oncancel=e=>{if(dialog.site){e.preventDefault();leaveChoice(dialog)}};
 dialog.querySelector('.round').onclick=()=>dialog.close();
 dialog.dataset.filter='all';dialog.dataset.trip=state.tripId;
 for(const b of dialog.querySelectorAll('[data-filter]'))b.onclick=()=>{
   dialog.dataset.filter=b.dataset.filter;refreshCorridor();dialog.scrollTop=0;
 };
 $('siteQuery').oninput=()=>{refreshCorridor();dialog.scrollTop=0};
 dialog.showModal();refreshCorridor();
}
function refreshCorridor(){
 const dialog=$('corridor');if(!dialog?.open)return;
 if(!isTrip||!state.valid||dialog.dataset.trip!==String(state.tripId)){dialog.close();return}
 if(dialog.site){drawChoice(dialog);return}
 const filter=dialog.dataset.filter,q=$('siteQuery').value.trim().toLowerCase();
 panelHTML($('siteDistance'),distancePicker());
 panelHTML($('distanceStatus'),distanceStatus());
 const planTab=dialog.querySelector('[data-filter=planned]');
 if(planTab)planTab.textContent=state.plan?.rows.length&&!state.plan.active?'Suggested':'Planned';
 for(const b of dialog.querySelectorAll('[data-filter]'))b.setAttribute('aria-pressed',String(filter===b.dataset.filter));
 const picking=dialog.choosingNext,later=dialog.later>=0,current=later?activePlan()?.rows[dialog.later]:activePlan()&&onwardSite();
 if(later&&current?.id!==dialog.oldSite){dialog.close();return}
 // Keep the planned site's place action separate from replacement actions and list filters.
 let context='';
 if(picking){
   const label=later?'Replacing stop '+(dialog.later+1):'Planned next';
   context=current?`<div class="nextContext">
     <div class="row">${networkTile(current)}<div class="grow"><b>${label} · ${dist(current.distance)}</b>
       <div>${escapeText(chargerName(current))}</div>${portReport(current)||availabilityBadge(current)}</div></div>
     ${chargerInfo(current)}</div>`:'<div class="nextContext">No next charger set</div>';
 }else if(dialog.querySelector('#unchangedMaps')){
   context=nextChargerCard()+(current?portReport(current)+chargerInfo(current):'');
 }
 panelHTML($('nextContext'),context);
 const matches=routeSites().filter(s=>(!picking||(later?laterOption(dialog,s):s.id!==current?.id&&nextInRange(s)))&&(filter==='all'||(filter==='planned'?s.number:filter==='services'?s.service:starred(s.id)))&&
   matchesCharger(s,q));
 let sites=matches.filter(s=>(!picking&&s.number)||withinSearch(s));
 const hidden=matches.length-sites.length;
 const ranked=picking&&!later?rankLegSites(sites):null;
 if(ranked)sites=ranked.map(r=>r.site);
 if(later)sites.sort((a,b)=>Number(a.free===0)-Number(b.free===0)||
   Math.abs(routeProgress(a)-current.distance)-Math.abs(routeProgress(b)-current.distance));
 const numbered=sites.filter(s=>s.number).length;
 const busy=sites.filter(s=>s.free===0).length,unknown=sites.filter(s=>!(s.free>=0)||s.free==null).length;
 const occupancy=[(sites.length-busy-unknown)+' reporting free',unknown?unknown+' unknown':'',busy?busy+' full':''].filter(Boolean).join(' · ');
 const breakdown=numbered+' '+(state.plan?.active?'planned':'suggested')+' · '+(sites.length-numbered)+' '+(sites.length-numbered===1?'alternative':'alternatives');
 const count=picking?`${sites.length} ${sites.length===1?'site':'sites'} · ${reserveLabel()} reserve${later?' · Check each leg on selection':chargeMode(state)?' · Includes longer charges':''}${sites.length?'\n'+occupancy:''}`:numbered?filter==='planned'?countStops(numbered)+' · '+dist(state.miles)+' to destination':breakdown:`${sites.length} ${sites.length===1?'site':'sites'} ahead · ${dist(state.miles)} to ${state.name.split(',')[0]}`;
 const summary=count+(hidden?' · '+hidden+' beyond distance limit':'');
 if($('routeSiteCount').textContent!==summary)$('routeSiteCount').textContent=summary;
 const html=sites.map((s,i)=>{
   const pinned=state.pinned?.includes(s.id);
   const booked=!!(s.number&&state.plan?.active),suggested=!!s.number&&!booked;
   const next=booked&&s.id===current?.id;
   const role=booked?(next?'Next stop':state.chargingNow&&s.number===1?'Charging here':'Planned stop '+s.number):
      suggested?'Suggested '+s.number:state.plan?.rows.length?'Alternative':'Charger';
   const time=s.number&&Number.isFinite(s.minutes)?Math.round(s.minutes)+' min charging':'';
   const detail=[pinned&&s.number?'Chosen by you':'',time].filter(Boolean).join(' · ');
   const range=s.directPct==null?'':reachesNow(s)?'In reach':'Needs a charge first';
   const service=s.service&&s.service!==s.name&&s.service!=='Service area'?escapeText(s.service):'';
   const divider=ranked?rangeHeading(ranked,i):'';
   return `${divider}<div class="routeSite ${booked?'inPlan':suggested?'suggestedSite':'altSite'}"><span class="routeRail" aria-hidden="true">${s.number?`<b>${s.number}</b>`:''}</span>
   <div class="chargerCard">
    <div class="mileMarker"><b>${picking&&s.wider&&!s.number?'Longer detour':role}</b><strong>${dist(s.distance)}</strong>${starControl(s,true)}</div>
    <div class="row">${networkTile(s)}<div class="grow"><strong>${escapeText(s.brand||'CCS charger')}</strong><small>${escapeText(s.name)}</small></div></div>
    ${s.service?`<div class="servicesBadge">${serviceLabel(s)}${service?' · '+service:''}</div>`:''}
    <small>${s.count?s.count+' CCS':'Count unknown'} · ${escapeText(s.power||'Power unknown')}${s.report?'':' · '+availabilityBadge(s)}</small>
    ${portReport(s)}
    <small>${accessLabel(s)}</small>
    <small>${later?'After stop '+dialog.later:picking?choiceEstimate(s):[range,s.number?visitLevel(s):''].filter(Boolean).join(' · ')}</small>
    ${detail?`<div class="plannedDwell">${detail}</div>`:''}
    ${chargerInfo(s)}
    ${picking?'':nextSiteAction(s)}
    <button type="button" class="chooseSite" data-choose="${escapeText(s.id)}" aria-label="${picking?'Review charger':'Plan stop at'} ${escapeText(s.name)}">${s.free===0&&!booked?'View full site':picking?'Review charger':s.number&&state.plan.active?'Stop options':'Add to plan'} ${icon('next',16)}</button></div></div>`;
 }).join('')||`<p>${hidden?'Increase Max off route to see more sites.':state.outerFailed&&radiusBand()===5?'No matches in the available results.':distanceStatus()?'Checking chargers…':picking?(q||filter!=='all'?'No matching options. Try All sites or clear your search.':later?'No replacement sites between these stops.':'No other chargers in reach with your reserve. Check the charge plan or try again after charging.'):q?'No matching chargers on this route.':filter==='planned'?'No charging stops in this plan. Choose All sites to add one.':filter==='saved'?'No favourites ahead on this route.':filter==='services'?'No mapped services among these chargers.':'No verified chargers ahead.'}</p>`;
 for(const [id,content] of [['routeSiteList',html],['corridorOutside',filter==='saved'?favouriteGaps(q):'']]){
   const list=$(id);
   if(content!==list._html){list.innerHTML=content;list._html=content}
 }
}
function leaveChoice(dialog){
 if(dialog.request){phone.cancelEdit(dialog.request);dialog.request=''}
 dialog.site=null;dialog.failure='';
 $('siteFilters').hidden=$('siteResults').hidden=false;
 $('stopChoice').hidden=true;
 refreshCorridor();dialog.scrollTop=dialog.previousTop;
}
function drawChoice(dialog){
 if(dialog.request&&state.editToken===dialog.request&&!state.editing){
   dialog.request='';
   if(!state.editError){
     dialog.close();showPlan();
     if(state.review){expandedRoute=true;drawReview()}
     return;
   }
   dialog.failure=state.editError;
 }
 const s=routeSites().find(x=>x.id===dialog.site),busy=!!dialog.request;
 const active=s?.number&&state.plan?.active,chosen=state.pinned?.includes(dialog.site);
 const later=dialog.later>=0;
 const current=later?activePlan()?.rows[dialog.later]:activePlan()&&onwardSite();
 const blocked=!s?'This site is no longer ahead.':batteryPending()?'Wait for a battery reading.':
   state.loadingTerrain?'Checking elevation…':active&&s.number===1&&state.chargingNow?'You’re here now.':s.free===0?'No free connectors reported. Check again before choosing this stop.':
   dialog.choosingNext&&dialog.replace!==(current?.id||'')?'Next stop changed. Choose again.':
   later&&!laterOption(dialog,s)?'Stop changed. Choose again.':dialog.choosingNext&&!later&&!nextEligible(s)?'No longer in reach with your reserve.':'';
 const text=`<button class="link" data-list>‹ Back to chargers</button>
 ${s?`<div class="choiceSite"><b>${dist(s.distance)} ahead</b>${reviewRow(s)}${teslaAccessNote(s)}${chargerInfo(s)}</div>`:''}
 <div aria-live="polite">${busy?'<h3>Recalculating stops…</h3><p>Checking each leg against your reserve.</p>':
 `${dialog.failure||blocked?`<p class="amber">${escapeText(dialog.failure||blocked)}</p>`:''}
 ${dialog.choosingNext?blocked?'':later?`<h3>Replace stop ${dialog.later+1}?</h3>
 <p>Replace ${escapeText(chargerName(current))}. Keep earlier stops and later choices. Wayline will check every leg with your ${reserveLabel()} reserve.</p>
 <button class="primary" data-replan="later">Replace stop ${dialog.later+1}</button>`:`<h3>${choiceEstimate(s)} · ${reserveLabel()} reserve</h3>
 <p>${current?'Replace '+escapeText(chargerName(current))+' and recalculate':'Recalculate'} the rest of the route. Later stops you chose will be kept.</p>
 ${state.external||state.mapsPending||state.maps?'<p>Review the result before updating Google Maps.</p>':''}
 ${s.slowerMph&&s.requiredPct>100?'':'<button class="primary" data-replan="next">Set as next charger</button>'}
 ${s.slowerMph?`<p>${s.requiredPct>100?'Above 100% at your current speed setting. ':''}Allow at least ${s.slowerPct}% at ${slowerSpeed(s)}. This changes the motorway target for the rest of this trip if the new route passes all checks.</p>
 <button class="${s.requiredPct>100?'primary':'secondary'}" data-replan="slower" data-mph="${s.slowerMph}">Set next at ${slowerSpeed(s)}</button>`:''}`:
 s&&(!blocked||active&&s.free===0&&!(s.number===1&&state.chargingNow))?`<h3>${chosen?'You chose this stop':active?'Keep this stop?':'Add this stop?'}</h3>
 <p>${!reachesNow(s)&&!state.chargingNow?'You’ll need to charge earlier to reach this site. ':''}Wayline keeps your chosen stops and recalculates the others to protect your ${reserveLabel()} reserve.</p>
 ${state.external||state.mapsPending?'<p>Review the new plan before sending it to Google Maps.</p>':''}
 ${nextSiteAction(s)}
 ${!chosen&&!blocked?`<button class="primary" data-replan="add">${active?'Keep this stop':'Add planned stop'}</button>`:''}
 ${active&&!(s.number===1&&state.chargingNow)?'<button class="secondary" data-replan="remove">Remove stop &amp; replan</button>':''}`:''}`}</div>
 ${busy?'<button class="secondary" data-list>Cancel</button>':''}`;
 const box=$('stopChoice');
 if(box._html!==text){box.innerHTML=text;box._html=text}
}
document.addEventListener('click',e=>{
 const change=e.target.closest('[data-change-stop]');
 if(change){
   $('chargerMap')?.close();$('corridor')?.close();
   openCorridor(false,true,change.dataset.changeStop);return;
 }
 if(e.target.closest('[data-next-charger]')){
   $('chargerMap')?.close();
   $('corridor')?.close();
   openCorridor(false,true);
   const id=e.target.closest('[data-next-charger]').dataset.nextCharger;
   if(id)Array.from($('corridor')?.querySelectorAll('[data-choose]')||[]).find(b=>b.dataset.choose===id)?.click();
   return;
 }
 if(e.target.closest('[data-corridor]')){openCorridor();return}
 const control=e.target.closest('[data-choose],[data-replan],[data-list]');
 if(control){
   const dialog=$('corridor');if(!dialog?.open)return;
   if(control.hasAttribute('data-list'))return leaveChoice(dialog);
   if(control.dataset.choose){
     dialog.replace=dialog.oldSite||activePlan()&&onwardSite()?.id||'';
     dialog.site=control.dataset.choose;dialog.previousTop=dialog.scrollTop;
     $('siteFilters').hidden=$('siteResults').hidden=true;
     $('stopChoice').hidden=false;dialog.scrollTop=0;
   }else if(!dialog.request&&dialog.site){
     if(dialog.choosingNext&&state.review&&!activePlan()){
       dialog.close();choosingFirst=expandedRoute=false;
       phone.editPlan('first',dialog.site);reviewTrip();return;
     }
     dialog.request=String(Date.now());dialog.failure='';
     if(dialog.later>=0)phone.replaceCharger(state.tripId,state.routeVersion,dialog.site,dialog.replace,dialog.later,dialog.request);
     else if(control.dataset.replan==='slower')phone.nextAtSpeed(state.tripId,state.routeVersion,dialog.site,dialog.replace,dialog.request,Number(control.dataset.mph));
     else if(dialog.choosingNext)phone.nextCharger(state.tripId,state.routeVersion,dialog.site,dialog.replace,dialog.request);
     else phone.planStop(state.tripId,state.routeVersion,dialog.site,control.dataset.replan==='remove',dialog.request);
   }
   drawChoice(dialog);return;
 }
 const b=e.target.closest('[data-star]');if(!b)return;
 const id=b.dataset.star,sites={...prefs.starred};
 if(starred(id))delete sites[id];
 else{
   const s=routeSites().find(x=>x.id===id)||state.firstDetours?.find(x=>x.id===id)||mapSites.get(id);
   if(!s)return;
   sites[id]={brand:s.brand,name:s.name,logo:s.logo};
 }
 save({starred:sites});
 if($('chargerMap')?.open)mapStarChanged(id);
 if(isTrip)phone.editPlan('favourites',JSON.stringify(Object.keys(sites)));
 if($('preferences')?.open){savedChargers();preferenceIndex()}
 if(modal==='detail')updateDetail();
 if(modal==='stops')refreshSites();
 if(modal==='charge')drawCharge();
 if(modal==='review')drawReview();
 if(modal==='itinerary')drawPlan();
 refreshCorridor();
});
