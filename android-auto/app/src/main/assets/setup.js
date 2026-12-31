const prefs=JSON.parse(localStorage.getItem('i3')||'{}');
let chosen=null,places=[],searchFor=null,originalQuery='',searchTimer=0;
function destinationAction(){
 const action=$('startNav');
 if(!action||waitingTrip)return;
 const pending=searchFor!==null;
 action.disabled=pending;
 action.hidden=!chosen;
 action.type=chosen?'submit':'button';
 action.textContent=chosen?(isTrip?'Replan route & charging':'Plan route & charging'):
    pending?'Searching…':$('query').value.trim()?'Search destination':'Enter destination';
 $('departureHint').hidden=!chosen;
 if(chosen)$('departureHint').textContent='Review the route on your phone before starting.';
}
function revealDestination(){
 const box=$('places'),panel=document.querySelector('article');
 // Keep the input and first result together, even after the soft keyboard closes.
 const top=$('find').hidden?box:$('find');
 const header=$('overlay').classList.contains('landing')?0:$('modalHead').offsetHeight;
 panel.scrollTop=window.innerHeight<500?panel.scrollTop+top.getBoundingClientRect().top-panel.getBoundingClientRect().top-header-8:0;
}
function clearDestination(){
 clearTimeout(searchTimer);
 chosen=null;places=[];searchFor=null;
 $('find').hidden=false;$('places').className='';$('places').replaceChildren();
 $('places').after($('homeMap'));
 $('startError').textContent='';$('startSettings').hidden=true;
 destinationAction();
}
function focusDestination(){
 $('query').focus();$('query').select();revealDestination();
}
function chooseDestination(place){
 chosen=place;
 $('query').value=place.name;$('find').hidden=true;
 $('places').className='picked';
 $('places').after($('homeMap'));
 $('places').innerHTML=`<div class="destinationCard"><div class="grow"><small>${icon('check',17)} Destination selected</small><strong>${escapeText(place.name)}</strong></div><button type="button" id="changePlace">Change</button></div>`;
 $('changePlace').onclick=()=>{
   const matches=places;
   $('query').value=originalQuery||place.name;
   clearDestination();
   if(matches.length>1)showDestinations(matches);
   else focusDestination();
 };
 destinationAction();revealDestination();
}
function showDestinations(results){
 clearTimeout(searchTimer);searchFor=null;
 places=results;
 const box=$('places');
 box.replaceChildren();
 if(places.length===1){chooseDestination(places[0]);return}
 if(!places.length){
   box.textContent='No matches. Try a postcode, a town and country, or coordinates.';
 }else{
   box.className='choosing';
   box.before($('homeMap'));
   box.innerHTML=`<h3>Choose your destination</h3><p>Tap one of these ${places.length} matches to continue.</p>`;
   for(const place of places){
     const b=document.createElement('button');
     b.type='button';b.className='match';
     const comma=place.name.indexOf(',');
     const title=comma>0?place.name.slice(0,comma):place.name;
     const region=comma>0?place.name.slice(comma+1).trim():'';
     b.innerHTML=`${icon('pin',21)}<span class="grow"><strong>${escapeText(title)}</strong>${region?`<small>${escapeText(region)}</small>`:''}</span><b>Select ${icon('next',16)}</b>`;
     b.onclick=()=>chooseDestination(place);
     box.append(b);
   }
   const change=document.createElement('button');
   change.type='button';change.id='editSearch';change.textContent='Edit search';
   change.onclick=()=>{clearDestination();focusDestination()};
   box.append(change);
 }
 destinationAction();revealDestination();
}
function fields(s,locked,separate=false){
 return `<div class="row"><label ${separate?'hidden':''}>Battery now (%)<input id="${separate?'unusedSoc':'soc'}" ${separate?'disabled':'required'} type="number" min="0" max="100" step="any" placeholder="e.g. 70" value="${s.soc==null?'':Number(s.soc.toFixed(1))}" ${locked?'disabled':''}></label>
 <label>Charger reserve<input id="reserve" required type="number" min="1" max="100" value="${s.reserveAmount??s.reserve??12}"></label></div>
 <label>Reserve unit<select id="reserveUnit">${[['pct','Percent of battery'],['mi','Miles'],['km','Kilometres']].map(([v,t])=>`<option value="${v}" ${s.reserveUnit===v?'selected':''}>${t}</option>`).join('')}</select></label>
 <div class="sub">How much charge to keep when you reach a charger. For miles or kilometres, Wayline uses your average efficiency.</div>
 <label>Destination reserve (%)<input type="number" id="destPct" min="1" max="100" placeholder="Same as charger reserve" value="${s.destinationPct||''}"></label>
 <div class="row"><label>Motorway (mph)<input id="targetMph" type="number" required min="50" max="70" value="${s.targetMph??70}"></label>
 <label>Charge to (%)<input id="preferredTarget" type="number" required min="50" max="95" value="${s.preferredTarget??80}"></label></div>
 <div class="sub">Wayline may suggest charging above this target to reach the next stop with your reserve.</div>
 <label>Max DC charging power (kW)<input id="maxChargeKw" type="number" inputmode="decimal" min="1" max="50" step="0.1" required value="${carLimit(s)}"></label>
 <div class="sub">i3 maximum 50 kW. The trip planner assumes a warm battery. It allows more time above 85% and at slower chargers.</div>
 <div class="row"><label>As new (kWh)<input id="capacity" required type="number" step="any" min="10" max="42.2" value="${s.nominal??s.capacity??37.9}"></label>
 <label>Battery health (%)<input id="soh" type="number" step="0.1" min="1" max="100" required value="${s.soh??90}"></label></div>
 <div class="note" id="usable" aria-live="polite"></div><div class="row">
 <label>Starting mi/kWh<input id="efficiency" required type="number" step="any" min="1" max="7" value="${Number((s.initialEfficiency??s.efficiency??3.7).toFixed(2))}"></label></div>
 <div class="sub">Wayline uses this until it has enough driving data. Changing it keeps your saved readings.</div>`;
}
function bindCapacity(){
 const show=()=>{
   const valid=['capacity','soh'].every(id=>$(id).validity.valid);
   $('usable').textContent=valid?(+$('capacity').value*+$('soh').value/100).toFixed(2)+' kWh usable at full charge. Enter usable capacity when new.':'Check battery capacity and health.';
 };
 $('capacity').oninput=$('soh').oninput=show;
 show();return show;
}
function formValues(){
 const reserveUnit=$('reserveUnit').value,reserveAmount=+$('reserve').value;
 return {destinationPct:+$('destPct').value||0,reserveUnit,reserveAmount,reserve:reserveAmount,...Object.fromEntries(['soc','capacity','efficiency','maxChargeKw','soh','preferredTarget','targetMph'].map(k=>[k,+$(k).value]))};
}
function save(v){
 if(v.maxChargeKw){
   const key=(v.profile||state.profile||prefs.profile||'My i3').toLowerCase();
   const {capacity,soh,maxChargeKw,preferredTarget,efficiency}=v;
   prefs.vehicles={...prefs.vehicles,[key]:{capacity,soh,maxChargeKw,preferredTarget,efficiency}};
   prefs.chargeLimits={...prefs.chargeLimits,[key]:v.maxChargeKw};
 }
 const {soc,...settings}=v;Object.assign(prefs,settings);
 localStorage.setItem('i3',JSON.stringify(prefs));
 phone?.projectedProfile?.(JSON.stringify({...prefs,useSavedKey:!!(phone?.hasTrafficKey?.())}));
}
function carSource(s){
 const age=s.headUnit&&s.readingAge>=0?' · SOC '+(s.readingAge<1?'just now':s.readingAge+'s ago'):'';
 return s.source+age;
}
function car(){
 if(!isTrip){playing=false;render()}
 openSheet('car','BMW i3 · 120 Ah',`<p id="carSource">${isTrip?escapeText(carSource(state)):'Demo mode · change the battery level to test charging fallbacks.'}</p>
 ${isTrip&&state.headUnit&&phone?.backgroundRestricted?.()?'<div class="note amber">Android restricts Wayline in the background. Check battery settings if readings pause in Google Maps.<button class="link" data-settings="app">Open app settings</button></div>':''}
 ${isTrip&&state.baseline?'<div class="note" id="learning"></div><button id="forget" class="link">Reset this car’s history</button>':''}
 ${isTrip?'<button class="link" id="reconnect">BMW iDrive · live readings</button>':''}
 <b id="meter"></b>
 <button class="secondary" data-charge ${batteryPending()?'hidden':''}>Charge status</button>
 <form id="batteryForm">${fields(state,isTrip)}
 <div class="note">${isTrip?'Battery readings come from the paired BMW head unit. ':'Demo mode. '}The reserve is the minimum charge you want at arrival. The arrival estimate includes charging stops you’ve accepted.</div>

 <button class="primary">Apply settings</button></form>
 <button class="secondary" id="change">${isTrip?'Change destination':'Plan a trip'}</button>
 <button class="link" id="end">${isTrip?'End trip':'Reset demo'}</button>`);
 updateBatteryForm();updateChargeUI(false);
 if($('reconnect'))$('reconnect').onclick=retryReader;
 if($('forget'))$('forget').onclick=()=>{
   if($('forget').dataset.armed){phone.resetTrim();back();return}
   $('forget').dataset.armed='1';$('forget').textContent='Tap again to erase this car’s history';
 };
 bindCapacity();
 $('batteryForm').onsubmit=e=>{
   e.preventDefault();let v=formValues();
   if(isTrip){save(v);phone.adjust(v.capacity,v.efficiency,v.soc,v.reserve,v.reserveUnit,v.reserveAmount,v.destinationPct,v.maxChargeKw,v.soh,v.targetMph,v.preferredTarget)}
   else Object.assign(state,v,{nominal:v.capacity,capacity:v.capacity*v.soh/100});
   back();render();if(isTrip&&state.review)reviewTrip();
 };
 $('change').onclick=plan;
 $('end').onclick=()=>{if(isTrip)phone.end();else{state=demo();skipped.clear();followCar();render()}back()};
}
function updateBatteryForm(){
 learning();
 if(!isTrip)return;
 $('carSource').textContent=carSource(state);
 // Only the simulator accepts manual charge. Clear the previous car value
 // immediately when the paired reading expires, even with settings open.
 const live=state.live&&!batteryPending();
 $('soc').value=live?state.soc.toFixed(1):'';
 $('soc').placeholder=live?'':'Waiting for iDrive';
 $('soc').disabled=true;
 document.querySelector('#sheet [data-charge]').hidden=!live&&!state.powerLive&&!state.packTemp;
}
function plan(mode){
 playing=false;render();clearTimeout(searchTimer);chosen=null;places=[];searchFor=null;originalQuery='';waitingTrip='';
 const initial=!isTrip;
 openSheet('plan',initial?'Wayline':'Change trip',`
 <div class="garage">
   <div class="vehicleArt"><img alt="" id="phoneCar" src="${phoneAsset('drawable','i3_studio.png')}"></div>
   <div class="vehicleName"><b>BMW i3</b><span id="carFeed"></span></div>
   <div id="carReading">
     <div id="pairHelp">Range and charge appear here.</div>
     <div id="carStats" hidden>
       <div id="carRange"><small>Range</small><span id="rangeNumber"></span><span id="rangeUnit"></span></div>
       <div id="carCharge"><svg viewBox="0 0 26 16" width="22" height="15" stroke="currentColor" fill="none" stroke-width="1.5" stroke-linecap="round" aria-hidden="true">
       <rect x="1" y="1.8" width="21.5" height="12.4" rx="2"/><path d="M25 6v4"/><path d="M13 3 8.5 9H12l-1.5 4.5L15 7.2h-3.4Z" fill="currentColor" stroke="none"/></svg>
       <span id="levelNumber"></span></div>
       <div class="levelTrack"><i id="levelFill"></i></div>
       <div id="airReading">${icon('thermometer',18)}<span id="airNumber" aria-label="Outside temperature"></span></div>
     </div>
   </div>
 </div>
 <input id="soc" type="hidden" disabled>
 <div class="quickLinks">
   <button type="button" id="openHeadUnit">${icon('monitor',26)}<span><b id="linkLabel">Pair Wayline</b><small id="linkSub">With iDrive</small></span>${icon('next',16)}</button>
   <button type="button" id="openOffline">${icon('atlas',25)}<span><b>Offline maps</b><small id="phoneMap"></small></span>${icon('next',16)}</button>
 </div>
 <p id="pairNote" hidden>Pair Wayline separately, even if the NBT Manager app is already paired.</p>
 <div class="planHeading"><h1>${initial?'Plan a trip':'New destination'}</h1><span>${icon('focus',15)} From phone GPS</span></div>
 <form id="find"><div class="row">${icon('pin',21)}<input class="grow" enterkeyhint="search" id="query" aria-label="Destination" type="search" required placeholder="Address or postcode">${phone?.voicePlace?'<button type="button" id="voicePlace" class="round" aria-label="Voice search"><svg viewBox="0 0 24 24" width="23" height="23" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round"><rect x="9" y="2" width="6" height="13" rx="3"/><path d="M5 11a7 7 0 0 0 14 0M12 18v4m-4 0h8"/></svg></button>':''}<button class="round" aria-label="Find destination">${icon('search',22)}</button></div></form>
 <div id="places" role="status" aria-live="polite"></div>
 <button id="homeMap" class="homeMap" type="button" data-atlas>${icon('plug',21)}<span>Find a charger</span><small>Open map</small>${icon('next',17)}</button>
 <section class="phonePanel navigatorPanel" aria-label="Trip settings">
 <button type="button" id="navSettings" aria-haspopup="dialog">
   ${icon('device',23)}<span>Phone navigation<b id="phoneNavigator"></b></span><small>Change</small>${icon('next',17)}
 </button>
 <div class="tripLink">${icon('monitor',20)}<div id="transferHint"></div></div>
 </section>
 <form id="start">
 <details class="tripOptions"><summary>${icon('settings',22)}<span>Route &amp; battery options</span>${icon('down',18)}</summary>
 <label class="optRow roadPreference"><input id="preferMajor" type="checkbox" ${(isTrip?state.preferMajor??prefs.preferMajor:prefs.preferMajor)?'checked':''}>
 <span>Prefer major roads<small>Favour motorways and main roads. Allow up to 10% extra time, capped at 15 min.</small></span></label>
 <label class="optRow"><input id="shuttle" type="checkbox" ${(isTrip?state.useShuttle??state.shuttle:prefs.shuttle??true)?'checked':''}>Use LeShuttle for Channel crossings</label>
 <button type="button" class="quickPrefs" data-crossing id="planBooking"><span></span>${icon('next',17)}</button>
 <button type="button" class="quickPrefs" id="carSettings"><span id="carSummary"></span>${icon('next',17)}</button>
 </details></form>
 <dialog id="preferences" aria-labelledby="prefTitle">
 <div class="prefBar"><button type="button" id="prefBack" aria-label="Back">${icon('next',21)}</button><h2 id="prefTitle">Settings</h2><button type="button" id="prefSave">Done</button></div>
 <div id="prefIndex"></div>
 <form id="prefForm" novalidate><div class="prefPage" id="savedPrefs" hidden></div>
 <div class="prefPage" id="trimPrefs" hidden></div>
 <div id="phoneNavPrefs" class="prefPage" hidden>
 <p>Choose which app gives directions when you start a new trip on this phone.</p>
 <div class="appChoices" role="group" aria-label="Navigation app">
 <button type="button" id="ownChoice">${icon('nav',25)}
 <span><b>Wayline</b><small>Follow the route and charging stops in Wayline with spoken directions.</small></span>${icon('check',20)}</button>
 <button type="button" id="mapsChoice">${icon('pin',25)}
 <span><b>Google Maps</b><small>Open Google Maps for directions. Wayline keeps track of your range and charging plan.</small></span>${icon('check',20)}</button>
 </div>
 <div class="tripLink">${icon('monitor',22)}<div>This setting only affects your phone. iDrive keeps its own navigation.</div></div>
 </div>
 <div id="navPrefs" class="prefPage" hidden>

 <div class="tiltControl">
 <div class="tiltHeader"><label for="cameraTilt">3D camera tilt</label><output id="tiltValue" for="cameraTilt"></output>
 <button type="button" id="tiltReset">Reset</button></div>
 <div class="tiltBody">
 <canvas id="tiltPreview" width="368" height="248" aria-hidden="true"></canvas>
 <div><input type="range" id="cameraTilt" min="${minTilt}" max="${maxTilt}" step="1" value="${cameraTilt}" aria-describedby="tiltHint">
 <div class="tiltEnds"><span>Flatter</span><span>Steeper</span></div></div>
 </div>
 <small id="tiltHint">Maximum tilt in Wayline. The camera levels out near turns.</small>
 </div>
 <label>Distance units<select id="unit"><option value="auto">Auto · UK miles / France km</option><option value="mi">Miles</option><option value="km">Kilometres</option></select></label>
 <label>Efficiency units<select id="efficiencyUnit">
 <option value="auto">Automatic · follow distance units</option>
 <option value="mi/kWh">Miles per kWh (mi/kWh)</option>
 <option value="Wh/mi">Watt-hours per mile (Wh/mi)</option>
 <option value="Wh/km">Watt-hours per km (Wh/km)</option>
 </select></label>
 <h3>Google Maps on this phone</h3>
 <button type="button" id="overlayChoice" class="row"><span class="grow"><b>Floating range card</b><small id="overlayHint"></small></span><span id="overlaySwitch"></span></button>
 <div id="overlayHelp" hidden><p>Allow Wayline to display over other apps. The card can appear over any app while the trip is active. Drag to move or tap × to hide it.</p>
 <button type="button" id="allowOverlay" class="link" data-settings="overlay">Open Android settings ${icon('next',16)}</button></div>
 <p>The floating card stays on your phone. Android Auto decides whether a separate battery widget fits beside Maps.</p>
 ${displayLink()}
 <h3>Speed limits</h3>
 <label class="optRow"><input id="limits" type="checkbox" ${prefs.limits!==false?'checked':''}>Show mapped speed limits</label>
 <p>Wayline sends short sections of your route to Valhalla to check UK and French limits. The green MAX uses your battery and the next charger or destination. It also appears on the widget when a shared route matches. Always follow road signs. Limits can change.</p>
 <button type="button" class="link" id="fixMap">Report a map error</button></div>
 <div class="prefPage" id="carOptions" hidden>
 <label>Car profile<input id="profile" maxlength="40" required value="${escapeText(prefs.profile||'My i3')}"></label>${fields(isTrip?state:prefs,false,true)}</div>
 ${extraFields()}
 <div id="moreSettings" class="prefPage" hidden>
 <div class="tomHeading"><strong>TomTom traffic</strong><span id="tomSaved"></span></div>
 <div id="usageMeter" aria-live="polite"></div>
 <label>API key<input id="tom" type="password" maxlength="512" spellcheck="false" autocapitalize="none" autocomplete="off" placeholder="Paste your API key"></label>
 <label class="optRow" id="tomRememberRow"><input id="tomRemember" type="checkbox">Remember on this phone</label>
 <p id="tomHint"></p>
 <button type="button" class="secondary" id="tomTest">Test key</button>
 <p id="tomStatus" role="status" aria-live="polite" hidden></p>
 <p class="sub">Tests access with one incident request for central London. No GPS needed.</p>
 <button type="button" class="link" id="tomForget" hidden>Remove saved key</button>
 <details><summary>How traffic checks work</summary>
 <p>Wayline checks every 5 minutes on clear motorways, every 2 on other roads or near junctions, and every minute for major delays. While parked or charging it checks every 10 minutes. Route comparisons can make extra checks.</p>
 <p>At 80% usage, regular checks slow to at most every 5 minutes. At the limit, incident requests pause until the next UTC month.</p>
 <p>This estimate counts attempts across all keys on this phone since tracking began, including failures and tests. Earlier usage and other devices are unknown. Flow tiles and charger searches are separate.</p></details>
 <details><summary>Data sharing &amp; charger availability</summary>
 <p>During a trip TomTom receives the route area and charger locations. Live charger availability requires separate API access. France also uses the IRVE feed.</p>
 <p>Android searches addresses. OSRM receives route and charger coordinates. OpenFreeMap supplies OpenStreetMap tiles. Open-Meteo receives elevation samples. When speed limits are enabled in Wayline, Valhalla receives sections of your route. Voice search uses your Android speech provider. If you opt in to BMW iDrive transfers, Wayline sends your route and energy settings to the car. Automatic transfers include your progress along the route.</p></details></div>
 </form></dialog><div class="startDock planDock"><div id="startError" role="alert"></div><div id="startSettings" hidden>${settingsButtons()}</div>
 <p id="departureHint" class="departureHint">Wayline will suggest charging stops if needed.</p><button form="start" id="startNav" class="primary">Plan route &amp; charging</button></div>`);
 $('overlay').classList.toggle('landing',initial);
 if(initial){
   $('close').innerHTML=icon('play',16)+'Demo';$('close').ariaLabel='Try the demo';
   document.querySelector('#modalHead h2').innerHTML=document.querySelector('.word').innerHTML;
 }
 initBooking();
 $('unit').value=prefs.unit||'auto';
 $('efficiencyUnit').value=(isTrip&&state.efficiencyUnit)||prefs.efficiencyUnit||'auto';
 const refresh=bindCapacity(),keys=['soh','capacity','maxChargeKw','preferredTarget','efficiency'];
 const drafts=new Map();
 let current=$('profile').value.trim().toLowerCase();
 $('profile').resetDrafts=()=>{
   drafts.clear();current=$('profile').value.trim().toLowerCase();refresh();
 };
 $('profile').onchange=()=>{
   const key=($('profile').value.trim()||'My i3').toLowerCase();
   if(key===current)return;
   drafts.set(current,Object.fromEntries(keys.map(id=>[id,$(id).value])));
   const values=drafts.get(key)??prefs.vehicles?.[key]??{capacity:37.9,soh:100,maxChargeKw:prefs.chargeLimits?.[key]??50,preferredTarget:80};
   for(const id of keys)$(id).value=values[id]??3.7;
   current=key;refresh();
 };
 if(isTrip&&mode==='settings'){
   const trip=state.tripId;
   $('profile').value=state.profile||prefs.profile||'My i3';
   $('profile').readOnly=true;
   setupNavigator();setupPreferences();
   const settings=$('preferences');
   settings.dataset.trip=trip;
   settings.onclose=()=>{
     if(modal!=='plan'||!isTrip||trip!==state.tripId||settings!==$('preferences'))return;
     back(true);
     if(state.review)reviewTrip();else tripMenu();
   };
   preferencePage();return;
 }
 setupCarLink();setupNavigator();setupPreferences();checkShared();
 if(isTrip&&state.review&&!$('query').value){
   chooseDestination({name:state.name,lat:state.lat,lon:state.lon});
 }
 $('query').oninput=clearDestination;
 if($('voicePlace'))$('voicePlace').onclick=()=>{if(!waitingTrip)phone.voicePlace()};
 $('startNav').onclick=e=>{
   if(chosen)return;
   e.preventDefault();
   if($('query').value.trim())$('find').requestSubmit();
   else focusDestination();
 };
 $('find').onsubmit=e=>{
   e.preventDefault();
   if(waitingTrip)return;
   const text=$('query').value.trim();
   if(!text){focusDestination();return}
   if(searchFor===text)return;
   clearDestination();originalQuery=searchFor=text;
   $('query').blur();$('places').textContent='Searching…';destinationAction();revealDestination();
   if(!phone){receive('searchError','Search requires the Android app.');return}
   searchTimer=setTimeout(()=>receive('searchError','Search timed out. Try again or enter coordinates.'),15000);
   phone.search(text);
 };
 destinationAction();
 $('start').addEventListener('invalid',e=>{const d=e.target.closest('details');if(d)d.open=true},true);
 $('start').onsubmit=submitTrip;
}
function receive(event,data){
 if(event==='speechPlace'||event==='speechError'){
   if(modal!=='plan'||waitingTrip||!$('query')||$('find').hidden)return;
   clearDestination();
   if(event==='speechError'){$('places').textContent=data;revealDestination();return}
   $('query').value=data;$('find').requestSubmit();return;
 }
 if(event==='crossingPreview'){$('bookingDialog')?.preview?.(JSON.parse(data));return}
 if(event==='trafficKey'){trafficResult(JSON.parse(data));return}
 if(mapEvent(event,data))return;
 if(extraEvent(event,data))return;
 if(event==='started'){
   if(!waitingTrip||data!==waitingTrip)return;
   resetFlow();$('tom').value='';followCar();
   clearTimeout(startWatch);
   startWatch=setTimeout(()=>{if(waitingTrip)startError('Trip did not start. Check precise location and notification permissions.')},12000);
   setTimeout(sync,100);return;
 }
 if(modal!=='plan')return;
 if(event==='error'){startError(data);return}
 if((event==='places'||event==='searchError')&&searchFor!==$('query').value.trim())return;
 if(event==='searchError'){
   clearTimeout(searchTimer);searchFor=null;
   $('places').textContent=data;destinationAction();revealDestination();return;
 }
 if(event==='places'){
   const matches=JSON.parse(data).map(p=>({...p,name:p.name?.trim()||p.lat+', '+p.lon}));
   showDestinations(matches);return;
 }
}
function openBatteryCard(){
 if(isTrip&&!state.review)return openTrend();
 car();
}
$('car').onclick=openBatteryCard;
mapReady=true;
sync();render();
if(phone&&!isTrip){
 plan();
 waitingTrip=phone.resumeTrip?.()||'';
 if(waitingTrip){$('startNav').disabled=true;$('startNav').textContent='Resuming trip…'}
 else checkParkedCharge();
}
openMapShortcut();
setInterval(()=>{sync();if(modal==='plan'&&!document.hidden)checkParkedCharge()},1000);
// Show the opening bends at road speed, then accelerate the long motorway demo.
setInterval(()=>step(state.progress<.45 ? .006 : state.progress<2 ? .035 : .27),450);
setInterval(()=>{if(!playing&&!holdingControl)render()},60000);
