// Phone setup and the live projection indicator are independent of route progress.
let projection=-1,deviceAddress='',deviceName='',useBle=true,scanning=false,scanClock=0;
let waitingTrip='',startWatch=0;
const foundDevices=new Map();
let refreshCount=null;
let adapterTransport='auto',monitor=null,monitorClock=0,monitorSequence=0;
function projectedText(){
 return projection===3?'Wayline Auto on car screen':projection===2?'Android Auto connected':projection===1?'Car display':projection===0?'Android Auto disconnected':'Android Auto status unknown';
}
function checkProjection(){
 if(!phone)return;
 projection=phone.projection?.()??-1;
 const linked=projection>=2;
 if($('projection')){
   $('projection').textContent=projectedText();
   $('projection').classList.toggle('ok',linked);
 }
 if($('screenInfo'))$('screenInfo').textContent=projection===3?'Wayline can show the route, next turn and battery on the car display.':
   projection===2?'Open Wayline Auto on the car display for guidance and charging stops.':
   'Use the Android Auto desktop head unit or install through Google Play testing to see Wayline on a supported car display.';
 if($('tripScreen'))$('tripScreen').textContent=projection===3?'On car screen':linked?'Auto linked':'On phone';
}
function screenPanel(){
 return `<div class="screenPanel"><div class="row"><strong>Phone navigation</strong><span id="projection"></span></div><p id="screenInfo"></p></div>`;
}
function settingsButtons(){
 return '<div class="helpLinks"><button type="button" class="link" data-settings="app">Permissions</button><button type="button" class="link" data-settings="location">Location</button></div>';
}
document.addEventListener('click',e=>{
 const b=e.target.closest('[data-settings]');
 if(b&&phone)phone.settings?.(b.dataset.settings);
});
function stopDiscovery(){monitor=null}
function scanStatus(){}
function tripTransferHint(){
 if(!phone?.carPaired?.())return ' Pair Wayline separately, even if the NBT Manager app is already paired.';
 return phone.sendsTrips?.()?' Routes go to iDrive automatically when GPS is ready.':
   ' Start a trip, then tap Trip → Send to iDrive.';
}
function checkParkedCharge(){
 const label=$('carFeed');
 if(!label)return;
 const paired=!!phone?.carPaired?.();
 const on=paired&&!!phone?.carReadings?.();
 let car=null;
 if(on){
   try{car=JSON.parse(phone.huDashboard?.()||'null')}catch{}
   if(!Number.isFinite(car?.soc)||car.soc<0||car.soc>100)car=null;
 }
 const set=(id,value)=>{const el=$(id);if(el.textContent!==value)el.textContent=value};
 set('carFeed',car?'Live':on?'Waiting':paired?'Paired':'Not paired');
 label.classList.toggle('live',!!car);
 $('pairNote').hidden=paired;
 set('linkLabel',paired?'Car link':'Pair Wayline');
 set('linkSub',car?'Car readings':paired?'Connection':'With iDrive');
 $('pairHelp').hidden=!!car;
 $('carStats').hidden=!car;
 const metric=prefs.unit==='km'||(prefs.unit!=='mi'&&isTrip&&state.metric);
 const range=Number.isFinite(car?.rangeKm)&&car.rangeKm>=0;
 const air=Number.isFinite(car?.outside);
 $('carRange').hidden=!range;
 $('airReading').hidden=!air;
 set('rangeNumber',range?String(Math.round(car.rangeKm/(metric?1:1.609344))):'');
 $('rangeNumber').classList.toggle('long',$('rangeNumber').textContent.length>2);
 set('rangeUnit',range?(metric?'km':'mi'):'');
 set('airNumber',air?Number(car.outside.toFixed(1))+' °C':'');
 set('levelNumber',car?Number(car.soc.toFixed(1))+'%':'');
 const fill=$('levelFill');
 fill.style.width=(car?car.soc:0)+'%';
 $('carStats').dataset.level=car&&car.soc<=10?'low':car&&car.soc<=30?'reserve':'normal';
 set('pairHelp',car?'':!paired?'Range and charge appear here.':!on?
   'Open Car link to turn on car readings.':
   /CDS/.test(phone?.huStatus?.()||'')?'Check the battery level in Car link.':
   'Check the network and Send car data on iDrive.');
 set('phoneMap',phone?.phoneMap?.()||'UK overview');
 set('transferHint',tripTransferHint().trim());
}
function setupAdapter(){
 checkParkedCharge();
 $('openHeadUnit').onclick=()=>phone?.nbtLink?.();
 $('openOffline').onclick=()=>phone?.nbtMaps?phone.nbtMaps():phone?.nbtLink?.();
}
function startError(text){
 clearTimeout(startWatch);waitingTrip='';
 if(!$('startNav'))return;
 destinationAction();
 $('startError').textContent=text;
 $('startSettings').hidden=!/permission|location/i.test(text);
}
function submitTrip(event){
 event.preventDefault();
 if(!phone){startError('Open Wayline on Android to start navigation.');return}
 if(waitingTrip)return;
 if(!chosen){if(places.length)revealDestination();else $('startNav').click();return}
 stopDiscovery();
 const v={...formValues(),...extraOptions(),profile:$('profile').value.trim()||'My i3',unit:$('unit').value,efficiencyUnit:$('efficiencyUnit').value,headUnit:true,maps:mapsMode,card:wantCard};
 delete v.soc;
 v.preferMajor=$('preferMajor').checked;
 v.shuttle=$('shuttle').checked;v.savedSites=Object.keys(prefs.starred||{});
 v.limits=$('limits').checked;
 save(v);
 waitingTrip=String(Date.now());
 $('startError').textContent='';$('startNav').disabled=true;$('startNav').textContent='Planning route…';
 phone.begin(JSON.stringify({...chosen,...v,booking:v.shuttle?$('planBooking').booking:null,appearance:cardOptions(),tripId:waitingTrip,review:true,shuttle:$('shuttle').checked,floating:wantCard,cardWanted:wantCard,...trafficTrip()}));
}
let mapsMode=false,wantCard=false;
const cardAllowed=()=>!!phone?.canFloat?.();
function overlayStatus(){
 if(modal!=='plan'||!$('overlaySwitch'))return;
 const on=wantCard&&cardAllowed();
 $('overlaySwitch').textContent=on?'On':wantCard?'Cancel':'Off';
 $('overlayChoice').setAttribute('aria-pressed',String(on));
 $('overlayHint').textContent=on?'Phone screen only. Drag to move or tap for chargers.':wantCard?'Allow the overlay on the phone':'Range in the trip notification';
 $('overlayHelp').hidden=!wantCard||on;
}
function setupNavigator(){
 $('fixMap').onclick=()=>phone.fixMap();
 // Older versions saved card=false by default, even when starting in Wayline.
 wantCard=isTrip&&typeof state.floating==='boolean'?state.floating:!!prefs.card||(!prefs.cardDisabled&&cardAllowed());
 $('overlayChoice').onclick=()=>{wantCard=!wantCard;prefs.cardDisabled=!wantCard;overlayStatus()};
 function choose(maps){
   $('mapsChoice').setAttribute('aria-pressed',String(maps));
   $('ownChoice').setAttribute('aria-pressed',String(!maps));
 }
 $('mapsChoice').onclick=()=>choose(true);
 $('ownChoice').onclick=()=>choose(false);
 applyPhoneNavigator(prefs.maps===true);
 overlayStatus();
}
function applyPhoneNavigator(maps){
 mapsMode=maps;
 $('phoneNavigator').textContent=maps?'Google Maps':'Wayline';
 $('mapsChoice').setAttribute('aria-pressed',String(maps));
 $('ownChoice').setAttribute('aria-pressed',String(!maps));
}
function returnToMaps(){
 if(!isTrip)return;
 if(state.mapsPending||!state.external){showPlan();return}
 phone.returnMaps(state.tripId);
}
function openMaps(){
 if(!isTrip)return;
 if(state.mapsPending){phone.updateMaps(state.tripId,state.routeVersion);return}
 back();navigate(state);
}
function batteryPending(){
 return isTrip&&state.batteryKnown===false;
}
let pausedReader=phone?.obdPaused?.()||false;
function obdPaused(){return isTrip?state.obdPaused??pausedReader:pausedReader}
function obdControl(){return ''}
function refreshObdButtons(){}
function recalcControl(){
 if(!isTrip||state.routeReview)return '';
 const pending=state.editToken?.startsWith('recalc-');
 const busy=pending&&state.editing,retry=state.routeFailed&&!state.valid;
 const message=busy?'Checking roads, chargers and reserve…':retry?'Retry from your latest position.':pending&&state.editError?state.editError:
   batteryPending()?'Wait for the head unit’s battery reading.':!state.valid?'Waiting for a current route and GPS.':
   state.loadingTerrain?'Checking elevation…':pending?'Route recalculated. Check the updated plan.':
   'Keeps chosen stops. Automatic stops may change.';
 return `<div class="recalcControl"><button type="button" data-recalc
   ${!busy&&(state.editing||!retry&&(!state.valid||state.loadingTerrain||batteryPending()))?'disabled':''}>
   ${icon('route',20)} ${busy?'Cancel recalculation':retry?'Retry route &amp; chargers':'Recalculate route &amp; chargers'}</button>
   <small role="status" ${modal==='trip'&&message.startsWith('Keeps chosen')?'hidden':''}>${escapeText(message)}</small></div>`;
}
document.addEventListener('click',event=>{
 const b=event.target.closest('[data-recalc]');
 if(!b||!isTrip||b.disabled)return;
 if(state.editing){
   if(state.editToken?.startsWith('recalc-'))phone.cancelEdit(state.editToken);
   return;
 }
 if(state.routeFailed&&!state.valid){phone.retry();return}
 b.disabled=true;
 phone.recalculate(state.tripId,state.routeVersion,'recalc-'+Date.now());
 if(!state.review&&modal!=='itinerary')showPlan();
});
function refreshRecalc(){
 if($('tripFallbacks'))panelHTML($('tripFallbacks'),state.fallbacks?fallbackLabel():'');
 const slot=$('tripRecalc');
 if(!slot)return;
 const html=recalcControl();
 if(slot.lastHtml!==html){slot.innerHTML=html;slot.lastHtml=html}
}
function updateTripOptions(){
 if(modal!=='trip')return;
 const s=state;
 const crossing=$('tripCrossing'),html=crossingCard(s);
 if(crossing&&crossing.lastHtml!==html){crossing.innerHTML=html;crossing.lastHtml=html}
 const maps=s.maps||s.external;
 $('guideState').textContent=s.external?'Google Maps is guiding':s.maps?'Google Maps selected':!s.valid?s.status:!s.voiceReady?'Wayline · Voice unavailable':s.muted?'Wayline · Muted':'Wayline · Voice on';
 $('tripGuidance').classList.toggle('usingMaps',!!maps);
 $('tripNavLabel').textContent=maps?'Use Wayline directions':s.muted?'Unmute Wayline':'Back to navigation';
 $('tripMapLabel').textContent=s.mapsPending?'Update Google Maps':s.external?'Resend route to Maps':s.via?activePlan()?.rows.length>3?'Maps to next stop':'Google Maps via stops':'Open Google Maps';
 $('tripFloatLabel').textContent=s.floating&&cardAllowed()?'Hide floating card':cardAllowed()?'Show floating card':'Allow floating card';
 $('tripDestination').textContent=s.name||'Current trip';
 $('tripOverview').hidden=!s.valid;
 $('tripOverview').parentElement.classList.toggle('noRoad',!s.valid);
 $('floatNote').textContent=!cardAllowed()?'Phone only. Allow Display over other apps to see range over Maps.':
   s.floating?'Tap × to hide the card until you return to Maps from Wayline.':'Floating card off. Range stays in the trip notification.';
 checkProjection();
}
function tripMenu(){
 if(!isTrip)return;
 openSheet('trip','Trip controls',`<div class="tripHub">
 <div class="tripHeading">${icon('pin',19)}<b id="tripDestination"></b></div>
 <div class="tripShortcuts">
 <button id="tripOverview" data-overview aria-label="Route overview">${icon('atlas',25)}Overview</button>
 <button data-plan>${icon('plug',25)}Charge plan</button>
 <button data-trend aria-label="Route energy and history">${icon('live',25)}Route energy</button>
 </div>
 <div id="tripCrossing"></div>
 <div class="tripGroup">
 <button id="tripChargers" data-browse>${icon('plug',20)} Chargers ahead <span id="tripFallbacks"></span>${icon('next')}</button>
 <div id="tripRecalc"></div>
 <button id="tripChange">${icon('edit',20)} Change destination ${icon('next')}</button></div>
 <div class="tripSection">Car</div>
 <div class="tripGroup">
 ${obdControl()}
 ${phone?.nbtTrip?'<button id="tripSend">'+icon('arrow',20)+' Send to iDrive '+icon('next')+'</button>':''}
 <button id="tripBattery">${icon('car',20)} Battery &amp; iDrive ${icon('next')}</button>
 </div>
 <div class="tripSection">Guidance <span id="guideState"></span></div>
 <div class="tripGroup" id="tripGuidance">
 <button id="handoff">${icon('share',20)}<span id="tripMapLabel"></span></button>
 <button id="resumeGuide">${icon('nav',20)}<span id="tripNavLabel"></span></button>
 </div>
 <div class="tripSection">Google Maps overlay</div>
 <div class="tripGroup">
 <button id="floatNow">${icon('focus',20)}<span id="tripFloatLabel"></span></button>
 ${displayLink(true)}</div>
 <p id="floatNote"></p>
 <details><summary>Android Auto</summary>${screenPanel()}</details>
 <button class="endTrip" id="tripEnd">End trip</button></div>`);
 tripSettingsButton();
 $('floatNow').onclick=()=>{
   const enable=!cardAllowed()||!state.floating;
   phone.floating?.(enable);
   if(!cardAllowed())phone.settings?.('overlay');
 };
 $('resumeGuide').onclick=()=>{if(state.muted||state.external||state.maps)phone.mute(false);followCar();back();render()};
 $('handoff').onclick=openMaps;
 if($('tripSend'))$('tripSend').onclick=()=>phone.nbtTrip();
 $('tripBattery').onclick=car;$('tripChange').onclick=plan;
 $('tripEnd').onclick=()=>{phone.end();back()};
 refreshRecalc();
 updateTripOptions();
}
function liveActions(s){
 if(s.review)return previewControls(s);
 const review=s.valid&&!batteryPending()&&(s.plan?.rows.length?(!s.plan.active||!s.plan.possible):!directSafe());
 const maps=s.maps||s.external;
 const charging=chargeMode(s),unavailable=!s.valid&&!maps&&!charging;
 const locate=unavailable&&(!s.here||/GPS|location/i.test(s.status));
 const title=unavailable?(locate?'Location settings':'Retry route'):charging?'Charge status':review?'Review charge plan':s.mapsPending?'Update Google Maps':maps?s.external?'Return to Maps':s.via?'Maps via stops':'Open Maps':mapAction();
 panelHTML($('actions'),`<button id="tripMenu"><b>Trip ${icon('down',14)}</b><small>${maps?'Google Maps':'Wayline'}</small></button><button id="go" class="primary">${icon(unavailable?'focus':charging||review?'bolt':maps?'nav':following()?'fit':'nav',19)} ${title}</button><button id="openCarFeed" class="round" aria-label="BMW iDrive readings">${icon('car',23)}</button>`);
 $('go').dataset.toggle=String(!maps&&!charging&&!review&&!unavailable);
 $('go').classList.toggle('review',review);
 $('tripMenu').onclick=tripMenu;
 $('go').onclick=()=>{
     if(locate)phone.settings?.('location');
   else if(unavailable)phone.retry();
   else if(charging)openCharge();
   else if(review)showPlan();
   else if(s.mapsPending)openMaps();
   else if(s.external&&phone.returnMaps)returnToMaps();
   else if(maps)openMaps();
   else toggleMapView();
 };
 updateTripOptions();
}
function retryReader(){phone?.nbtLink?.()}
setInterval(()=>{overlayStatus();updateTripOptions()},2000);
