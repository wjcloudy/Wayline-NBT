const direct=s=>batteryPending()?NaN:s.directPct??arrival(s.distance);
const reserveLabel=()=>state.reserveUnit&&state.reserveUnit!=='pct'?state.reserveAmount+' '+state.reserveUnit:state.reserve+'%';
function efficiencyText(milesPerKwh,choice,instant=false){
 if(!(milesPerKwh>0)||!Number.isFinite(milesPerKwh))return '—';
 if(choice==='Wh/km')return Math.round(1000/(1.609344*milesPerKwh))+' Wh/km';
 if(choice==='Wh/mi')return Math.round(1000/milesPerKwh)+' Wh/mi';
 return milesPerKwh.toFixed(instant?1:2)+' mi/kWh';
}
function efficiencyChoice(){
 return (isTrip&&state.efficiencyUnit)||prefs.efficiencyUnit||'auto';
}
function instantEfficiency(kw,kph,metric,choice){
 if(choice==='mi/kWh'&&kw>=-.05)return '';
 if(Math.abs(kw)<.001)return '0 Wh/'+(choice==='Wh/km'||choice==='auto'&&metric?'km':'mi');
 return efficiencyText(kph/1.609344/Math.abs(kw),choice==='auto'?(metric?'Wh/km':'Wh/mi'):choice,true);
}
function meter(){
 const s=state;
 if(heldCharge(s))return heldCharge(s).toFixed(1)+' kW · last';
 if(!s.live||!Number.isFinite(s.kw))return '';
 const power=Math.abs(s.kw).toFixed(1)+' kW';
 if(s.kw>.05)return 'In '+power;
 if(!s.speedFresh||!Number.isFinite(s.speed)||s.speed<8)return power;
 const rolling=Number.isFinite(s.rollingWhKm)?s.rollingWhKm:-s.kw*1000/s.speed;
 const usage=rolling>1?instantEfficiency(-rolling*s.speed/1000,s.speed,s.metric,efficiencyChoice()):'';
 return usage?power+' · '+usage:power;
}
function demoBackups(){
 const candidates=visibleStops().filter(s=>reachesNow(s)&&s.free!==0);
 const rows=activePlan()?.rows||[];
 const primary=rows[0]||candidates[0];
 if(!primary)return null;
 const alternatives=[...candidates,...rows.slice(1)].filter(s=>s.distance!==primary.distance&&reachesNow(s)&&s.free!==0);
 const earlier=alternatives.filter(s=>s.distance<primary.distance),later=alternatives.filter(s=>s.distance>primary.distance);
 const free=sites=>sites.filter(s=>s.free>0).length;
 return {primary,alternatives,before:earlier.length,beforeOpen:free(earlier),open:free(later),unknown:later.length-free(later)};
}
function fallbackCounts(b){
 const before=b.before||0,after=b.open+(b.unknown||0),free=b.open+(b.beforeOpen||0);
 return {before,after,free,total:before+after,unknown:before+after-free};
}
function fallbackLabel(){
 const b=state.fallbacks;
 if(!state.valid||!b)return state.valid&&!batteryPending()&&!directSafe()&&!state.searching?'<span class="amber">0 fallbacks</span>':'Chargers';
 const {before,after,total}=fallbackCounts(b);
 const detail=total&&onwardSite()?`<small>${before} before · ${after} after</small>`:'';
 return `<span class="backupCount ${total?'':'amber'}">${total} fallback${total===1?'':'s'}${detail}</span>`;
}
function fallbackAccess(b){
 if(!b)return '';
 const {total,free,unknown}=fallbackCounts(b);
 return `, ${total} in reach, ${free} reporting free, ${unknown} unknown`;
}
function fallbackPosition(s){
 const b=state.fallbacks;
 if(!b||!s.id||!b.alternatives.some(t=>t.id===s.id))return 'Alternative';
 return (s.along??s.distance)<=(b.primary.along??b.primary.distance)+.05?'Before stop':'After stop';
}
function backupPanel(){
 const b=state.fallbacks;
 if(!b||!state.valid)return '';
 const {before,after,free,unknown}=fallbackCounts(b);
 const head=escapeText(b.primary.name);
 const info=b.alternatives.map(s=>`<div class="row altSite">${networkTile(s)}<div class="grow">${siteTitle(s)}${siteLine(s)}</div><span>${dist(s.distance)}<br>${pct(direct(s))}</span></div>`).join('');
 return `<div class="note"><strong>${before} before · ${after} after ${head}</strong><p>${free} reporting free · ${unknown} with unknown availability. Reachable on your current battery with ${reserveLabel()} in reserve. Sites reporting full are excluded. Check access and availability.</p>${info||'No other reachable site found.'}</div>`;
}
let lastCharger='',chargePreset=0,rated='';
// Arrival at an itinerary stop and power flowing into the car are independent.
function chargeMode(s){return !!(s.chargingNow||s.chargeStats?.session)}
function chargeKey(s){
 const session=s.chargeStats?.session;
 if(session)return s.tripId+'|power|'+session;
 if(s.chargingNow&&s.plan?.rows[0]?.id)return s.tripId+'|stop|'+s.plan.rows[0].id;
 return '';
}
let closeChargeOnDeparture=false;
function openCharge(){
 if(batteryPending()&&!state.powerLive&&!state.packTemp)return car();
 closeChargeOnDeparture=isTrip&&state.speed<3.6;
 const id=chargeKey(state);
 if(id&&id!==lastCharger){lastCharger=id;rated='';chargePreset=0}
 playing=false;
 if(!isTrip)render();
 openSheet('charge','Charge status',`${!isTrip?'<label>Simulate charging · battery level<input id="demoCharge" type="range" min="0" max="100" step="1" value="'+Math.round(state.soc)+'"></label>':''}
 <div id="chargeBody"></div>
 ${obdControl()}
 <label>Estimated net rate without a live reading<select id="chargePower">
 <option value="0">Automatic estimate</option><option value="3.5">3.5 kW</option><option value="6.5">6.5 kW</option><option value="10">10 kW</option><option value="20">20 kW</option><option value="30">30 kW</option><option value="42">42 kW</option></select></label>
 <button id="updateBattery" class="secondary">Update battery level</button>
 <button class="link" data-plan>Review charge plan</button>
 <p>Times start when power flows. Allow for temperature and taper. Verify the battery and port status before leaving.</p>`);
 if($('demoCharge'))$('demoCharge').oninput=()=>{state.soc=+$('demoCharge').value;render()};
 $('chargePower').value=String(chargePreset);
 $('chargePower').onchange=()=>{chargePreset=+$('chargePower').value;drawCharge()};
 $('updateBattery').onclick=car;
 drawCharge();
}
function carLimit(s=state){
 return Number.isFinite(s.maxChargeKw)&&s.maxChargeKw>=1?Math.min(50,s.maxChargeKw):50;
}
function siteLimit(s){
 const rated=parseFloat(String(s?.power||'').replace(',','.'));
 return Math.min(carLimit(),rated>0?rated:35);
}
function chargeCurve(soc){
 return soc<=85?50:soc<=90?50-(soc-85)*4.2:soc<=95?29-(soc-90)*2.6:Math.max(5,16-(soc-95)*2.2);
}
// Keep in step with Itinerary.chargeHours, including fractional SOC and
// a net power limit crossing the taper part-way through a segment.
function chargeHours(from,to,capacity,kw){
 let hours=0;
 for(let x=from;x<to;){
   const end=Math.min(to,x<85?85:x<90?90:x<95?95:to);
   const energy=(end-x)*capacity/100;
   const startKw=.95*chargeCurve(x),endKw=.95*chargeCurve(end);
   if(kw<=endKw||startKw===endKw)hours+=energy/Math.min(kw,endKw);
   else{
     const peak=Math.min(kw,startKw);
     const capped=(startKw-peak)/peak;
     const taper=Math.log1p((peak-endKw)/endKw);
     hours+=energy*(capped+taper)/(startKw-endKw);
   }
   x=end;
 }
 return hours;
}
function chargeMinutes(from,to,kw,capacity=state.capacity,limitKw=carLimit()){
 kw=Math.min(kw,limitKw);
 if(to<=from)return 0;
 if(!(kw>0)||to>100)return Infinity;
 return Math.ceil(chargeHours(from,to,capacity,kw)*60);
}
function readyTime(minutes){
 return new Date(Date.now()+minutes*60000).toLocaleTimeString('en-GB',{hour:'2-digit',minute:'2-digit'});
}
// Keep in sync with ChargeTrace.Axis for the Maps overlay. Derive ranges
// from retained readings so archived sessions also get the current scaling.
function chargeAxis(samples,temperature=false){
 const values=samples.map(p=>p[1]),min=Math.min(...values),max=Math.max(...values);
 const spread=max-min,span=Math.max(spread,temperature?1:max<10?.6:2);
 const pad=Math.max(span*.08,(span-spread)/2);
 const step=span<=3?.2:span<=12?1:span<=25?2:5;
 const bottom=Math.floor((min-pad)/step+1e-8)*step;
 const low=temperature?bottom:Math.max(0,bottom);
 const high=Math.ceil(Math.max(max+pad,low+span)/step-1e-8)*step;
 return [low,high].map(n=>Math.round(n*10)/10);
}
function powerGraph(points,thermal){
 if(!points?.length)return '';
 const temps=thermal?.points||[],dual=temps.length>0;
 const first=points[0][0],end=Math.max(points.at(-1)[0],temps.at(-1)?.[0]??first);
 const span=Math.max(1,end-first),peak=Math.max(...points.map(p=>p[1]));
 const power=chargeAxis(points),temperature=dual?chargeAxis(temps,true):null;
 const x=t=>(3+294*(t-first)/span).toFixed(1);
 function series(samples,low,high,isTemp){
   const y=v=>(66-62*(v-low)/(high-low)).toFixed(1);
   const path=samples.map(([time,value,gap],i)=>{
     const split=!i||(isTemp?gap:time-samples[i-1][0]>Math.max(15000,3*span/samples.length));
     return (split?'M':'L')+x(time)+' '+y(value);
   }).join(' ');
   const [time,value]=samples.at(-1);
   return `<g class="${isTemp?'tempLine':'powerLine'}"><path d="${path}" stroke="currentColor" stroke-width="2.5" fill="none" stroke-linejoin="round" stroke-linecap="round" ${isTemp?'stroke-dasharray="5 5"':''}/>
    <circle cx="${x(time)}" cy="${y(value)}" r="3" fill="currentColor"/></g>`;
 }
 const minutes=Math.floor(span/60000);
 const title='Charge rate in kW'+(dual?' and average battery temperature in °C':'')+' over time';
 const axis=(low,high,unit,cls)=>`<div class="graphAxis ${cls}"><b>${high}${unit}</b><span>${Math.round((high+low)*5)/10}</span><span>${low}</span></div>`;
 return `<div class="powerGraph">
  <div class="plotArea">${axis(...power,' kW','powerLine')}
   <svg viewBox="0 0 300 70" preserveAspectRatio="none" role="img" aria-label="${title}">
    <path d="M3 66H297 M3 35H297 M3 4H297" stroke="currentColor" opacity=".2" fill="none"/>
    ${series(points,...power,false)}
    ${dual?series(temps,...temperature,true):''}</svg>
   ${dual?axis(...temperature,'°C','tempLine'):''}</div>
  <div class="graphLegend"><span class="powerLine">Peak ${peak.toFixed(1)} kW</span>${dual?'<span class="tempLine">Battery °C</span>':''}<span>${minutes?duration(minutes):'First minute'}</span></div></div>`;
}
function batteryPowerCard(data,soc,points,temp,thermal,car=data){
 const valid=Number.isFinite(data?.kw),kw=valid?data.kw:0;
 const measured=temp&&[temp.min,temp.avg,temp.max].every(Number.isFinite);
 const label=!valid?'Waiting for power':kw>=.05?'Into battery':kw<=-.05?'From battery':'Battery idle';
 const details=valid&&Number.isFinite(data.volts)&&Number.isFinite(data.amps)?
   `<span>${data.volts.toFixed(1)} V</span><span>${data.amps.toFixed(1)} A</span>`:'';
 return `<div class="packPower">
   <div><span>${icon('bolt',17)} ${label}</span>${soc===undefined?'':`<b data-charge-soc>${Number.isFinite(soc)?soc.toFixed(1)+'%':'— %'}</b>`}</div>
   <div class="packValues">
     <strong><span data-charge-kw>${valid?Math.abs(kw).toFixed(1):'—'}</span> <small>kW</small></strong>
     <div class="packTemp">Battery temp
       <b>${measured?temp.avg.toFixed(1)+' °C':'—'}</b>
       ${measured?`<span>Low ${temp.min.toFixed(1)} · High ${temp.max.toFixed(1)}</span>`:''}
     </div>
   </div>
   <div><span>${data?.last?'Last reading · waiting for update':valid?'Live iDrive':'No fresh reading'}</span>${details}</div>
   ${Number.isFinite(car?.deltaMv)||Number.isFinite(car?.outsideTemp)?`<div class="packFacts">
     <span>Cell spread <b>${Number.isFinite(car.deltaMv)?Math.round(car.deltaMv)+' mV':'—'}</b></span>
     <span>Outside <b>${Number.isFinite(car.outsideTemp)?car.outsideTemp.toFixed(1)+' °C':'—'}</b></span>
   </div>`:''}
   ${powerGraph(points,thermal)}
 </div>`;
}
// Arrival and the session grace period can both outlast actual charge input.
function heldCharge(s){
 return isTrip&&!s.review&&!s.obdPaused&&s.speed<3.6&&s.chargeStats?.lastKw>0?s.chargeStats.lastKw:0;
}
function receivingCharge(s){
 return !!(isTrip&&!s.review&&!s.obdPaused&&s.speed<3.6&&s.chargeStats?.receiving&&
   s.powerLive&&Number.isFinite(s.kw)&&s.kw>=.3);
}
function chargeScale(){
 return `<div class="chargeScale" aria-hidden="true">
   <div class="track"><span class="left"></span><i hidden></i></div>
   <div class="chargeTicks">${[0,20,40,60,80,100].map(n=>`<span style="left:${n}%">${n}%</span>`).join('')}</div>
 </div>`;
}
// Display only. The service integrates signed pack power between meter
// samples. Project just the remaining fraction from the latest snapshot.
function projectedSoc(p,capacity,target,now=Date.now()){
 if(!p||!(capacity>0)||!(p.soc>=0&&p.soc<=100))return null;
 const age=now-p.at;
 if(!(age>=0 && age<p.remaining))return null;
 const ceiling=target>p.soc&&target<=100?target:100;
 const value=p.soc+(p.kwh+p.kw*age/3600000)*100/capacity;
 return Number.isFinite(value)?Math.max(0,Math.min(Math.max(p.soc,ceiling-.1),value)):null;
}
// BMW reports tenths. A repeated sample resets the energy integral, but it
// shouldn't undo a tenth we just displayed. Keep this out of routing and ETA.
const tripLevel={},monitorLevel={};
function chargingLevel(track,key,raw,estimate,target,now=performance.now()){
 const next=estimate??raw;
 if(!key||!Number.isFinite(raw)){track.key=null;return next}
 const dt=now-track.at;
 const continuous=key===track.key&&dt>=0&&dt<12000&&Math.abs(raw-track.raw)<.6;
 if(!continuous||raw>track.raw)track.rise=now;
 const limit=target>raw&&target<=100?Math.max(raw,target-.1):100;
 const plateau=now-track.rise>=12000;
 let value=plateau?raw:Math.max(raw,next);
 if(continuous&&!(raw>=target&&target>track.value)){
   if(!plateau&&track.value-raw<=.21)value=Math.max(track.value,value);
   // Time-based so the dashboard and the open charging sheet can share a track.
   const step=dt*.00015;
   value=Math.max(track.value-step,Math.min(track.value+step,value));
   if(raw-track.value<=.101)value=Math.max(raw,value);
 }
 value=Math.min(limit,raw+.2,value);
 Object.assign(track,{key,raw,at:now,value});
 return value;
}
function tripLevelKey(s){
 return (receivingCharge(s)||heldCharge(s))?chargeKey(s):'';
}
let dashboardClock;
function dashboardLevel(s){
 clearTimeout(dashboardClock);
 const el=$('car').querySelector('b');
 if(!el||!isTrip||s.obdPaused){tripLevel.key=null;return}
 const p=s.powerLive&&!heldCharge(s)?s.projection:null;
 function update(){
   if(s!==state||!el.isConnected||document.hidden)return;
   const value=projectedSoc(p,s.capacity,s.chargeStats?.target);
   const text=chargingLevel(tripLevel,tripLevelKey(s),s.soc,value,s.chargeStats?.target).toFixed(1)+'%';
   if(el.textContent!==text)el.textContent=text;
   if(value!=null||tripLevel.key&&tripLevel.value!==s.soc)dashboardClock=setTimeout(update,180);
 }
 update();
}
function updateChargeScale(scale,soc,target,active,kw,session,projection,capacity,held=0){
 const fill=scale.querySelector('.left'),marker=scale.querySelector('i');
 scale.hidden=!Number.isFinite(soc);
 marker.hidden=!(target>0&&target<=100);
 if(!marker.hidden)marker.style.left=target+'%';
 clearTimeout(scale.clock);
 const root=scale.closest('#chargeBody,#batteryMonitor');
 const level=root.querySelector('[data-charge-soc]'),power=root.querySelector('[data-charge-kw]');
 const trip=root.id==='chargeBody',track=trip?tripLevel:monitorLevel;
 const key=trip?tripLevelKey(state):(kw>=.3||held?session:'');
 if(scale.hidden){track.key=null;scale.reading=null;fill.classList.remove('receiving');return}
 const last=scale.reading,stamp=performance.now();
 const smooth=active&&!reduceMotion.matches&&last&&session===last.session&&stamp-last.start<6000&&
   Math.abs(kw-last.to)<=10;
 const reading=scale.reading=!active?null:smooth&&kw===last.to?last:
   {from:smooth?last.value:kw,to:kw,start:stamp,session};
 function paint(){
   // Closing the sheet hides it without removing its nodes. Don't let its
   // previous sample compete with the current dashboard reading.
   if(!scale.isConnected||trip&&modal!=='charge')return;
   const value=projectedSoc(projection,capacity,target);
   const shown=chargingLevel(track,key,soc,value,target);
   const width=shown+'%';
   if(fill.style.width!==width)fill.style.width=width;
   fill.classList.toggle('receiving',!!active&&(!projection||value!=null)&&soc>0);
   const text=shown.toFixed(1)+'%';
   if(level&&level.textContent!==text)level.textContent=text;
   if(reading){
     const t=Math.min(1,(performance.now()-reading.start)/500);
     reading.value=t===1?kw:reading.from+(kw-reading.from)*t;
   }
   if(power&&Number.isFinite(kw)){
     const watts=Math.abs(reading?.value??kw).toFixed(1);
     if(power.textContent!==watts)power.textContent=watts;
   }
   if(!document.hidden){
     if(reading&&reading.value!==kw)scale.clock=setTimeout(paint,50);
     else if(value!=null||key&&shown!==soc)scale.clock=setTimeout(paint,180);
   }
 }
 paint();
}
function drawStopTarget(s,goal){
 const box=$('stopTarget'),stats=s.chargeStats;
 box.hidden=!(isTrip&&stats?.key&&stats.target>0&&Number.isFinite(goal)&&s.speed<3.6);
 if(box.hidden)return;
 const min=stats.minimumTarget||1,auto=stats.autoTarget||goal;
 const pick=stats.choice?goal:0;
 const select=box.querySelector('select');
 if(select.dataset.min!==String(min)){
   select.innerHTML=Array.from({length:101-min},(_,i)=>`<option value="${min+i}">${min+i}%</option>`).join('');
   select.dataset.min=String(min);
 }
 select.value=String(goal);
 const change=n=>phone.setChargeTarget(stats.key,n);
 select.onchange=()=>change(Number(select.value));
 for(const button of box.querySelectorAll('button')){
   const value=Number(button.value);
   button.disabled=value>0&&value<min;
   button.setAttribute('aria-pressed',String(value===pick));
   button.onclick=()=>change(value);
 }
 const line=box.querySelector('small');
 line.textContent=`Auto ${auto}%${min>1?' · Minimum '+min+'% with reserve':''}`;
}
function drawCharge(){
 if(batteryPending()){
   $('chargeBody').innerHTML=(state.powerLive||state.packTemp||Number.isFinite(state.deltaMv)||Number.isFinite(state.outsideTemp)?batteryPowerCard(state.powerLive?state:null,undefined,state.chargeStats?.points,state.packTemp,state.chargeStats?.thermal,state):'')+'<p role="status">Waiting for a battery reading. Charge targets and times are paused.</p>';
   $('chargePower').parentElement.hidden=true;$('updateBattery').hidden=false;
   return;
 }
 const s=state,at=s.chargingNow?activePlan()?.rows[0]:null;
 const future=activePlan()?.rows.slice(at?1:0)||[];
 const held=heldCharge(s);
 const live=!held&&!s.obdPaused&&(s.powerLive??s.live)&&Number.isFinite(s.kw);
 const net=held||(live?Math.max(0,s.kw):s.live?s.chargeRate:0);
 const max=at?siteLimit(at):carLimit();
 // A missing reading during a measured session must not imply full speed.
 const waiting=s.chargeStats?.session>0&&!live&&!net&&!chargePreset;
 const rate=Math.min(max,live?(net>=.3?net:0):waiting?0:net||chargePreset||max*.95);
 const source=!isTrip?'Demo estimate':held?'Last reading':waiting?'Power unavailable':live?rate?'Timing rate':'No charge input':net?'From battery rise':s.source?.includes('stale')?'Car data expired':'Estimated rate';
 const dest={name:s.name,distance:s.miles,directPct:forecast(),requiredPct:s.requiredPct,destination:true};
 const pool=[...future,...visibleStops(),...(isTrip?s.firstDetours||[]:[])].filter(x=>x.distance>.12&&!x.atStart).sort((a,b)=>a.distance-b.distance);
 const target=x=>{
   const required=Number.isFinite(x.requiredPct)?x.requiredPct:s.soc-direct(x)+(x.destination?arrivalReserve():s.reserve);
   return required>100?Infinity:Math.min(required<=(s.preferredTarget||80)?(s.preferredTarget||80):100,Math.ceil(required+3-1e-7));
 };
 const next=onwardSite()||(target(dest)<=100?dest:!isTrip?pool.find(x=>x.free!==0&&target(x)<=100):null);
 let goal=next?target(next):Infinity;
 if(at)goal=at.tooFar||!next?Infinity:at.target;
 if(s.chargeStats?.target>0&&!at?.tooFar)goal=s.chargeStats.target;
 const blocked=next?.free===0;
 const canLeave=x=>x.destination?directSafe():reachesNow(x);
 const needed=chargeMinutes(s.soc,goal,rate);
 const clock=Number.isFinite(needed)?readyTime(needed):'';
 const ready=s.valid&&!!next&&needed===0&&canLeave(next)&&!blocked;
 // An extra top-up target is independent of the charge needed for the next leg.
 const topUp=!s.chargingNow&&s.chargeStats?.session>0;
 const legTarget=x=>x===next&&!topUp?goal:target(x);
 const options=[...pool,dest].filter(x=>legTarget(x)<=100);
 const available=options.filter(x=>!x.destination&&reachesNow(x));
 const count=available.length,open=available.filter(x=>x.free>0).length,busy=available.filter(x=>x.free===0).length;
 const alternatives=options.filter(x=>!x.destination&&x!==next&&(!isTrip||withinSearch(x)));
 const ranked=rankLegSites(alternatives);
 const shown=[...options.filter(x=>x===next),...ranked.slice(0,4).map(r=>r.site),
   ...options.filter(x=>x.destination&&x!==next)];
 const option=x=>{
   const now=direct(x),t=legTarget(x),mins=chargeMinutes(s.soc,t,rate);
   const possible=canLeave(x)&&(topUp||x!==next||ready);
   const choose=isTrip&&!s.review&&s.valid&&x.id&&x.id!==(activePlan()&&onwardSite()?.id)&&nextEligible(x);
   return `<div class="leg"><div class="row">${x.destination?'<strong>'+escapeText(x.name)+'</strong>':networkTile(x)+'<div class="grow">'+siteTitle(x)+siteAddress(x)+'</div>'}
     <strong class="${possible?'ok':''}">${possible?'In reach':Number.isFinite(mins)&&mins>0?'~'+duration(mins):mins===0?'Check leg':'Need '+t+'%'}</strong></div>
     <div class="sub">${x===next?(x.destination||activePlan()?'Next · ':'Suggested · '):''}${dist(x.distance)}${x.destination?' · Destination':x.report?'':' · '+availabilityBadge(x)} · ${possible?pct(now)+' arrival':'Suggested '+t+'%'}</div>${x.destination?'':portReport(x)+chargerInfo(x)}
     ${choose?`<button class="link" data-next-charger="${escapeText(x.id)}">Choose as next charger ${icon('next',16)}</button>`:''}</div>`;
 };
 const pending=!s.valid||!next;
 const stale=s.headUnit&&!s.live&&s.readingAge>=60&&!s.obdPaused;
 const status=stale?'SOC stale':pending&&!s.chargeStats?.target?'Check onward route':!Number.isFinite(goal)?'Another stop needed':blocked?'Next site full':needed===0&&!ready?'Check next leg':ready?(s.live?'Target reached':'Verify on dashboard'):!rate?'Waiting for power':'~'+duration(needed);
 const help=stale?'Check the battery level on the dashboard.':pending?'Check the onward route before leaving.':!blocked&&s.decision?.why?escapeText(s.decision.why):s.plan?.possible===false&&!blocked?'Check the charge plan before leaving.':
   topUp&&!blocked?`${clock&&needed>0?'Target around '+clock+' · ':''}${canLeave(next)?escapeText(next.name)+' in reach':'Check the next leg before leaving.'}`:!Number.isFinite(goal)?'Check closer chargers before driving.':blocked?escapeText(next.name)+' · Check alternatives before leaving.':`${clock&&!ready?'Ready around '+clock+' · ':''}${escapeText(next.name)}`;
 // Keep the scale mounted so incoming telemetry cannot restart the pulse.
 if(!$('chargeSummary'))$('chargeBody').innerHTML=`<div id="chargeSummary"></div>
   <div class="chargeHero"><div class="row"></div>${chargeScale()}
     <strong></strong><div id="chargeHelp"></div>
   <div id="stopTarget" hidden>
     <label for="stopPercent">Charge to · this stop</label><select id="stopPercent"></select>
     <div>${[0,80,90,100].map(n=>`<button type="button" value="${n}">${n?n+'%':'Auto'}</button>`).join('')}</div>
     <small></small>
   </div><div class="chargeSource"></div>
   </div><div id="chargeOptions"></div>`;
 panelHTML($('chargeSummary'),`${crossingCard(s,true)}${nextChargerCard()}${isTrip&&(held||live||s.headUnit)?batteryPowerCard(held?{kw:held,last:true}:live?s:null,undefined,s.chargeStats?.points,s.packTemp,s.chargeStats?.thermal,s):''}`);
 const hero=$('chargeBody').querySelector('.chargeHero');
 drawStopTarget(s,goal);
 const showGoal=Number.isFinite(goal)&&(s.valid||s.chargeStats?.target);
 panelHTML(hero.querySelector('.row'),`<b>${battery(s.soc,29)} <span data-charge-soc>${s.soc.toFixed(1)}%</span></b>${showGoal?`<b>Target ${goal}%</b>`:''}`);
 updateChargeScale(hero.querySelector('.chargeScale'),s.soc,showGoal?goal:null,(s.live||!!s.projection)&&receivingCharge(s),live?s.kw:null,chargeKey(s),live?s.projection:null,s.capacity);
 hero.querySelector('strong').textContent=status;
 panelHTML($('chargeHelp'),help);
 panelHTML(hero.querySelector('.chargeSource'),`${icon('live',17)} ${live&&rate===net&&rate?'Using live power':source+(rate?' · '+rate.toFixed(1)+' kW':'')} · ${max} kW limit`);
 panelHTML($('chargeOptions'),`
 ${at&&ready&&s.valid&&isTrip&&(s.maps||s.external)&&!s.review&&activePlan()?.possible&&next?.free!==0?'<button class="primary" id="mapsNext">Send next leg to Google Maps</button>':''}
 ${at?`<div class="row leg">${networkTile(at)}<div class="grow">${siteTitle(at)}${siteAddress(at)}${siteLine(at)}${Number.isFinite(at.cost)?`<small>Remaining charge</small>${stopCost(at)}`:""}</div>${starControl(at,true)}</div>`:''}
 ${s.valid?`<h3>${count} site${count===1?'':'s'} in reach</h3><p>${open} reporting free · ${count-open-busy} unknown${busy?' · '+busy+' full':''} · ${reserveLabel()} reserve</p>
 ${shown.map(option).join('')}
 ${options.length>shown.length?`<button class="link" ${isTrip?'data-next-charger':'data-browse'}>All chargers</button>`:''}`:''}
 ${browseLink()}
 ${at&&s.keepLog?`<p id="rateMessage">${rated||'Save your experience at this stop?'}</p><div class="siteTabs"><button data-outcome="yes">Worked</button><button data-outcome="no">Failed</button></div>`:''}`);
 if($('mapsNext'))$('mapsNext').onclick=()=>{back();phone.viaMaps()};
 $('updateBattery').hidden=!!s.live||!isTrip;
 for(const o of $('chargePower').options)o.disabled=Number(o.value)>max;
 if(chargePreset>max){chargePreset=0;$('chargePower').value='0';drawCharge();return}
 $('chargePower').parentElement.hidden=!!live||!!net;
}
function updateChargeUI(moving){
 const s=state,id=chargeKey(s),input=receivingCharge(s);
 const stopped=isTrip&&!moving&&s.speed<3.6;
 // Without live measurements, retain the arrival prompt at a planned stop.
 const arrival=s.chargingNow&&!s.headUnit&&!batteryPending();
 if(!id)lastCharger='';
 if(modal==='charge'){
   if(closeChargeOnDeparture&&isTrip&&s.speed>=3.6&&!document.querySelector('dialog[open]'))back();
   else{if(id)lastCharger=id;drawCharge()}
 }else if(stopped&&!s.review&&!modal&&!document.querySelector('dialog[open]')&&
          id&&id!==lastCharger&&(input||arrival)){
   openCharge();
 }
 if(modal==='car'&&$('meter'))$('meter').textContent=meter()?meter()+' · '+state.volts.toFixed(1)+' V · '+state.amps.toFixed(1)+' A':'';
}
document.addEventListener('click',e=>{if(e.target.closest('[data-charge]'))openCharge()});
