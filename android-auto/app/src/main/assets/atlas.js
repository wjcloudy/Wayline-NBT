// The charger browser has its own north-up camera. Never move the driving camera.
const mapSites=new Map();
let atlas=null,directoryStatus='empty',lastArea=null;
const findText=t=>String(t).normalize('NFD').replace(/[\u0300-\u036f]/g,'').toLowerCase();
function directoryLabel(s){
 if(!/^(ionity|electra)$/i.test(s.brand)||!phone?.directoryTime)return '';
 const checked=Number(phone.directoryTime(s.brand));
 return '<small>Operator map · '+(checked?'checked '+new Date(checked).toLocaleString('en-GB',{day:'numeric',month:'short',hour:'2-digit',minute:'2-digit'}):'included with app')+'</small>';
}
function mapPoint(s){
 if(!s.xy)s.xy=merc([s.lon,s.lat]);
 return s.xy;
}
let pendingDirectory=false;
function mapEvent(event,data){
 if(event==='operatorsUpdated'){
   if(directoryStatus==='loading')pendingDirectory=true;
   else{
     directoryStatus='empty';
     if(atlas&&atlas.filter!=='route')loadDirectory();
   }
   return true;
 }
 if(event==='mapSites'){
   for(const [id,name,brand,power,count,logo,service,teslaSite,access] of JSON.parse(data)){
     const [lon,lat]=id.split(',').map(Number);
     mapSites.set(id,{id,name,brand,power,count,logo,service,teslaSite,access,lat,lon,xy:merc([lon,lat])});
   }
   return true;
 }
 if(event==='mapReady'||event==='mapFailed'){
   directoryStatus=event==='mapReady'?'ready':'failed';
   if(pendingDirectory){
     pendingDirectory=false;directoryStatus='empty';loadDirectory();return true;
   }
   if(atlas){
     if(atlas.site&&!atlas.route.has(atlas.site))showMapSite(atlas.site,false);
     if(atlas.target)showMapSite(atlas.target);
     if(atlas.filter==='saved'&&!atlas.site)fitSites();
     if(atlas.query)mapMatches();
     queueAtlas();
   }
   return true;
 }
 if(event==='mapPlaces'||event==='mapSearchError'){
   if(atlas?.searching){
     atlas.searching=false;atlas.error=event==='mapSearchError';
     atlas.places=atlas.error?[]:JSON.parse(data);mapMatches();
   }
   return true;
 }
 return false;
}
function loadDirectory(){
 if(directoryStatus==='loading'||directoryStatus==='ready')return;
 mapSites.clear();directoryStatus='loading';phone.mapDirectory();
}
function currentSites(){
 if(atlas.filter==='route')return [...atlas.route.values()];
 if(atlas.filter==='saved')return Object.keys(prefs.starred||{}).map(siteById).filter(Boolean);
 return mapSites.values();
}
function siteById(id){return atlas.route.get(id)||mapSites.get(id)}
function mapStopLabel(id){
 const stop=atlas.route.get(id);
 if(!stop?.number)return atlas.route.has(id)?'Alternative charger':'';
 const prefix=state.plan.active?'Planned':state.firstId===id?'Chosen':'Suggested';
 return prefix+' stop '+stop.number;
}
function routeMapKey(a,stops){
 const key=$('atlasKey'),onRoute=a.filter==='route';
 key.hidden=!onRoute;
 stopStrip($('overviewStops'),onRoute?state.plan?.rows||[]:[]);
 if(!onRoute)return;
 const label=!stops.length?(a.overview&&state.plan?.possible?'Direct route':'No stops in plan'):stops.length+(state.plan.active?' planned':' suggested')+(stops.length===1?' stop':' stops');
 $('atlasStopCount').textContent=label;
 key.querySelector('b').hidden=!stops.length;
 const toggle=$('atlasOther');
 toggle.hidden=!stops.length;
 toggle.setAttribute('aria-checked',String(!!a.others));
}
// Reserve separate touch targets for consecutive stops even when zoomed out.
// Only the badge moves. A line connects a displaced badge to its exact site.
function stopPosition(x,y,groups,w,h,clearPosition,half=23){
 const free=(u,v)=>u>=half&&u<=w-half&&v>=23&&v<=h-35&&clearPosition(u,v,half)&&
   !groups.some(g=>Math.abs(g.x-u)<half+(g.half||23)&&Math.abs(g.y-v)<46);
 const left=Math.round(Math.max(half,Math.min(w-half,x))),top=Math.round(Math.max(23,Math.min(h-35,y)));
 if(free(left,top))return [left,top];
 for(let d=12;d<=144;d+=12){
   for(const [u,v] of [[left-d,top],[left+d,top],[left,top-d],[left,top+d],[left-d,top-d],[left+d,top+d],[left-d,top+d],[left+d,top-d]]){
     if(free(u,v))return [u,v];
   }
 }
 return [left,top];
}
function mapBack(){
 if(!atlas)return;
 if($('overviewTraffic')?.open){$('overviewTraffic').open=false;return}
 if(!$('atlasMatches').hidden){clearMapSearch();return}
 if(atlas.site||atlas.group){clearMapSite();return}
 $('chargerMap').close();
}
function remainingLine(){
 return [state.here,...(state.line||[]).filter(p=>p[2]>=state.progress)].filter(Boolean).map(merc);
}
function updateOverviewTraffic(s){
 const t=s.traffic,hasReports=!!t?.items.length,details=$('overviewTraffic');
 details.classList.toggle('incident',hasReports||!!t?.delay);
 const label=t?.delay?'+'+t.delay+' min':hasReports?t.items.length+' reported':t?'No reports':
   !s.trafficEnabled?'Off':s.review?'At start':s.trafficStatus==='Checking traffic…'?'Checking…':'Unavailable';
 $('overviewDelay').textContent=label;
 let html=s.trafficStatus?'<b>'+escapeText(s.trafficStatus)+'</b>':'';
 if(t){
   html+=`<div>TomTom · Updated ${Math.floor(t.age/60)} min ago · Checks up to ${dist(Math.min(45,s.miles))} ahead</div>`;
   if(t.delay)html+=`<strong>+${t.delay} min included in journey time</strong>`;
   else if(!hasReports)html+='<strong>No matching incidents reported</strong>';
   for(const [i,item] of t.items.entries()){
     const delay=incidentDelay(item)+(item.matched?'':' · excluded from ETA');
     html+=`<button type="button" class="overviewReport" data-report="${i}"><span><b>${escapeText(item.text)}</b><br>${escapeText(incidentDistance(item))} · ${escapeText(delay)}</span>${icon('next',16)}</button>`;
   }
 }else{
   html+='<div>'+(!s.trafficEnabled?'Add a TomTom key in Traffic &amp; data.':s.review?'Automatic traffic checks start with navigation.':'No current traffic report.')+' No incident delay included.</div>';
 }
 panelHTML($('overviewReports'),html);
}
// Keep the route visible. Numbered map pins correspond to these stable touch targets.
function stopStrip(el,rows){
 el.hidden=!rows.length;
 if(!rows.length)return;
 const html=rows.map((s,i)=>{
   const time=Number.isFinite(s.minutes)?Math.round(s.minutes)+' min':'—';
   const title=chargerName(s);
   return `<button type="button" data-leg-site="${escapeText(s.id)}" class="legSite${s.safe===false?' caution':''}" aria-label="Stop ${i+1}, ${escapeText(title)}, ${time} charging">
     <span class="legMark"><span>${i+1}</span>${networkTile(s)}</span>
     <b>${time}</b>${rows.length<4?`<small>${escapeText(s.brand||s.name)}</small>`:''}
   </button>`;
 }).join('');
 panelHTML(el,html);
}
document.addEventListener('click',e=>{
 const button=e.target.closest('[data-leg-site]');
 if(button)openOverviewStop(button.dataset.legSite);
});
function openOverviewStop(id){
 if(!atlas){
   if(!isTrip||!state.valid||!activePlan()?.rows.some(s=>s.id===id))return;
   clearTimeout(overviewTimer);
   openChargerMap('overview');
 }
 if(atlas?.route.has(id)){
   if($('overviewTraffic'))$('overviewTraffic').open=false;
   atlas.nearby=null;
   showMapSite(id);
 }
}
function updateOverview(a){
 const s=state,plan=s.plan;
 const estimated=plan?.possible&&!batteryPending()&&Number.isFinite(plan.finalPct),rows=plan?.rows||[];
 const minutes=s.minutes+(estimated?(plan.minutes||0)+(plan.detours||0):0);
 const stage=s.review?'Preview · navigation not started':s.external?'Wayline route · Google Maps guiding':'Wayline route';
 $('overviewDestination').textContent=s.name.split(',')[0];
 $('overviewStage').textContent=stage;
 $('overviewDistance').textContent=dist(s.miles);
 $('overviewTime').textContent=duration(minutes);
 $('overviewTimeLabel').textContent=estimated&&rows.length?'Incl. charging':'Drive time';
 $('overviewArrival').textContent=estimated?pct(plan.finalPct):'—';
 $('overviewCharge').textContent=rows.length&&Number.isFinite(plan.minutes)?duration(plan.minutes)+' charging':plan?.possible?'No charging stops':'Plan pending';
 updateOverviewTraffic(s);
 a.view.querySelector('small').textContent=(s.traffic||showFlow&&s.trafficEnabled?'© TomTom · ':'')+'OpenFreeMap · OpenMapTiles · © OpenStreetMap';
 $('overviewReturn').hidden=!s.external;
 $('overviewReturn').onclick=()=>{if(state.external){$('chargerMap').close();returnToMaps()}};

}
function overviewButton(){
 return '<button type="button" class="secondary overviewLink" data-overview>'+icon('fit',20)+' Route overview</button>';
}
function syncChargerMap(){
 if(!atlas)return;
 const expired=atlas.trip&&(!isTrip||state.tripId!==atlas.trip||!state.valid||state.routeVersion!==atlas.version);
 if(expired){
   $('chargerMap').close();return;
 }
 if(atlas.trip){
   atlas.route=new Map(routeSites().map(s=>[s.id,s]));
   atlas.line=remainingLine();
   if(atlas.overview)updateOverview(atlas);
   if(atlas.site)showMapSite(atlas.site,false);
   queueAtlas();
 }
}
function openMapShortcut(){
 if(mapReady&&phone?.takeMapShortcut?.())openChargerMap();
}
function openChargerMap(target){
 // A launcher shortcut can arrive before the previous dialog's close event.
 if(atlas&&!$('chargerMap')?.open){
   $('chargerMap')?.addEventListener('close',()=>openChargerMap(target),{once:true});return;
 }
 const overview=target==='overview';
 if(atlas||overview&&(!isTrip||!state.valid))return;
 const d=document.createElement('dialog');
 d.id='chargerMap';d.setAttribute('aria-label','Charger map');
 const route=isTrip&&state.valid,filter=route&&(target==='route'||overview)?'route':'all';
 d.innerHTML=`<div class="atlasHead"><div class="row"><h2>Charger map</h2><button type="button" class="round" aria-label="Close charger map">${icon('close',20)}</button></div>
 <form id="atlasSearch"><input type="search" aria-label="Find chargers or places" placeholder="Town, postcode or charger" maxlength="100" enterkeyhint="search">
 <button type="submit" aria-label="Search map">${icon('search',21)}</button></form>
 <div id="atlasMatches" hidden></div>
 <div class="siteTabs"><button data-layer="all">All sites</button>${route?'<button data-layer="route">On route</button>':''}<button data-layer="saved">${favGlyph(16)} Favourites</button></div></div>
 <div id="atlasView"><canvas aria-hidden="true"></canvas><div id="atlasPins"></div>
 <div class="atlasTools"><button aria-label="Zoom in">${icon('plus',20)}</button><button aria-label="Zoom out"><span></span></button><button aria-label="Fit map">${icon('fit',20)}</button></div>
 <small>OpenFreeMap · OpenMapTiles · © OpenStreetMap</small></div>
 <div id="overviewStops" class="stopStrip" role="group" aria-label="Charging stops in route order" hidden></div>
 <div id="atlasInfo"></div>
 <div id="atlasKey" hidden><span><b aria-hidden="true">${icon('bolt',15)}</b><strong id="atlasStopCount"></strong></span>
 <button type="button" id="atlasOther" role="switch" aria-checked="false">Other sites<i></i></button></div>
 <div id="atlasFoot"></div>`;
 document.body.append(d);
 const view=$('atlasView'),input=$('atlasSearch').querySelector('input');
 atlas={view,input,filter,overview,route:new Map(route?routeSites().map(s=>[s.id,s]):[]),trip:route?state.tripId:null,version:state.routeVersion,
    center:merc([0,50]),zoom:6,places:[],target:target&&filter!=='route'?target:null,
    others:true,line:route?remainingLine():[]};
 if(route){
   view.insertAdjacentHTML('beforeend','<span id="atlasHere" role="img" aria-label="Your position" hidden></span>');
   view.querySelector('.atlasTools').insertAdjacentHTML('beforeend',`<button type="button" id="atlasLocate" aria-label="Show my position">${icon('nav',20)}</button>`);
   $('atlasLocate').onclick=()=>{
     if(!state.here)return;
     clearMapSearch();clearMapSite();atlas.center=merc(state.here);atlas.zoom=12;queueAtlas();
   };
 }
 if(overview){
   d.classList.add('routeOverview');
   d.setAttribute('aria-label','Route overview');
   d.querySelector('h2').textContent='Route overview';
   d.querySelector('.round').setAttribute('aria-label','Close route overview');
   d.querySelector('.atlasHead').insertAdjacentHTML('beforeend',`<div id="overviewStage"></div><div id="overviewDestination" class="trim"></div>
     <div class="overviewStats"><span>Remaining<b id="overviewDistance"></b></span><span><span id="overviewTimeLabel"></span><b id="overviewTime"></b></span><span>Arrival<b id="overviewArrival"></b></span></div>
     <div class="overviewBreakdown"><span>${icon('bolt',16)}<b id="overviewCharge"></b></span>
     <details id="overviewTraffic"><summary>Traffic <b id="overviewDelay"></b>${icon('next',15)}</summary><div id="overviewReports"></div></details></div>`);
   view.addEventListener('pointerdown',()=>{$('overviewTraffic').open=false});
   $('overviewReports').onclick=e=>{
     const b=e.target.closest('[data-report]'),item=b&&state.traffic?.items[b.dataset.report];
     if(!item||!state.line?.length)return;
     const start=Math.max(item.start,state.progress);
     clearMapSite();
     $('overviewTraffic').open=false;
     atlas.center=merc(routePoint(state.line,start));
     atlas.zoom=12;
     queueAtlas();
   };
   $('atlasKey').insertAdjacentHTML('beforeend','<button type="button" id="overviewReturn">Return to Maps</button>');
   updateOverview(atlas);
   routeMapKey(atlas,[...atlas.route.values()].filter(s=>s.number));
 }
 d.onclose=()=>{
   if(atlas.filter==='all')lastArea={center:atlas.center,zoom:atlas.zoom};
   atlas.observer?.disconnect();cancelAnimationFrame(atlas.frame);
   if(atlas.searching)phone.mapSearch('');
   atlas=null;d.remove();
 };
 d.oncancel=e=>{e.preventDefault();mapBack()};
 d.querySelector('.round').onclick=()=>d.close();
 d.showModal();d.querySelector('.round').focus();
 d.querySelectorAll('[data-layer]').forEach(b=>b.onclick=()=>{
   clearMapSearch();clearMapSite();atlas.filter=b.dataset.layer;
   if(atlas.filter!=='route')loadDirectory();
   stopStrip($('overviewStops'),atlas.filter==='route'?state.plan?.rows||[]:[]);
   if(atlas.filter!=='all')fitSites();
   queueAtlas();
 });
 $('atlasOther').onclick=()=>{
   atlas.others=!atlas.others;clearMapSearch();clearMapSite();
 };
 const [plus,minus,fit]=d.querySelectorAll('.atlasTools button');
 plus.onclick=()=>atlasZoom(1);minus.onclick=()=>atlasZoom(-1);fit.onclick=fitSites;
 input.oninput=()=>{
   if(atlas.searching)phone.mapSearch('');
   atlas.query=input.value.trim();atlas.searching=atlas.error=false;atlas.places=[];
   if(atlas.query){loadDirectory();mapMatches()}else clearMapSearch();
 };
 $('atlasSearch').onsubmit=e=>{
   e.preventDefault();if(!atlas.query)return;
   input.blur();atlas.searching=true;atlas.error=false;atlas.places=[];mapMatches();phone.mapSearch(atlas.query);
 };
 if(filter==='all')loadDirectory();
 if(atlas.target&&siteById(atlas.target))showMapSite(atlas.target);
 else if(filter==='route'){
   stopStrip($('overviewStops'),state.plan?.rows||[]);fitSites();
 }
 else if(route&&state.here){atlas.center=merc(state.here);atlas.zoom=10}
 else if(chosen){atlas.center=mapPoint(chosen);atlas.zoom=11}
 else if(lastArea)Object.assign(atlas,lastArea);
 else fitSites();
 atlasGestures(view);
 atlas.observer=new ResizeObserver(()=>{
   if(atlas?.view!==view)return;
   const resized=atlas.width!==view.clientWidth;
   atlas.width=view.clientWidth;
   if(overview&&resized&&!atlas.site&&!atlas.group)fitSites();else queueAtlas();
 });atlas.observer.observe(view);
 queueAtlas();
}
document.addEventListener('click',e=>{
 if(e.target.closest('[data-overview]')){openChargerMap('overview');return}
 const b=e.target.closest('[data-atlas]');if(b)openChargerMap(b.dataset.atlas);
});
function clearMapSearch(){
 if(atlas.searching)phone.mapSearch('');
 atlas.query=atlas.input.value='';atlas.input.blur();atlas.searching=false;atlas.places=[];
 $('atlasMatches').hidden=true;
}
function mapMatches(){
 const box=$('atlasMatches'),q=findText(atlas.query),local=[];
 if(q.length>=2)for(const s of currentSites()){
   if(matchesCharger(s,q))local.push(s);
   if(local.length===8)break;
 }
 box.hidden=false;
 const status=atlas.searching?'Looking up places…':atlas.error?'Place search unavailable':atlas.places.length?'Places':local.length?'Press search to find a town or postcode':'Press search for places or try a charger name';
 box.innerHTML=`<div class="row"><small>${status}</small><button class="link" type="button">Clear</button></div>`+
   atlas.places.map((p,i)=>`<button data-area="${i}">${icon('pin',18)}${escapeText(p.name||p.lat+', '+p.lon)}</button>`).join('')+
   local.map(s=>mapRow(s)).join('');
 box.querySelector('.link').onclick=clearMapSearch;
 box.querySelectorAll('[data-area]').forEach(b=>b.onclick=()=>{
   atlas.center=mapPoint(atlas.places[+b.dataset.area]);atlas.zoom=11;clearMapSearch();clearMapSite();
 });
}
function mapRow(s){
 const label=mapStopLabel(s.id);
 return `<button data-locate="${escapeText(s.id)}">${networkTile(s)}<span class="grow">${label?`<small class="siteRole">${label}</small>`:''}<b>${escapeText(s.brand||'CCS')}</b><small>${escapeText(s.name)}</small></span>${starred(s.id)?favGlyph(18):icon('next',16)}</button>`;
}
function clearMapSite(){
 atlas.site=atlas.target=atlas.group=atlas.nearby=null;$('atlasInfo').innerHTML='';queueAtlas();
}
function showMapSite(id,centre=true){
 const s=siteById(id);
 if(!s){
   if(directoryStatus==='ready'){
     clearMapSite();$('atlasInfo').textContent='This saved location is missing from the current directory.';
   }
   return;
 }
 atlas.site=id;atlas.target=null;atlas.group=null;
 const info=$('atlasInfo'),route=atlas.route.has(id);
 if(centre)info.scrollTop=0;
 if(atlas.filter==='route'&&!s.number)atlas.others=true;
 const charging=(s.number&&Number.isFinite(s.arrival)&&Number.isFinite(s.target)?` · ${visitLevel(s)}`:'')+
   (s.number&&Number.isFinite(s.minutes)&&s.minutes>0&&!noTopUp(s)?` · ${s.minutes} min charging`:'');
 const html=`<button type="button" class="closeSite" aria-label="Close charger details">${icon('close',18)}</button>${route?`<div class="siteRole">${mapStopLabel(id)}${charging}</div>`:''}<div class="row">${networkTile(s)}<div class="grow"><b>${escapeText(s.brand||'CCS charger')}</b><small>${escapeText(s.name)}</small></div>${starControl(s,true,true)}</div>
 <div class="pinStats">${route?dist(s.distance)+' · ':''}${s.count?s.count+' CCS':'Count unknown'} · ${escapeText(s.power||'Power unknown')}${route&&!s.report?' · '+availability(s):''}</div>${route?portReport(s):''}
 ${atlas.nearby?.length?`<details class="mapNearby"><summary>${atlas.nearby.length} other ${atlas.nearby.length===1?'site':'sites'} nearby</summary>${atlas.nearby.map(mapRow).join('')}</details>`:''}
 ${route?nextSiteAction(s):atlas.trip?'<small>Outside the route list · Browse only</small>':''}
 ${s.service?`<small>${escapeText(s.service)}${route||s.access==='confirmedBoth'?' · '+accessLabel(s):''}</small>`:''}
 ${directoryLabel(s)}${chargerInfo(s)}
 ${s.teslaSite?'<small>Confirm access for other EVs in the Tesla app.</small>':''}
 ${s.access==='checkAccess'?'<small>Public access unconfirmed · Excluded from route planning</small>':''}
 <div class="row"><span class="mapSaved">${starred(id)?'Saved to favourites':'Tap the star to save'}</span>${route&&$('corridor')?.open?`<button class="link" id="atlasPlan">${dist(s.distance)} · Stop options ${icon('next',16)}</button>`:''}</div>
`;
 if(info._html!==html||!info.firstChild){
   const expanded=info.querySelector('.mapNearby')?.open;
   info.innerHTML=info._html=html;
   info.querySelector('.closeSite').onclick=clearMapSite;
   if(expanded&&info.querySelector('.mapNearby'))info.querySelector('.mapNearby').open=true;
   if($('atlasPlan'))$('atlasPlan').onclick=()=>{
     $('chargerMap').close();
     const dialog=$('corridor');dialog.site=id;dialog.previousTop=dialog.scrollTop;
     $('siteFilters').hidden=$('siteResults').hidden=true;$('stopChoice').hidden=false;dialog.scrollTop=0;
     drawChoice(dialog);
   };
 }
 if(centre){atlas.center=mapPoint(s);atlas.zoom=Math.max(12,atlas.zoom)}
 queueAtlas();
}
function mapStarChanged(id){
 if(atlas.filter==='saved'&&!starred(id))clearMapSite();
 else if(atlas.site===id)showMapSite(id,false);
 queueAtlas();
}
function fitSites(){
 clearMapSite();
 const sites=atlas.filter==='all'?[]:[...currentSites()].filter(s=>
   (!atlas.overview||s.number)&&Number.isFinite(s.lon)&&Number.isFinite(s.lat)).map(mapPoint);
 let pts=atlas.filter==='route'?atlas.line.concat(sites):sites;
 if(!pts.length)pts=[merc([-6.5,57]),merc([8,43])];
 const x=pts.map(p=>p[0]),y=pts.map(p=>p[1]),l=Math.min(...x),t=Math.min(...y),r=Math.max(...x),b=Math.max(...y);
 atlas.center=[(l+r)/2,(t+b)/2];
 atlas.zoom=Math.max(4,Math.min(14,Math.log2(Math.max(1,Math.min((atlas.view.clientWidth-74)/(r-l||1e-6),(atlas.view.clientHeight-70)/(b-t||1e-6)))/256)));
 queueAtlas();
}
function atlasZoom(delta,x=0,y=0){
 const old=atlas.zoom;
 atlas.zoom=Math.max(4,Math.min(17,old+delta));
 const k=(2**-old-2**-atlas.zoom)/256;
 atlas.center=[atlas.center[0]+x*k,atlas.center[1]+y*k];queueAtlas();
}
function atlasGestures(view){
 const touches=new Map();
 let moved=false;
 const distance=()=>{const [a,b]=[...touches.values()];return Math.hypot(a[0]-b[0],a[1]-b[1])};
 view.onpointerdown=e=>{
   if(e.target.closest('.atlasTools'))return;
   if(!touches.size)moved=false;
   touches.set(e.pointerId,[e.clientX,e.clientY]);
   if(touches.size>1)moved=true;
   (e.target.closest('button')||view).setPointerCapture(e.pointerId);
 };
 view.onpointermove=e=>{
   const old=touches.get(e.pointerId);if(!old)return;
   const dx=e.clientX-old[0],dy=e.clientY-old[1];
   if(!moved&&Math.hypot(dx,dy)<6)return;
   moved=true;view.setPointerCapture(e.pointerId);
   const d=touches.size===2?distance():0;
   touches.set(e.pointerId,[e.clientX,e.clientY]);
   const scale=256*2**atlas.zoom*touches.size;
   atlas.center=[atlas.center[0]-dx/scale,atlas.center[1]-dy/scale];
   if(d>5&&distance()>5){
     const [a,b]=[...touches.values()],r=view.getBoundingClientRect();
     atlasZoom(Math.log2(distance()/d),(a[0]+b[0])/2-r.left-r.width/2,(a[1]+b[1])/2-r.top-r.height/2);
   }
   queueAtlas();
 };
 for(const name of ['pointerup','pointercancel'])view.addEventListener(name,e=>touches.delete(e.pointerId));
 view.addEventListener('click',e=>{
   if(moved&&e.detail&&!e.target.closest('.atlasTools')){e.stopPropagation();return}
   if(!e.target.closest('button')){clearMapSearch();clearMapSite()}
 },true);
 view.onwheel=e=>{e.preventDefault();const r=view.getBoundingClientRect();atlasZoom(-Math.sign(e.deltaY)*.7,e.clientX-r.left-r.width/2,e.clientY-r.top-r.height/2)};
}
function queueAtlas(){
 if(atlas&&!atlas.frame)atlas.frame=requestAnimationFrame(drawAtlas);
}
function drawAtlas(){
 const a=atlas;if(!a)return;
 a.frame=0;
 for(const b of $('chargerMap').querySelectorAll('[data-layer]'))b.setAttribute('aria-pressed',String(b.dataset.layer===a.filter));
 const canvas=a.view.querySelector('canvas'),c=canvas.getContext('2d'),w=a.view.clientWidth,h=a.view.clientHeight,dpr=Math.min(2,devicePixelRatio);
 if(!w||!h)return;
 a.view.classList.toggle('shortMap',h<206);
 if(canvas.width!==Math.round(w*dpr)||canvas.height!==Math.round(h*dpr)){
   canvas.width=Math.round(w*dpr);canvas.height=Math.round(h*dpr);
 }
 c.setTransform(dpr,0,0,dpr,0,0);
 c.fillStyle=night?'#132436':'#eaf1eb';c.fillRect(0,0,w,h);
 const scale=256*2**a.zoom,z=Math.min(14,Math.floor(a.zoom)),ts=scale/2**z;
 a.center=[Math.max(.465,Math.min(.54,a.center[0])),Math.max(.28,Math.min(.378,a.center[1]))];
 const dx=w/2-a.center[0]*scale,dy=h/2-a.center[1]*scale;
 const px=([x,y])=>[dx+x*scale,dy+y*scale];
 const blocks=[],flowCoords=[];
 for(let x=Math.floor(-dx/ts);x<=(w-dx)/ts;x++)for(let y=Math.floor(-dy/ts);y<=(h-dy)/ts;y++){
   const key=z+'/'+x+'/'+y,data=getTile(key,true);
   if(a.overview&&showFlow&&state.trafficEnabled)flowCoords.push([key,x*ts+dx,y*ts+dy]);
   if(data)blocks.push([data,x*ts+dx,y*ts+dy]);
 }
 paintBase(c,blocks,ts,false);
 if(flowCoords.length){c.save();c.globalAlpha=.7;drawFlow(c,flowCoords,ts);c.restore()}
 const groups=[];let count=0;
 const position=a.trip&&state.here?px(merc(state.here)):null;
 const end=a.line.length?px(a.line.at(-1)):null;
 const clearPosition=(x,y,half=23)=>
   (h<206?x+half<=w-186||y>=71:x+half<=w-55||y>=211)&&
   (!position||Math.abs(x-position[0])>=half+17||Math.abs(y-position[1]-9)>=50)&&
   (!end||Math.abs(x-end[0]-7)>=half+9||Math.abs(y-end[1]+9)>=34);
 const stops=[...a.route.values()].filter(s=>s.number&&(a.filter!=='saved'||starred(s.id))).sort((s,t)=>s.number-t.number);
 routeMapKey(a,stops);
 for(const s of stops){
   if(!Number.isFinite(s.lon)||!Number.isFinite(s.lat))continue;
   const [mx,my]=px(mapPoint(s));
   if(mx<0||mx>w||my<0||my>h-12)continue;
   const [x,y]=stopPosition(mx,my,groups,w,h,clearPosition);
   groups.push({x,y,mx,my,half:23,number:s.number,sites:[s],saved:starred(s.id),selected:a.site===s.id});
   count++;
 }
 if(a.filter!=='route'||a.others||!stops.length)for(const s of currentSites()){
   if(a.route.get(s.id)?.number)continue;
   const [x,y]=px(mapPoint(s));
   if(x<0||x>w||y<0||y>h-12)continue;
   count++;
   const g=groups.find(t=>Math.abs(t.mx-x)<30&&Math.abs(t.my-y)<30)||
     groups.find(t=>Math.abs(t.x-x)<(t.half||23)+23&&Math.abs(t.y-y)<46);
   if(g){g.sites.push(s);if(!g.number){g.saved||=starred(s.id);g.selected||=a.site===s.id}}
   else{
     const [u,v]=clearPosition(x,y)?[x,y]:stopPosition(x,y,groups,w,h,clearPosition);
     groups.push({x:u,y:v,mx:x,my:y,sites:[s],saved:starred(s.id),selected:a.site===s.id});
   }
 }
 a.groups=groups;
 const occupied=[];
 if(a.line.length){
   occupied.push([...px(a.line[0]),7]);
   const [x,y]=px(a.line.at(-1));occupied.push([x+7,y-9,9]);
 }
 c.textAlign='center';c.textBaseline='middle';
 for(let k=8;k>=7;k--)for(const [data,x,y] of blocks)for(const [name,type,u,v] of data[k]){
   if(type==='village'&&z<11)continue;
   const X=x+u*ts/4096,anchor=y+v*ts/4096;
   c.font=(k===8?'bold 14px':'12px')+' Arial';
   const r=c.measureText(name).width/2;
   if(X<r||anchor<12||X>w-r||anchor>h-24)continue;
   // Adjacent tiles can include the same place. Compare original anchors before offsetting.
   if(occupied.some(([l,,,label,top])=>name===label&&Math.abs(l-X)<8&&Math.abs(top-anchor)<8))continue;
   // Keep each charger at its coordinates. Nudge nearby town names clear of the dots.
   const fits=Y=>Y>=12&&Y<=h-24&&!occupied.some(([l,t,b])=>Math.abs(Y-t)<22&&Math.abs(X-l)<r+b+6);
   const clear=Y=>!groups.some(g=>Math.abs(X-g.x)<r+(g.number?g.half:g.saved||g.sites.length>=100?20:14)&&
     Math.abs(Y-g.y)<(g.saved?29:g.number||g.selected?25:21));
   const Y=[anchor,anchor-12,anchor+12,anchor-23,anchor+23,anchor-29,anchor+29].find(y=>fits(y)&&clear(y))??anchor;
   if(!fits(Y)||a.overview&&!clear(Y))continue;
   occupied.push([X,Y,r,name,anchor]);c.strokeStyle=night?'#10263a':'#f5f8fa';c.lineWidth=3;c.strokeText(name,X,Y);
   c.fillStyle=night?'#e0eaf5':'#354964';c.fillText(name,X,Y);
 }
 if(a.line.length){
   c.beginPath();c.lineJoin='round';
   for(const p of a.line)c.lineTo(...px(p));
   c.strokeStyle='white';c.lineWidth=6;c.stroke();c.strokeStyle='#225af6';c.lineWidth=3;c.stroke();
   if(a.overview)overviewIncidents(c,state.line,state.progress,p=>px(merc(p)));
   c.beginPath();c.arc(...px(a.line[0]),6,0,Math.PI*2);c.fillStyle='#102e52';c.fill();c.lineWidth=2;c.strokeStyle='white';c.stroke();
   const [endX,endY]=px(a.line.at(-1));
   c.save();c.translate(endX,endY);c.lineWidth=3;c.strokeStyle='white';c.fillStyle='#102e52';
   const flag=new Path2D('M0 0V-18H14L10 -13L14 -8H0Z');
   c.stroke(flag);c.fill(flag);c.restore();
 }
 for(const g of groups){
   if(Math.hypot(g.x-g.mx,g.y-g.my)<12)continue;
   c.beginPath();c.moveTo(g.x,g.y);c.lineTo(g.mx,g.my);
   c.save();c.setLineDash([3,3]);c.lineWidth=2;c.lineCap='butt';c.strokeStyle=night?'#d2e5ff':'#304d78';c.stroke();c.restore();
   c.strokeStyle='white';c.lineWidth=1.5;
   c.beginPath();c.arc(g.mx,g.my,4,0,Math.PI*2);c.fillStyle='#2157e2';c.fill();c.strokeStyle='white';c.stroke();
 }
 const here=$('atlasHere');
 if(here){
   const [x,y]=state.here?px(merc(state.here)):[-1,-1];
   here.hidden=x<0||y<0||x>w||y>h;
   here.style.left=x+'px';here.style.top=y+'px';
 }
 const pins=$('atlasPins');
 const html=groups.map(({x,y,sites,saved,selected,number},i)=>{
   const s=sites[0],cluster=sites.length>1,logo=markURL(s);
   const location='left:'+Math.round(x)+'px;top:'+Math.round(y)+'px';
   if(number){
     const timed=Number.isFinite(s.minutes);
     const label=mapStopLabel(s.id)+' · '+s.brand+' · '+s.name+(timed?' · '+s.minutes+' min charging':'')+(cluster?' · '+(sites.length-1)+' nearby':'');
     return `<button type="button" style="${location}" class="atlasPin routeNumber ${selected?'selected':''}" data-stop-number="${number}" aria-label="${escapeText(label)}" data-pin="${i}"><span>${number}</span>${saved?favGlyph(14):''}${cluster?`<i>+${sites.length-1}</i>`:''}</button>`;
   }
   const text=cluster?sites.length+' chargers':s.brand+' · '+s.name;
   const content=cluster?(a.trip?'+':'')+sites.length:logo?`<img src="${logo}" alt="">`:icon('plug',18);
   return `<button type="button" style="${location}" class="atlasPin ${selected?'selected':''}" aria-label="${escapeText(text)}" data-pin="${i}"><span class="${cluster?'cluster':''}">${content}</span>${saved?favGlyph(14):''}</button>`;
 }).join('');
 if(pins._html!==html){pins.innerHTML=pins._html=html}
 const loading=a.filter!=='route'&&directoryStatus==='loading',failed=a.filter!=='route'&&directoryStatus==='failed';
 const note=failed?'Directory unavailable · Retry':loading?'Loading chargers…':!count?
   a.filter==='saved'&&!Object.keys(prefs.starred||{}).length?'No favourites yet · Tap a site under All sites':'No sites in view · Zoom out':
   `${count.toLocaleString('en-GB')} ${count===1?'site':'sites'} in view · ${blocks.length?'Tap a pin or group':'Waiting for map tiles'}`;
 $('atlasFoot').hidden=a.filter==='route';
 $('atlasFoot').textContent=note;
 $('atlasFoot').onclick=failed?loadDirectory:null;
}
document.addEventListener('click',e=>{
 const b=e.target.closest('#chargerMap [data-pin],#chargerMap [data-locate]');
 if(!atlas||!b)return;
 clearMapSearch();
 if(b.dataset.locate){clearMapSite();showMapSite(b.dataset.locate);return}
 const {sites,number}=atlas.groups[+b.dataset.pin];
 clearMapSite();
 if(number){
   atlas.nearby=sites.slice(1);showMapSite(sites[0].id);
   if(e.target.closest('i')){
     const nearby=$('atlasInfo').querySelector('.mapNearby');
     if(nearby){nearby.open=true;nearby.scrollIntoView({block:'nearest'})}
   }
   return;
 }
 if(sites.length===1){showMapSite(sites[0].id);return}
 const pts=sites.map(mapPoint);
 atlas.center=[0,1].map(k=>pts.reduce((sum,p)=>sum+p[k],0)/pts.length);
 if(sites.length>8&&atlas.zoom<17){atlasZoom(2);return}
 atlas.group=sites;
 $('atlasInfo').innerHTML=`<div class="row"><b>${sites.length} chargers</b><button class="link" id="clusterZoom">Zoom in ${icon('plus',16)}</button></div>`+sites.map(mapRow).join('');
 $('clusterZoom').onclick=()=>{clearMapSite();atlasZoom(2)};
 queueAtlas();
});
