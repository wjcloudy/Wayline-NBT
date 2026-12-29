// Trip preferences are stored locally. Live lookups are requested separately.
const budgets=[['gb','UK · £',.85],['fr','France · €',.60],['teslaGB','Tesla UK · £',.65],['teslaFR','Tesla FR · €',.50],['total','TotalEnergies FR · €',.65],['vadea','e-Vadea FR · €',.62]];
const networkOptions=[['Tesla','tesla.svg'],['IONITY','ionity.png'],['GRIDSERVE','gridserve.jpeg'],['Fastned','fastned.png'],['TotalEnergies','total.png'],['e-Vadea','evadea.png'],['Electra','electra.png'],['eborn','eborn.png'],['Osprey','osprey.png'],['InstaVolt','instavolt.webp'],['bp pulse','pulse.png'],['Shell Recharge','shell.png']];
function extraFields(){
 const toggle=(id,label)=>`<label class="optRow"><input id="${id}" type="checkbox" ${prefs[id]?'checked':''}>${label}</label>`;
 return `<div id="drivePrefs" class="prefPage" hidden>
 <p>Wayline checks the IONITY and Electra maps daily when opened. Tap a site on the charger map for its last check. Availability is checked separately during a trip.</p>
 <p>Pick any number. Other networks stay available for range and backups.</p>
 <div class="networkPicks">${networkOptions.map(([brand,logo])=>`<label><input type="checkbox" name="fav" value="${brand}" ${prefs.favourites?.includes(brand)?'checked':''}><img src="marks/${logo}" alt=""><span>${brand}</span></label>`).join('')}</div>
 <label>Other preferred networks<input id="preferred" maxlength="100" placeholder="Comma-separated names" value="${escapeText(prefs.preferred||'')}"></label>
 <label>Prefer at least this many CCS connectors<input id="minimum" type="number" min="0" max="100" value="${prefs.minimum||0}"></label>
 <p>Each non-preferred stop adds five minutes to the ranking only. Displayed times show the actual estimate.</p>
 </div><div id="tariffPrefs" class="prefPage" hidden>
 <label class="optRow"><input id="refreshRates" type="checkbox" ${prefs.refreshRates!==false?'checked':''}>Check published prices</label>
 <p>Once an hour for planned stops. Requests supported GRIDSERVE location pages and eborn’s tariff page. Other sites, including Tesla, use estimates.</p>
 <label>My tariff applies to<input id="priceNetwork" maxlength="50" placeholder="All networks in this currency" value="${escapeText(prefs.priceNetwork??prefs.preferred??'')}"></label>
 <div class="row"><label>My price / kWh<input id="price" type="number" min="0" max="10" step=".001" placeholder="0.55" value="${prefs.price??''}"></label>
 <label>Currency<select id="currency"><option>GBP</option><option ${prefs.currency==='EUR'?'selected':''}>EUR</option></select></label></div>
 <p>Your rate overrides published prices in this currency. Enter one network above or leave blank for all.</p>
 <details id="costs"><summary>Estimated rates per kWh</summary>
 <p>Planning estimates only. UK and France are fallback rates. Check Tesla’s app for site, time and membership prices.</p>
 <div class="rateGrid">${budgets.map(([k,title,rate])=>`<label>${title}<input type="number" id="rate-${k}" min="0" max="10" step=".001" required value="${prefs.rates?.[k]??rate}"></label>`).join('')}</div>
 <p>Includes 5% charging losses. Excludes fees and starting energy. Where timing allows, Wayline buys more at the cheaper of two consecutive stops in the same currency.</p></details>
 </div><div id="journeyPrefs" class="prefPage" hidden>
 <label class="optRow"><input id="spokenTraffic" type="checkbox" ${prefs.spokenTraffic!==false?'checked':''}>Speak traffic alerts</label>
 <p>Hear major disruptions and delays of 5 minutes or more. Requires TomTom traffic.</p>
 <label class="optRow"><input id="fasterRoutes" type="checkbox" ${prefs.fasterRoutes!==false?'checked':''}>Suggest faster routes while driving</label>
 <p>Save at least 5 minutes including charging. With TomTom, comparisons include live delays.</p>
 <label class="optRow"><input id="spokenFaster" type="checkbox" ${prefs.spokenFaster!==false?'checked':''}>Read faster route suggestions aloud</label>
 <label class="optRow"><input id="spokenRange" type="checkbox" ${prefs.spokenRange!==false?'checked':''}>Speak range, speed and fallback advice</label>
 <p>Hear when a slower motorway speed could preserve your reserve or which charger to consider instead. Follow road signs and conditions.</p>
 ${toggle('spokenAlerts','Speak other urgent charger alerts')}
 <p>These alerts also play over Google Maps. Muting Wayline during built-in navigation silences them.</p>
 ${toggle('forecasts','Adjust for weather')}
 <p>Send three route samples to Open-Meteo for wind, temperature and rain estimates. The adjustment is experimental.</p>
 ${toggle('keepLog','Save trip and charger history')}
 <p>The current trip is cached for recovery. Keep up to 12 finished trips with energy and charging graphs on this phone, plus charger availability samples. No GPS trail.</p>
 <button type="button" class="link" data-history>View history</button></div>`;
}
function extraOptions(){
 const favourites=[...document.querySelectorAll('input[name="fav"]:checked')].map(el=>el.value);
 const networks=[...new Set([...favourites,...$('preferred').value.split(',').map(v=>v.trim()).filter(Boolean)])].join(',');
 return {networks,favourites,priceNetwork:$('priceNetwork').value.trim(),refreshRates:$('refreshRates').checked,rates:Object.fromEntries(budgets.map(([k])=>[k,+$('rate-'+k).value])),preferred:$('preferred').value.trim(),minimum:+$('minimum').value,price:$('price').value===''?null:+$('price').value,currency:$('currency').value,
   fasterRoutes:$('fasterRoutes').checked,spokenTraffic:$('spokenTraffic').checked,spokenFaster:$('spokenFaster').checked,
   spokenAlerts:$('spokenAlerts').checked,spokenRange:$('spokenRange').checked,forecasts:$('forecasts').checked,keepLog:$('keepLog').checked};
}
function planCost(p){
 const amounts=[p.gbp>0?'£'+p.gbp.toFixed(2):'',p.eur>0?'€'+p.eur.toFixed(2):''].filter(Boolean);
 return amounts.length?'Est. '+amounts.join(' + '):'';
}
function stopCost(s){
 if(Number.isFinite(s.rate)){
   const unit=s.currency==='EUR'?'€':'£';
   const charge=Number.isFinite(s.cost)?unit+s.cost.toFixed(2)+' · '+s.metered.toFixed(1)+' kWh · ':'';
   const origin=s.rateTime?escapeText(s.rateSource)+' · checked '+new Date(s.rateTime).toLocaleTimeString('en-GB',{hour:'2-digit',minute:'2-digit'}):s.rateSource==='Manual'?'Your rate':'Estimate';
   return `<div class="sub">${origin}<br>${charge}${unit}${+s.rate.toFixed(3)===+s.rate.toFixed(2)?s.rate.toFixed(2):s.rate.toFixed(3)}/kWh${s.rateSource==='eborn'?' · Billed by whole kWh':''}${s.shifted?' · Extra at lower rate':''}</div>`;
 }
 if(!isTrip||!Number.isFinite(s.kwh)||!Number.isFinite(prefs.price))return '';
 if(prefs.preferred&&!(s.brand||'').toLowerCase().includes(prefs.preferred.toLowerCase()))return '';
 return `<div class="sub">${s.kwh.toFixed(1)} kWh · ~${prefs.currency==='EUR'?'€':'£'}${(prefs.price*s.kwh).toFixed(2)} at your rate</div>`;
}
let facilityId=0,services='',lastStats='';
function clearFacilities(){facilityId++;services=lastStats=''}
function siteExtras(s){
 if(!lastStats){
   const m=state.miles?Math.round(state.minutes*s.distance/state.miles):0;
   const h=JSON.parse(phone?.stats?.(s.lat,s.lon,m)||'{}');
   lastStats=(h.visits?`Charging worked on ${h.worked} of your last ${h.visits} recorded visits. `:'')+(h.samples?`${h.open} of ${h.samples} recent samples had free ports. ${h.percent>=0?'Estimated chance of a free port near arrival time · '+h.percent+'% from '+h.similar+' local samples.':'Too few observations at this time for a forecast.'} Availability history cannot verify hardware reliability.`:'No local occupancy history at this site.');
 }
 return `<p>${escapeText(lastStats)}</p><button class="link" id="amenities">Food, toilets &amp; water nearby</button>
 <div id="services" class="sub">${services||'Look up this site on OpenStreetMap via Overpass'}</div>
 <p>Search Google Maps near this site</p><div class="siteTabs"><button data-near="food">Food</button><button data-near="toilets">Toilets</button><button data-near="water">Water</button></div>`;
}
let offeredPlace='',shareTicket=0;
function deferShare(){
 ++shareTicket;offeredPlace='';$('sharePlace').close();
}
function discardPlace(){
 phone.clearShare(offeredPlace);deferShare();
}
function checkShared(){
 if(!mapReady||document.hidden||waitingTrip)return;
 const value=phone?.shared?.();
 if(!value||value===offeredPlace)return;
 ++shareTicket;offeredPlace=value;
 $('sharePreview').textContent=value.length>140?value.slice(0,139)+'…':value;
 $('shareInfo').textContent='Check the match before planning. Google short links are resolved online.'+
   (isTrip?' Your trip stays active while you search.':'');
 const find=$('resolvePlace');
 find.disabled=false;find.textContent='Find shared destination';
 find.onclick=()=>{
   find.disabled=true;find.textContent='Finding place…';
   phone.importPlace(value,++shareTicket);
 };
 if(!$('sharePlace').open)$('sharePlace').showModal();
}
$('ignoreShare').onclick=discardPlace;
$('sharePlace').oncancel=e=>{e.preventDefault();discardPlace()};
document.addEventListener('visibilitychange',checkShared);
function extraEvent(event,data){
 if(event==='rated'){
    rated='Saved · '+escapeText(data);lastStats='';
    if($('rateMessage'))$('rateMessage').textContent=rated;
    return true;
 }
 if(event==='shared'){
   const [ticket,place]=JSON.parse(data);
   if(ticket!==shareTicket||!offeredPlace||phone.shared()!==offeredPlace)return true;
   if(waitingTrip){deferShare();return true}
   if(!place){
     $('shareInfo').textContent='Couldn’t find a destination. Check your connection or share a place pin or address from Maps.';
     $('resolvePlace').disabled=false;$('resolvePlace').textContent='Try again';
     return true;
   }
   if(!phone.clearShare(offeredPlace))return true;
   deferShare();
   for(const dialog of document.querySelectorAll('dialog[open]'))dialog.close();
   if(modal!=='plan')plan();
   $('query').value=place;clearDestination();$('find').requestSubmit();
   return true;
 }
 if(event==='cleared'){if($('historyBody'))$('historyBody').textContent='Saved history deleted.';return true}
 if(event==='facilities'||event==='facilityError'){
   const r=event==='facilities'?JSON.parse(data):{id:+data};
   if(r.id!==facilityId||!$('services'))return true;
   services=!r.items?'Lookup unavailable. Tap to retry.':r.items.length?r.items.sort((x,y)=>x.m-y.m).slice(0,8).map(x=>`<div class="leg">${escapeText(x.name||x.type.replaceAll('_',' '))} · ${x.m} m</div>`).join('')+'Straight-line distances · check access · © OpenStreetMap contributors':'No facilities listed within 400 m.';
   $('services').innerHTML=services;return true;
 }
 return false;
}
const signedTrim=n=>(n>0?'+':'')+n.toFixed(1);
const trendDistance=d=>(d*multiplier()).toFixed(1)+' '+unit();
let trendPosition=null,trendLeg=false,trendKey='',pastTrends=[];
function nextEnergy(s){
 if(!s.valid||!Number.isFinite(s.soc)||s.batteryKnown===false)return null;
 const site=onwardSite(),distance=site?.distance??s.miles,arrival=site?site.directPct??site.arrival:s.arrival;
 if(!(distance>.01)||!Number.isFinite(arrival))return null;
 const reserve=site?s.reserve:arrivalReserve();
 const levels=s.energyAhead?.length>1&&s.energyAhead.every(Number.isFinite)?s.energyAhead.slice():[s.soc,arrival];
 levels[0]=s.soc;levels[levels.length-1]=arrival;
 return {site,distance,arrival,reserve,levels,name:site?chargerName(site):s.name,
   role:site?s.plan.active?'Next charger':'Suggested charger':'Destination'};
}
function forecastCard(f){
 const low=f.arrival<f.reserve||f.site?.reachable===false;
 return `<div class="energyStop">
   <div class="row">${f.site?networkTile(f.site):icon('flag',24)}<div class="grow">
   <small>${f.role} · ${dist(f.distance)}</small><b>${escapeText(f.name)}</b></div>
   <strong class="${low?'amber':''}">${f.arrival<0?'Out of range':f.arrival.toFixed(1)+'%'}</strong></div>
   <div class="energyKey"><span>${chargeMode(state)?'If leaving now':'Forecast'}</span><span>${f.reserve}% reserve</span></div>
 </div>`;
}
function trendPlot(rows,selected=null,leg=false,count=0,history=-1){
 const ahead=history<0?nextEnergy(state):null;
 const onlyAhead=!rows?.length&&!!ahead;
 if(onlyAhead)rows=[[0,state.soc,state.soc,true]];
 if(!rows?.length)return '<div class="trendEmpty"><b>Waiting for live battery data</b><p>Start driving with the adapter connected. Wayline records actual charge about every half mile. Manual estimates never count as readings.</p></div>';
 const first=leg?Math.max(0,rows.map(r=>!!r[3]).lastIndexOf(true)):0;
 const last=rows.length-1,idx=selected==null?last:Math.max(first,Math.min(last,selected));
 const visible=rows.slice(first),r=rows[idx],gap=r[2]-r[1],a=r[4];
 const changes=visible.map((v,i)=>v[4]?first+i:-1).filter(i=>i>=0);
 const revised=visible.some(v=>v[4])&&visible.some(v=>Number.isFinite(v[5]));
 const levels=visible.flatMap(v=>[v[1],v[2],v[5]]).filter(Number.isFinite);
 if(ahead)levels.push(...ahead.levels,ahead.reserve);
 const lo=Math.max(0,Math.floor(Math.min(...levels)-1)),hi=Math.min(100,Math.ceil(Math.max(...levels)+1));
 const start=visible[0][0],now=rows[last][0],span=Math.max(.01,now-start+(ahead?.distance||0));
 const x=v=>33+(v-start)*272/span,y=v=>12+(hi-v)*131/Math.max(1,hi-lo);
 const aheadLine=ahead?ahead.levels.map((value,i)=>(i?'L':'M')+
   x(now+ahead.distance*i/(ahead.levels.length-1)).toFixed(2)+' '+y(Math.max(0,value)).toFixed(2)).join(' '):'';
 const path=k=>visible.map((v,i)=>{
   const m=!i||v[3]?'M':'L';
   return Number.isFinite(v[k])?m+x(v[0]).toFixed(2)+' '+y(v[k]).toFixed(2)+(k===5&&v[4]?'M'+x(v[0]).toFixed(2)+' '+y(v[2]).toFixed(2):''):'';
 }).join(' ');
 const values=[['Actual',r[2],'observed'],['Predicted',r[1],'original']];
 if(revised)values.push(['Adjusted',r[5],'adapted']);
 const line=(k,cls)=>'<path d="'+path(k)+'" class="'+cls+'" fill="none" stroke-linejoin="round"/>';
 const total=leg?changes.length:count||changes.length;
 const prev=changes.filter(i=>i<idx).at(-1),next=changes.find(i=>i>idx);
 const step=(i,label,flip)=>`<button type="button" data-sample="${i??''}" aria-label="${label}" ${i==null?'disabled':''}>${flip?'<span>‹</span>':''}${label}${flip?'':'<span>›</span>'}</button>`;
 return `<div class="routeTrend" data-history-index="${history}" data-offset="${first}" data-leg="${+leg}" data-span="${span}">
 ${ahead?forecastCard(ahead):''}
 ${onlyAhead?'':`
 ${rows.some((v,i)=>i&&v[3])?`<div class="trendScope"><button data-scope="0" aria-pressed="${!leg}">Whole trip</button><button data-scope="1" aria-pressed="${leg}">Latest leg</button></div>`:''}
 <div class="row trendDelta"><b>${Math.abs(gap)<.05?'On prediction':Math.abs(gap).toFixed(1)+(Math.abs(gap).toFixed(1)==='1.0'?' pt ':' pts ')+(gap<0?'below':'above')}</b><button type="button" data-sample="${last}">${trendDistance(r[0])}${idx<last?' · Go to latest':''}</button></div>
 <div class="trendValues">${values.map(([label,n,cls])=>`<div class="${cls}"><small>${label}</small><strong>${Number.isFinite(n)?n.toFixed(1)+'%':'—'}</strong></div>`).join('')}</div>
 `}
 <svg class="trendChart" viewBox="0 0 320 173" role="img" aria-label="Battery percentage over distance.${ahead?' Dashed forecast to '+escapeText(ahead.name)+'.':''}${onlyAhead?'':' Tap the plot to inspect a reading.'}">
 ${[lo,(lo+hi)/2,hi].map(t=>`<text x="28" y="${y(t)+4}" text-anchor="end">${+t.toFixed(1)}%</text><path d="M33 ${y(t)}H305" stroke="var(--edge)"/>`).join('')}
 ${ahead?`<rect x="${x(now)}" y="12" width="${305-x(now)}" height="131" fill="var(--blue)" opacity=".06"/>
 <path class="energyReserve" d="M${x(now)} ${y(ahead.reserve)}H305"/>
 <path class="energyFuture" d="${aheadLine}"/>
 <circle cx="305" cy="${y(Math.max(0,ahead.arrival))}" r="4" fill="var(--blue)"/>
 <text x="33" y="164">${onlyAhead?'Now · '+state.soc.toFixed(1)+'%':dist(start)}</text>
 ${!onlyAhead&&x(now)>85&&x(now)<243?`<text x="${x(now)}" y="164" text-anchor="middle">Now</text>`:''}
 <text x="305" y="164" text-anchor="end">+${dist(ahead.distance)}</text>`:span>.1?[0,.5,1].map((f,i)=>`<text x="${33+272*f}" text-anchor="${['start','middle','end'][i]}" y="164">${dist(start+span*f)}</text>`).join(''):''}
 ${visible.map((v,i)=>i&&v[3]?`<path stroke="var(--sub)" stroke-dasharray="2 4" d="M${x(v[0])} 10V145"/>`:'').join('')}
 ${ahead?`<path d="M${x(now)} 12V143" stroke="var(--blue)" opacity=".45"/><circle cx="${x(now)}" cy="${y(state.soc)}" r="3.5" fill="var(--blue)"/>`:''}
 ${onlyAhead?'':`${line(1,'original')}${revised?line(5,'adapted'):''}${line(2,'observed')}
 ${changes.map(i=>`<circle cx="${x(rows[i][0])}" cy="${y(rows[i][2])}" r="3" class="trimPoint"/>`).join('')}
 <path d="M${x(r[0])} 8V145" stroke="var(--ink)" opacity=".45"/>
 <circle cx="${x(r[0])}" cy="${y(r[2])}" r="5" class="readingPoint"/>`}
 </svg>
 ${onlyAhead?'':`<input type="range" class="trendSeek" min="${first}" max="${last}" value="${idx}" aria-label="Reading along route" aria-valuetext="${trendDistance(r[0])} · ${r[2].toFixed(1)} percent" ${last===first?'disabled':''}>
 ${changes.length?`<div class="row trimNav">${step(prev,'Previous',true)}<b>${total} ${total===1?'trim':'trims'}</b>${step(next,'Next',false)}</div>`:''}
 ${a?`<div class="trimDetail"><strong>Trim at ${trendDistance(r[0])}</strong>
 <p>Used ${Math.abs((a[7]-1)*100).toFixed(1)}% ${a[7]<1?'less':'more'} energy than the reference over ${trendDistance(a[4])}${Number.isFinite(a[8])?' at an average of '+Math.round(a[8]/(state.metric?1:1.609344))+(state.metric?' km/h':' mph'):''}.</p>
 <div class="row"><span>Energy adjustment</span><b>${signedTrim((a[0]-1)*100)}% → ${signedTrim((a[1]-1)*100)}%</b></div>
 <div class="row"><span>${a[6]?'Next stop':'Destination'} forecast</span><b>${signedTrim(a[5])} pts</b></div></div>`:
 `<p class="trendHint">${r[3]?escapeText(r[6]||'New leg')+' · ':''}${changes.length?'Gold markers show efficiency adjustments. Tap the chart or use Previous and Next.':'Drag to compare readings. Trims appear after a reliable driving sample.'}</p>`}`}
 </div>`;
}
function selectTrend(panel,index,leg,focus=false){
 const saved=Number(panel.dataset.historyIndex),t=saved<0?state:pastTrends[saved];
 if(!t?.plot?.length)return;
 if(saved<0){trendPosition=index===t.plot.length-1?null:index;trendLeg=leg}
 const parent=panel.parentElement;
 panel.outerHTML=trendPlot(t.plot,index,leg,t.adjustments,saved);
 if(focus)parent.querySelector('.trendSeek')?.focus({preventScroll:true});
}
document.addEventListener('click',e=>{
 const panel=e.target.closest('.routeTrend');if(!panel)return;
 const b=e.target.closest('button'),leg=panel.dataset.leg==='1';
 if(b?.hasAttribute('data-scope'))selectTrend(panel,null,b.dataset.scope==='1');
 if(b?.hasAttribute('data-sample'))selectTrend(panel,+b.dataset.sample,leg);
 const svg=e.target.closest('.trendChart');
 if(svg){
   const rect=svg.getBoundingClientRect(),seek=panel.querySelector('.trendSeek');
   if(!seek)return;
   const t=Math.min(1,Math.max(0,((e.clientX-rect.left)*320/rect.width-33)/272));
   const rows=(+panel.dataset.historyIndex<0?state:pastTrends[+panel.dataset.historyIndex]).plot;
   const at=rows[+seek.min][0]+t*Number(panel.dataset.span);
   let best=+seek.min;
   for(let i=best+1;i<=+seek.max;i++)if(Math.abs(rows[i][0]-at)<=Math.abs(rows[best][0]-at))best=i;
   selectTrend(panel,best,leg);
 }
});
document.addEventListener('change',e=>{
 if(!e.target.matches('.trendSeek'))return;
 const panel=e.target.closest('.routeTrend');
 selectTrend(panel,+e.target.value,panel.dataset.leg==='1',true);
});
function chargeCharts(sessions){
 if(!sessions?.length)return '';
 return `<details class="chargeHistory"><summary>Charging history · ${sessions.length}</summary>${sessions.map((c,i)=>
   `<div class="packPower"><b>Charge ${i+1} · ${new Date(c.time).toLocaleTimeString('en-GB',{hour:'2-digit',minute:'2-digit'})}</b>${powerGraph(c.points,c.thermal)}</div>`).join('')}</details>`;
}
function openTrend(){
 trendPosition=null;trendLeg=false;trendKey='';
 openSheet('trend','Route energy','<button class="secondary" id="energyDiagnostics">BMW iDrive readings</button><div id="trendBody"></div><div id="completedCharges"></div><button class="secondary" data-history>Trip history</button><button class="secondary" id="energyBattery">Battery &amp; adapter</button>');
 $('completedCharges').innerHTML=chargeCharts(JSON.parse(phone?.chargeHistory?.()||'[]'));
 $('energyDiagnostics').onclick=openDiagnostics;
 $('energyBattery').onclick=car;
 drawTrend();
}
function drawTrend(){
 const s=state,w=s.conditions;
 const site=onwardSite();
 const key=JSON.stringify([s.tripId,s.routeVersion,s.valid,s.soc,s.energyAhead,site?.id,site?.reachable,site?.directPct,s.plan?.active,
   dist(site?.distance??s.miles),s.arrival,s.destinationReserve,s.plot?.length,s.plot?.at(-1),s.live,s.source,s.metric,s.terrain,s.chargingNow,s.effective,w?.age,s.reserve]);
 if(key===trendKey)return;
 trendKey=key;
 const trimLabel=v=>signedTrim((v-1)*100)+'%';
 const source=s.chargingNow?'Charging · next leg starts on departure':s.live?'Live iDrive':s.plot?.length?'iDrive unavailable · last recorded sample':s.source;
 $('trendBody').innerHTML=`<div class="trendSource">${escapeText(source||'Waiting for iDrive')} · ${s.keepLog?'Saved on this phone':'Cached for this trip'}</div>
 ${trendPlot(s.plot,trendPosition,trendLeg,s.adjustments)}
 ${Number.isFinite(s.effective)?`<h3>Efficiency learning</h3><div class="trimStats">${[['Recent',s.recent],['Car',s.baseline],['Applied',s.effective]].map(([k,v])=>`<div>${k}<b>${trimLabel(v)}</b></div>`).join('')}</div>
 <p>Overall adjustments to energy use. Recent driving accounts for up to 70% at each speed. See Settings → Learned efficiency for the breakdown.</p>`:''}
 <p>Each leg starts with a fixed prediction. Adjusted shows the forecast from the previous trim, before using the next reading. Gaps mark charging, rerouting or missing readings.</p>
 <h3>Reserve</h3><p>${reserveLabel()} at chargers · ${arrivalLabel()} at destination</p>
 <h3>Conditions</h3><p>${w?`${Math.round(w.temp)}°C · ${Math.round(w.wind)} km/h wind · ${w.rain} mm rain${Number.isFinite(w.difference)?'<br>Weather adjustment '+(w.difference>0?'+':'')+w.difference.toFixed(1)+' kWh':''}<br>Open-Meteo · ${w.age} min ago · experimental`:s.forecasts?'Forecast pending or unavailable. No weather correction.':'Weather adjustment off.'}</p>
 <p>${s.terrain?'Climb '+s.ascent+' m · descent '+s.descent+' m':'Elevation unavailable'}${s.crossingMiles>0?'<br>'+dist(s.crossingMiles)+' carried by ferry or train. Time included, no driving energy. Verify battery on exit.':''}</p>`;
}
function openHistory(){
 const rows=JSON.parse(phone?.logs?.()||'[]').reverse(),d=document.createElement('dialog');
 pastTrends=rows;
 d.id='historyDialog';d.innerHTML=`<div class="row"><h2>Trip history</h2><button class="round" aria-label="Close history">${icon('close')}</button></div>
 <div id="historyBody"><p>Local records of trips with live readings. Charging energy is estimated from battery gain.</p>
 ${rows.length?rows.map((t,i)=>`<details><summary>${new Date(t.time).toLocaleDateString('en-GB')} · ${dist(t.miles)} · ${duration(t.minutes)}</summary><p>${t.stops} sessions · ${t.kwh.toFixed(1)} kWh · ${t.peak.toFixed(1)} kW peak</p>${trendPlot(t.plot,null,false,t.adjustments,i)}${chargeCharts(t.charges)}</details>`).join(''):'<p>No trips saved yet. Enable history in Settings → Driving &amp; history before departure.</p>'}
 <button class="link" id="eraseHistory">Clear trips and charger samples</button></div>`;
 document.body.append(d);d.onclose=()=>d.remove();d.querySelector('button').onclick=()=>d.close();
 $('eraseHistory').onclick=e=>{
   if(e.target.dataset.ok){phone?.clearLogs?.();return}
   e.target.dataset.ok=1;e.target.textContent='Tap again to delete all saved history';
 };
 d.showModal();
}
document.addEventListener('click',e=>{
 const b=e.target.closest('button');
 if(b?.dataset.near&&currentStop)phone.searchAt(currentStop.lat,currentStop.lon,b.dataset.near);
 if(b?.dataset.outcome&&state.chargingNow)phone.rateStop(activePlan().rows[0].id,b.dataset.outcome==='yes');
 if(e.target.closest('[data-trend]'))openTrend();
 if(e.target.closest('[data-history]'))openHistory();
 if(e.target.closest('#amenities')){
   services='Checking OpenStreetMap…';$('services').textContent=services;
   phone.amenities(currentStop.lat,currentStop.lon,++facilityId);
 }
});
setInterval(checkShared,1500);
