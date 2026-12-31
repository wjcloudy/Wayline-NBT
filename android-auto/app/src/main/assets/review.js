// The service owns the preview so rotating the phone cannot confirm or start a trip.
let choosingFirst=false,expandedRoute=false,firstSavedOnly=false;
function reviewTrip(){
 if(!state.review)return;
 choosingFirst=expandedRoute=false;
 openSheet('review','Before you leave','<div id="reviewBody"></div>');
 tripSettingsButton();
 drawReview();
}
function previewControls(s){
 $('actions').innerHTML=`<button id="cancelRoute">Cancel</button><button id="go" class="primary">${icon('route')} Review trip</button><button id="openCarFeed" class="round" aria-label="BMW iDrive readings">${icon('car',23)}</button>`;
 $('go').onclick=reviewTrip;$('cancelRoute').onclick=()=>phone.end();
 $('routePlan').onclick=e=>{e.stopPropagation();reviewTrip()};
 $('more').onclick=reviewTrip;
}
function reviewSpecs(s){
 return `<small class="reviewSpecs">${s.report?'':availabilityBadge(s)+' · '}${escapeText(s.power||'Power unknown')} site · <b>${siteLimit(s)} kW max</b></small>${portReport(s)}${stopCost(s)}`;
}
function reviewRow(s,i,starMode=''){
 const saveSite=starMode==='inline';
 return `<div class="row reviewRow">${networkTile(s,i)}<div class="grow">${siteTitle(s,!starMode)}${siteAddress(s)}${saveSite?'':reviewSpecs(s)}</div>${saveSite?starControl(s,true):''}</div>`;
}
function speedChoices(s){
 if(!s.speeds?.length)return '';
 const viable=s.speeds.filter(v=>v.possible),best=Math.min(...viable.map(v=>Math.round(v.total)));
 return `<h3>Motorway speed</h3><div class="speedGrid ${s.speeds.length>3?'four':''}">${s.speeds.map(v=>{
   const m=Math.round(v.total),selected=v.mph===s.targetMph;
   const time=m>=60?Math.floor(m/60)+'h '+String(m%60).padStart(2,'0')+'m':m+' min';
   return `<button type="button" data-review="speed" data-mph="${v.mph}" aria-pressed="${selected}">
   <b>${v.mph} mph</b><strong>${v.possible?time:'—'}</strong>
   <span>${v.possible?countStops(v.stops):'No plan'}</span>
   <em>${!v.possible?'Check':m===best?'Fastest':'+'+(m-best)+' min'}</em></button>`;
 }).join('')}</div><p>Includes charging and detours. Follow posted limits.</p>`;
}
function roadMix(r){
 if(!Number.isFinite(r.motorwayMiles)||!Number.isFinite(r.mainMiles))return '';
 return `<span class="roadMix">${r.majorPick?'<strong>Preferred route</strong>':''}${dist(r.motorwayMiles)} motorway · ${dist(r.mainMiles)} other main roads</span>`;
}
function reviewRoads(s){
 if(s.roads?.length)return s.roads;
 // Draw the original road immediately, including when no alternative is returned.
 const p=s.plan,pending=batteryPending()||s.loadingTerrain||s.searching||!p;
 const delay=Number.isFinite(s.traffic?.delay)?s.traffic.delay:undefined;
 return [{selected:true,line:s.line||[],miles:s.miles,travel:s.minutes,terrain:s.terrain,
   pending,possible:!pending&&p.possible,arrival:p?.finalPct,stops:p?.rows||[],delay,
   charge:p?.minutes||0,total:s.minutes+(p?.minutes||0)+(p?.detours||0)+(delay||0),
   eur:p?.eur,gbp:p?.gbp}];
}
function routeOptions(s){
 const roads=reviewRoads(s),ready=!s.comparing&&!s.majorPending&&!s.loadingTerrain&&!s.searching&&!batteryPending();
 const token=escapeText(s.tripId+'|'+s.routeVersion);
 const selected=roads.findIndex(r=>r.selected);
 const crossing=s.shuttle?(s.ukBound?' · Calais → Folkestone':' · Folkestone → Calais'):s.crossingMiles?' · Ferry / rail':'';
 const status=s.majorPending?'Checking major roads…':s.comparing?(roads.length>1?'Comparing journey times…':'Finding alternatives…'):
   batteryPending()?'Waiting for battery level':s.loadingTerrain?'Checking elevation…':s.searching?'Checking charging stops…':
   roads.length>1?'Tap a route or a card to select it':'Current route';
 const timed=roads.every(r=>Number.isFinite(r.delay));
 const times=roads.filter(r=>r.possible&&!r.uncertain).map(r=>Math.round(r.total));
 const best=Math.min(...times);
 return `<div class="routeOptions">
 <div class="roadDestination"><b>${escapeText(s.name.split(',')[0])}</b><span>${s.maps?'Google Maps':'Wayline'}${crossing}</span></div>
 ${crossingCard(s)}
 <div class="routePicture"><canvas id="routeChoicesMap" aria-label="Available routes. The selected route is blue. Choose by tapping a line or a card below."></canvas>
 <small>OpenFreeMap · OpenMapTiles · © OpenStreetMap</small></div>
 <div class="roadState" role="status">${status}</div>
 ${roads.map((r,i)=>{
   const pending=r.pending||r.selected&&(s.searching||s.loadingTerrain);
   const diff=Math.round(r.total)-best,ok=!pending&&r.possible,price=ok?planCost(r):'';
   const tag=r.uncertain?'Check closure':pending?'Checking':r.failed?'Check failed':!ok?'Review charge':!ready?'':!diff?(times.length===1?'Within reserve':'Quickest'):'+'+diff+' min';
   const n=r.stops?.length||0;
   return `<button class="routePick" type="button" data-review="road" data-id="${token}|${i}" aria-pressed="${r.selected}" ${!ready||r.failed||r.pending?'disabled':''}>
   <span class="roadNo">${i+1}</span><span class="roadText"><span class="row"><strong>${duration(ok?r.total:r.travel)}${ok?'':' drive'}</strong><b>${tag}</b></span>
   <span class="roadName">${dist(r.miles)}${r.via?' via '+escapeText(r.via):''}</span>
   ${roadMix(r)}<small>${ok?(n?countStops(n)+' · '+Math.round(r.charge)+' min charging':'No charge')+' · '+pct(r.arrival)+' arrival':pending?'Checking arrival charge…':r.failed?'Chargers unavailable':'Cannot meet your reserve'}</small>
   ${timed?'<small>Traffic +'+r.delay+' min</small>':''}
   ${price?'<small>'+price+'</small>':''}${!r.pending&&!r.terrain?'<small>Elevation unavailable</small>':''}</span></button>`;
 }).join('')}
 ${s.comparisonNote?`<p>${escapeText(s.comparisonNote)} <button class="link" data-review="compare" data-id="${token}">Check routes again</button></p>`:''}
 <p>Journey times include charging when a plan is available. ${timed?'Includes TomTom delays over the next '+dist(Math.min(45,s.miles))+'.':'Live traffic excluded.'} Queues excluded.${s.maps?' Google Maps chooses its own roads between confirmed stops.':''}</p>
 ${batteryPending()?'':obdControl()}
 <div class="row reviewTools"><button class="link" data-review="edit">Edit trip</button><button class="link" data-review="cancel">Cancel trip</button></div>
 </div>
 ${batteryPending()?waitingBattery(s):`<div class="startDock departureDock">
 <button class="primary" data-review="useRoute" data-id="${token}">${!ready?'Keep current route':roads.length>1?'Use route '+(selected+1):'Use this route'} ${icon('next',18)}</button>
 <div class="routeNext">${!ready?'Skip comparison · ':''}Next · Review charging plan</div></div>`}`;
}
function waitingBattery(s){
 return `<h3>Waiting for iDrive</h3><p>${escapeText(s.ble)}. Charge stops and battery predictions need a verified reading.</p>
 <button class="secondary" data-review="retryBle">Check iDrive connection</button>
 ${s.valid?'<button class="link" data-review="directions">Start with directions only</button>':''}`;
}
let optionFrame=0;
function queueRoutes(){
 if(!optionFrame&&$('routeChoicesMap'))optionFrame=requestAnimationFrame(paintRoutes);
}
function paintRoutes(){
 optionFrame=0;
 const canvas=$('routeChoicesMap');
 if(!canvas)return;
 const roads=reviewRoads(state);
 if(roads.some(r=>!r.line?.length))return;
 const w=canvas.clientWidth,h=canvas.clientHeight,dpr=Math.min(devicePixelRatio,3);
 if(!w||!h)return;
 canvas.width=Math.round(w*dpr);canvas.height=Math.round(h*dpr);
 const c=canvas.getContext('2d');c.scale(dpr,dpr);
 c.fillStyle=night?'#15263b':'#e7eff0';c.fillRect(0,0,w,h);
 const lines=roads.map(r=>r.line.map(merc)),points=lines.flat();
 const xx=points.map(p=>p[0]),yy=points.map(p=>p[1]);
 const l=Math.min(...xx),r=Math.max(...xx),t=Math.min(...yy),b=Math.max(...yy);
 const scale=Math.min((w-58)/(r-l||1e-6),(h-57)/(b-t||1e-6),256*2**15);
 const z=Math.max(0,Math.min(14,Math.floor(Math.log2(scale/256)))),size=scale/2**z;
 const dx=w/2-scale*(l+r)/2,dy=(h-12)/2-scale*(t+b)/2;
 const pixel=([x,y])=>[x*scale+dx,y*scale+dy],blocks=[];
 for(let x=Math.floor(-dx/size);x<=(w-dx)/size;x++)for(let y=Math.floor(-dy/size);y<=(h-dy)/size;y++){
   const data=getTile(z+'/'+x+'/'+y,true);if(data)blocks.push([data,x*size+dx,y*size+dy]);
 }
 paintBase(c,blocks,size,false);
 c.textAlign='center';c.textBaseline='middle';c.lineJoin='round';c.lineCap='round';
 const paths=lines.map(line=>line.map(pixel)),labelled=[];
 const active=roads.findIndex(v=>v.selected);
 if(active<0)return;
 const dot=(p,radius,fill,stroke)=>{c.beginPath();c.arc(...p,radius,0,Math.PI*2);c.fillStyle=fill;c.fill();c.strokeStyle=stroke;c.lineWidth=2;c.stroke()};
 const colour=i=>i===active?'#225af6':night?'#819db9':'#607893';
 const order=roads.map((v,i)=>i).filter(i=>i!==active).concat(active);
 for(const i of order){
   const path=paths[i];c.beginPath();for(const p of path)c.lineTo(...p);
   c.strokeStyle=night?'#172439':'#fff';c.lineWidth=i===active?6:5;c.stroke();
   c.strokeStyle=colour(i);c.lineWidth=i===active?3.4:2.7;c.stroke();
 }
 const selected=paths[active],start=selected[0],end=selected.at(-1);
 for(const p of [start,end])labelled.push([...p,14]);
 dot(start,5.5,'white','#245bff');dot(end,6,'#d53e40','white');
 // Put numbered handles at the most separated part of each road.
 const handles=[];
 for(const i of order){
   if(order.length===1)break;
   let score=-Infinity,pick;
   const path=paths[i];
   for(let k=1;k<path.length-1;k+=Math.ceil(path.length/90)){
     const [x,y]=path[k];
     let d=2500;
     for(const j of order)if(j!==i)for(const [a,b] of paths[j])d=Math.min(d,(a-x)**2+(b-y)**2);
     const space=Math.min(...labelled.map(([a,b])=>Math.hypot(a-x,b-y)));
     const value=Math.min(50,space)+Math.sqrt(d)*3-(space<28?100:0);
     if(value>score){score=value;pick=path[k]}
   }
   if(!pick)continue;
   handles.push([i,pick]);labelled.push([...pick,16]);
   dot(pick,11.5,colour(i),'white');c.font='bold 13px Arial';c.fillStyle='white';c.fillText(i+1,...pick);
 }
 for(let k=8;k>=7;k--)for(const [data,X,Y] of blocks)for(const [name,type,u,v] of data[k]){
   if(type==='village'&&z<11)continue;
   const x=X+u*size/4096,y=Y+v*size/4096;
   c.font=k===8?'bold 12px Arial':'11px Arial';
   const half=c.measureText(name).width/2;
   if(x<half+4||x>w-half-4||y<10||y>h-23||labelled.some(([a,b,r])=>Math.abs(x-a)<r+half+6&&Math.abs(y-b)<22))continue;
   if(paths.some(path=>path.some(([a,b])=>Math.abs(x-a)<half+2&&Math.abs(y-b)<8)))continue;
   labelled.push([x,y,half]);c.lineWidth=3;c.strokeStyle=night?'#172639':'#fff';c.strokeText(name,x,y);
   c.fillStyle=night?'#dae6f3':'#42536b';c.fillText(name,x,y);
 }
 canvas.onclick=e=>{
   const rect=canvas.getBoundingClientRect(),x=e.clientX-rect.left,y=e.clientY-rect.top;
   let closest=17,index=-1;
   for(const i of order)for(let j=1;j<paths[i].length;j++){
     const [a,b]=paths[i][j-1],[u,v]=paths[i][j],m=u-a,n=v-b;
     const f=Math.max(0,Math.min(1,((x-a)*m+(y-b)*n)/(m*m+n*n||1)));
     const dist=Math.hypot(a+m*f-x,b+n*f-y);
     if(dist<=closest){closest=dist;index=i}
   }
   for(const [i,[a,b]] of handles)if(Math.hypot(a-x,b-y)<17)index=i;
   if(index>=0)document.querySelectorAll('.routePick')[index]?.click();
 };
}
window.addEventListener('resize',queueRoutes);
function firstStopPicker(s,all,first){
 const eligible=all.filter(withinSearch);
 const hidden=all.filter(t=>!withinSearch(t)&&(!firstSavedOnly||starred(t.id))).length;
 const saved=eligible.filter(t=>starred(t.id));
 const ranked=rankLegSites(firstSavedOnly?saved:eligible,state.soc);
 const shown=ranked.map(r=>r.site);
 let html=`<div class="row"><h3>Choose first stop</h3><button class="link" data-review="choices">Back</button></div>
 <div class="siteTabs firstFilters" role="group" aria-label="Filter first stops">
 <button type="button" data-review="firstAll" aria-pressed="${!firstSavedOnly}">All sites <span>${eligible.length}</span></button>
 <button type="button" data-review="firstSaved" aria-pressed="${firstSavedOnly}">${favGlyph(17)} Favourites <span>${saved.length}</span></button></div>
 <div class="firstDistance"><div>Distance from route<small>Straight line · detour shown below</small></div>${distancePicker()}</div>
 ${distanceStatus()?`<div role="status">${distanceStatus()}</div>`:''}
 ${hidden?`<small>${hidden} beyond distance limit · Increase Max off route to see more</small>`:''}
 <p class="firstHelp" role="status">${shown.some(t=>t.atStart)?'Choose your current site only if already plugged in. Stops ahead keep '+reserveLabel()+' in reserve.':shown.length?'Reachable with '+reserveLabel()+' in reserve. Tap a site to replan.':firstSavedOnly?'No favourites available as a first stop.':'No reachable first stops found.'}</p>`;
 if(s.firstId)html+='<button class="secondary" data-review="reset">Use suggested stop</button>';
 for(const [i,t] of shown.entries()){
   html+=rangeHeading(ranked,i);
   const tag=t.atStart?'At your location':t.id===s.firstId?'Your first stop':t.id===first?.id?'Suggested':t.wider?'Longer detour':t.manualOnly?'Optional detour':'';
   html+=`<div class="firstOption">
   <button type="button" class="chooseFirst" data-first="${escapeText(t.id)}">
   ${tag?'<b class="firstTag">'+tag+'</b>':''}
   ${reviewRow(t,undefined,'separate')}
   <span>${t.atStart?'I’m charging here':dist(t.distance)+' · '+pct(direct(t))+' on arrival'} ${icon('next',14)}</span></button>
   ${starControl(t,true)}${chargerInfo(t)}</div>`;
 }
 const busy=[...s.stops,...(s.firstDetours||[])].filter(t=>withinSearch(t)&&!t.atStart&&t.free===0&&reachesNow(t)&&(!firstSavedOnly||starred(t.id)));
 if(busy.length){
   html+='<h3>Full now · check again later</h3>';
   for(const t of busy)html+=`<div class="firstOption"><div class="chooseFirst">${reviewRow(t,undefined,'separate')}<span>${dist(t.distance)} ahead</span></div>${starControl(t,true)}${chargerInfo(t)}</div>`;
 }
 if(firstSavedOnly){
   const excluded=[...s.stops,...(s.firstDetours||[])].filter(t=>withinSearch(t)&&starred(t.id)&&!saved.includes(t));
   const full=excluded.filter(t=>t.free===0).length;
   const reasons=[full?full+' reporting full':'',excluded.length>full?(excluded.length-full)+' outside your current range with reserve':''].filter(Boolean);
   if(reasons.length)html+='<p>Other favourites on this route · '+reasons.join(' · ')+'</p>';
   if(!Object.keys(prefs.starred||{}).length)html+='<p>Choose All sites and tap the star beside a charger to save it here.</p>';
   html+=favouriteGaps()+browseLink();
 }
 return html;
}
// A stop confirmation rebuilds the route. Only the service can mark it active.
let confirmingStops=null;
function departureSteps(confirmed){
 return `<div class="departureSteps" role="group" aria-label="Before departure">
 <span class="${confirmed?'done':'current'}" ${confirmed?'':'aria-current="step"'}><i>${confirmed?icon('check',15):'1'}</i>${confirmed?'Stops confirmed':'Confirm stops'}</span>
 ${icon('next',16)}
 <span ${confirmed?'class="current" aria-current="step"':''}><i>2</i>Start navigation</span>
 </div>`;
}
function departureDock(action,rows,s,firstLeg){
 const confirm=action==='confirm',busy=confirm&&!!confirmingStops;
 const label=busy?'Checking stops…':confirm?'Confirm '+countStops(rows.length):s.maps?'Open Google Maps':'Start on phone';
 let hint;
 if(busy)hint='Checking the route through your stops.';
 else if(rows[0]?.atStart)hint=confirm?'Confirm to include this charge and plan the drive from here.':
   (s.soc<rows[0].target?'Charge to '+rows[0].target+'% before leaving. ':'Target reached. ')+'Directions skip this site.';
 else if(confirm)hint=s.firstId?'Your first stop is selected. Confirm the full plan.':
   rows.length===1?'Keep this stop or tap Change to choose another.':'Use this plan or change your first stop.';
 else if(s.maps)hint=firstLeg?'Maps opens the first leg. Return here after charging.':'Check the route in Maps and tap Start if prompted.';
 else hint=rows.length?'Start directions to your first charger.':'Start directions to your destination.';
 return `<div class="startDock departureDock">
   <div class="departureHint" role="status">${hint}${confirm?'':tripTransferHint()}</div>
   <button class="primary" data-review="${action}" data-id="${escapeText(rows.map(r=>r.id).join('|'))}" ${busy?'disabled':''}>
   ${icon(confirm?'check':'nav',20)} ${label}</button></div>`;
}
function confirmStops(ids){
 if(confirmingStops)return;
 const request=confirmingStops={trip:state.tripId,version:state.routeVersion};
 expandedRoute=false;
 document.querySelector('article').scrollTop=0;
 drawReview();
 phone.editPlan('apply',ids);
 // A changed plan or stale GPS fix can cause the service to reject the request.
 setTimeout(()=>{
   if(confirmingStops!==request)return;
   confirmingStops=null;
   if(modal==='review'&&state.tripId===request.trip){
     drawReview();
     const hint=document.querySelector('.departureDock [data-review="confirm"]')?.previousElementSibling;
     if(hint)hint.textContent='Stops not confirmed. Check the updated plan and try again.';
   }
 },5000);
}
function reviewProblem(s,locked,first,alternative){
 let help,button;
 if(locked){
   help=first?.full?'The first charger is reporting full. Replan the stops before starting.':'Replan your charging stops before starting navigation.';
   button='<button class="primary" data-review="clear">Replan stops</button>';
 }else if(s.firstId){
   help='Try the suggested stop or choose another first stop.';
   button='<button class="primary" data-review="reset">Use suggested stop</button>';
 }else if(alternative){
   help='A different motorway speed gives you a complete plan.';
   button=`<button class="primary" data-review="speed" data-mph="${alternative.mph}">Use ${alternative.mph} mph · ${duration(alternative.total)}</button>`;
 }else{
   help='Check your starting charge and reserve, then try the charger search again.';
   button='<button class="primary" data-review="battery">Check battery &amp; reserve</button>';
 }
 return `<div class="reviewProblem"><h3 class="amber">${s.firstId?'This first stop leaves a gap':'No complete plan within reserve'}</h3>
 <p>${s.chargeStatus?escapeText(s.chargeStatus)+' · ':''}${help}</p>${button}</div>`;
}
function drawReview(){
 const s=state,p=s.plan,rows=p?.rows||[],first=rows[0],active=p?.active,locked=s.viaCount>0||active;
 const body=$('reviewBody');
 if(!body)return;
 const choosingRoute=s.routeReview&&!locked;
 const stage=choosingRoute?'route':'stops';
 const title=choosingRoute?'Choose route':s.speed>7?'Review trip':'Before you leave';
 if($('sheetTitle').textContent!==title)$('sheetTitle').textContent=title;
 if(body.dataset.stage!==stage){
   body.dataset.stage=stage;
   document.querySelector('article').scrollTop=0;
   choosingFirst=expandedRoute=false;
 }
 if(choosingRoute&&s.valid){
   const html=routeOptions(s);
   if(body._html!==html){body.innerHTML=html;body._html=html;queueRoutes()}
   return;
 }
 if(confirmingStops&&(confirmingStops.trip!==s.tripId||confirmingStops.version!==s.routeVersion||locked||!s.valid))confirmingStops=null;
 const eligible=[...s.stops,...(s.firstDetours||[])].filter(t=>t.id&&(t.atStart||t.free!==0&&reachesNow(t)));
 const pending=batteryPending(),ready=s.valid&&!pending;
 const routing=ready&&(s.majorPending||s.loadingTerrain||(!active&&s.searching&&(s.firstId||!directSafe())));
 const possible=ready&&!routing&&!!p?.possible&&(!!first||directSafe());
 const direct=possible&&!first&&directSafe();
 const alternative=!possible&&!locked&&s.speeds?.filter(v=>v.possible&&v.mph!==s.targetMph).sort((a,b)=>a.total-b.total)[0];
 const mapsLeg=s.maps&&(s.mapsNextOnly??(rows.length+(s.shuttle?1:0)>3));
 const selecting=choosingFirst&&!active;
 let text=possible&&first&&!selecting?departureSteps(active):'';
 text+=`<div class="reviewHero${s.roads?.length&&!s.firstId&&!locked?' compactRoute':''}"><div>Phone · ${s.maps?'Google Maps':'Wayline'}${s.shuttle?(s.ukBound?' · Calais → Folkestone':' · Folkestone → Calais'):s.crossingMiles?' · Ferry / rail':''}</div>
 <strong>${escapeText(s.name.split(',')[0])}</strong>
 <div>${s.valid?dist(s.miles)+' · '+duration(s.minutes+(possible?p.minutes+(p.detours||0):0))+(possible&&rows.length?' incl. charging':' route time'):escapeText(s.status||'Finding route…')}</div>
 ${ready?`<div class="reviewStats"><span>Start<b>${Math.floor(s.soc)}%</b></span><span>${s.destinationPct?'Dest. reserve':'Reserve'}<b>${arrivalLabel()}</b></span><span>Arrival<b>${possible?pct(p.finalPct):'—'}</b></span></div>`:''}</div>`;
 if(!choosingFirst)text+=crossingCard(s);
 const overview=s.valid?overviewButton():'';
 if(ready&&!locked&&!s.firstId&&!choosingFirst){
   text+=`<div class="reviewActions">${overview}<button class="secondary" data-review="routes" data-id="${escapeText(s.tripId+'|'+s.routeVersion)}">${icon('route',19)} Change route</button></div>`;
 }else text+=overview;
 let context='';
 if((s.alternative||s.preferMajor)&&s.maps&&locked)context+='<p>Google Maps chooses its own roads between your confirmed stops. Check its route before departure.</p>';
 if(ready&&!routing&&s.downhill){
   const d=s.downhill;
   context+=`<div class="reviewMeta"><b>First ${dist(d.miles)} · ↓ ${d.drop} m</b><br>Estimated battery with regen · ${s.soc.toFixed(1)}% → ${d.arrival.toFixed(1)}%${d.limited?'<br>Full battery limits recovery.':''}</div>`;
 }
 let action='';
 if(!s.valid||pending||routing){
   if(pending){
     text+=waitingBattery(s);
   }
   if(locked&&!s.routeFailed&&!pending&&(s.loadingTerrain||(!s.valid&&/routing|finding route/i.test(s.status||'')))){
     text+='<div role="status"><h3>Checking your stops…</h3><p>Wayline is checking each leg against your reserve. You’ll start navigation separately.</p></div>';
   }else if(!s.valid){
     text+=`<h3>${escapeText(s.status||'Finding the route…')}</h3>${s.routeFailed?'<button class="secondary" data-review="retry">Retry route</button>':/location/i.test(s.status)?'<button class="secondary" data-review="location">Location settings</button>':''}`;
   }else if(routing&&!s.majorPending)text+=`<h3>${s.loadingTerrain?'Checking elevation…':'Finding chargers along the route…'}</h3><p>Checking the drive to each site against your reserve.</p>`;
 }else if(choosingFirst&&!active){
   text+=firstStopPicker(s,eligible,first);
 }else{
   if(!locked&&!first?.atStart){
     for(const t of eligible.filter(t=>t.atStart&&t.id!==s.firstId)){
       text+=`<button class="chargeHere" data-first="${escapeText(t.id)}">${networkTile(t)}<span><b>I’m charging here</b><small>${escapeText([t.brand,t.name].filter(Boolean).join(' · '))}</small></span>${icon('next',18)}</button>`;
     }
   }
   if(!possible)text+=reviewProblem(s,locked,first,alternative);
   if(direct){
     text+=`<h3>No charging needed</h3><p>Estimated arrival is ${pct(p.finalPct)} with a ${arrivalLabel()} destination reserve. Wayline will keep checking as you drive.</p>`;
   }else if(first){
     text+=`<div class="row"><h3>${first.atStart?'Charging here':(active?(possible?'Confirmed':'Planned'):s.firstId?'Your':'Suggested')+' first stop'}</h3>
      ${!active||possible?`<button class="link" data-review="${active?'clear':'choices'}">${active?'Replan':'Change'}</button>`:''}</div>
      <div class="firstCard">${s.pinned?.includes(first.id)?'<b class="ok">Chosen stop</b>':''}${reviewRow(first,undefined,'inline')}
      <div class="legStats${first.atStart?' atStart':''}">${first.atStart?'':`<span>Drive<b>${dist(first.distance)}</b></span>`}<span>${first.atStart?'Now':'Arrive'}<b>${pct(first.arrival)}</b></span><span>${first.atStart?'Time left':'Charge'}<b>${first.tooFar?'—':first.atStart&&!first.minutes?'Ready':noTopUp(first)?'None':duration(first.minutes)}</b></span><span>Leave at<b>${leaveLevel(first)}</b></span></div>${reviewSpecs(first)}${teslaAccessNote(first)}${chargerInfo(first)}</div>`;
     if(possible){
       text+=`<button class="row reviewMore" aria-expanded="${expandedRoute}" data-review="more"><span>${expandedRoute?'Hide details':rows.length===1?'View final leg':'View all '+countStops(rows.length)} · ${duration(p.minutes)} charging</span>${icon(expandedRoute?'down':'next')}</button>`;
       if(expandedRoute){
         for(let i=1;i<rows.length;i++){
           const r=rows[i];
           text+=`<div class="reviewLeg">${s.pinned?.includes(r.id)?'<b class="ok">Chosen stop</b>':''}${reviewRow(r,i+1)}<p>${dist(r.leg)} leg · ${visitLevel(r,true)}</p>${starControl(r)}${teslaAccessNote(r)}${chargerInfo(r)}</div>`;
         }
         text+=`<p>Final leg · ${dist(Math.max(0,s.miles-rows.at(-1).distance))} · ${pct(p.finalPct)} at destination</p>`;
       }
     }
   }
   if(!possible&&!locked)text+='<button class="link" data-review="retry">Check chargers again</button><button class="link" data-review="nearby">Search nearby in Maps</button>';
   if(!first&&!locked&&(eligible.length||Object.keys(prefs.starred||{}).length))text+=`<button class="secondary" data-review="choices">${direct?'Add an optional charging stop':'Choose a first stop'}</button>`;
   text+=context;
   if(possible&&rows.length&&planCost(p))text+=`<div class="budgetLine"><b>${planCost(p)}</b><small>Energy only · check prices at each site</small></div>`;
   text+=browseLink();
   if(!locked)text+=speedChoices(s);
   if(possible&&(active||direct))action='depart';
   else if(first&&possible)action='confirm';
   text+=`<div class="reviewMeta">${s.soh?`${s.soh}% SOH · ${s.capacity.toFixed(2)} kWh · ${s.preferredTarget??80}% preferred<br>`:''}${s.terrain?'↑ '+s.ascent+' m · ↓ '+s.descent+' m':'Elevation unavailable'} · ${s.pace||70} ${s.metric?'km/h':'mph'} cruise estimate${s.shuttle?'<br>'+(s.ukBound?'Calais → Folkestone':'Folkestone → Calais')+' · Allow extra time for check-in and waiting.':''}</div>`;
 }
 if(!choosingFirst||!ready){
   if(locked&&!active&&s.routeFailed)text+='<button class="secondary" data-review="clear">Replan stops</button>';
   text+=`<div class="row reviewTools">${pending||(!possible&&ready&&!routing&&!locked&&!s.firstId&&!alternative)?'':'<button class="link" data-review="battery">Battery &amp; reserve</button>'}<button class="link" data-review="edit">Edit trip</button></div>`;
 }
 if(!choosingFirst)text+=recalcControl()+(pending?'':obdControl())+'<button class="link cancelReview" data-review="cancel">Cancel trip</button>';
 if(action&&!s.editing)text+=departureDock(action,rows,s,mapsLeg);
 if(body._html!==text){body.innerHTML=text;body._html=text}
}
document.addEventListener('click',e=>{
 const b=e.target.closest('[data-review],[data-first]');
 if(!b||modal!=='review'||!state.review)return;
 const action=b.dataset.review;
 if(action==='cancel'){phone.end();return}
 if(action==='firstAll'||action==='firstSaved'){
   firstSavedOnly=action==='firstSaved';drawReview();return;
 }
 if(action==='compare'||action==='road'||action==='routes'||action==='useRoute'){
   if(b.disabled||b.getAttribute('aria-pressed')==='true')return;
   if(action==='road')document.querySelector('article').scrollTop=0;
   choosingFirst=expandedRoute=false;phone.editPlan(action,b.dataset.id);return;
 }
 if(action==='speed'){
   save({targetMph:+b.dataset.mph});expandedRoute=false;
   phone.editPlan('speed',b.dataset.mph);return;
 }
 if(action==='choices'||b.dataset.first||action==='reset'||action==='clear'){
   choosingFirst=action==='choices'&&!choosingFirst;
   if(choosingFirst)firstSavedOnly=false;
   expandedRoute=false;
   if(action==='clear')phone.editPlan('clear','');
   else if(action!=='choices')phone.editPlan('first',b.dataset.first||'');
   drawReview();document.querySelector('article').scrollTop=0;return;
 }
 if(action==='more'){expandedRoute=!expandedRoute;drawReview()}
 if(action==='battery')car();
 if(action==='edit')plan();
 if(action==='retryBle')retryReader();
 if(action==='retry')phone.retry();
 if(action==='location')phone.settings('location');
 if(action==='nearby')phone.nearby();
 if(action==='confirm')confirmStops(b.dataset.id);
 if(action==='directions')phone.directions(state.tripId,state.routeVersion);
 if(action==='depart')phone.depart(state.tripId,state.routeVersion);
});
