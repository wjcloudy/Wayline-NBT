let trafficTask=null,trafficSequence=0;
function trafficMeter(u){
 if(!u||!Number.isFinite(u.used)||!(u.limit>0))return '';
 const fmt=n=>n.toLocaleString('en-GB');
 const month=new Date(u.month+'-01T00:00:00Z').toLocaleString('en-GB',{month:'long',timeZone:'UTC'});
 const status=u.paused?'Paused until next month':u.saving?'Saving requests':'Adaptive checks';
 return `<section class="incidentMeter ${u.saving?'saving':''}">
  <div><span>${escapeText(month)} · Incident requests</span><b>${fmt(u.limit-u.used)} left</b></div>
  <progress aria-label="Estimated monthly requests used" max="${u.limit}" value="${u.used}"></progress>
  <div><strong>${fmt(u.used)} / ${fmt(u.limit)}</strong><span>${status}</span></div>
  <small>Estimate for this phone · Resets monthly</small></section>`;
}
function updateUsage(){
 if($('usageMeter'))$('usageMeter').innerHTML=trafficMeter(JSON.parse(phone?.trafficUsage?.()||'null'));
}
function trafficForm(){
 const field=$('tom'),stored=field.dataset.saved==='yes',value=field.value.trim();
 const busy=!!trafficTask,testing=trafficTask?.action==='test';
 field.placeholder=stored?'Enter a replacement key':'Paste your API key';
 $('tomSaved').textContent=stored?'Saved on this phone':'Optional';
 $('tomForget').hidden=!stored;
 $('tomForget').disabled=busy;
 $('tomRememberRow').hidden=stored&&!value;
 $('tomTest').textContent=testing?'Testing…':stored&&!value?'Test saved key':'Test key';
 $('tomTest').disabled=busy||(!stored&&!value);
 $('tomHint').textContent=!value&&stored?'Used automatically for future journeys.':$('tomRemember').checked?
    (stored?'Save replaces your existing key.':'Tap Save to keep your key encrypted on this phone.') :
    (stored?'Use the new key once. Your saved key stays unchanged.':'This key will be cleared after you start navigation.');
 field.disabled=busy&&!testing;
 $('tomRemember').disabled=busy;
 $('prefSave').disabled=busy;
 $('prefBack').disabled=busy&&!testing;
}
function trafficMessage(text='',kind=''){
 const el=$('tomStatus');el.textContent=text;el.hidden=!text;el.dataset.kind=kind;
}
function stopTrafficTask(){
 clearTimeout(trafficTask?.timer);trafficTask=null;
}
function setupTrafficKey(){
 stopTrafficTask();
 const field=$('tom');
 field.dataset.saved=phone?.hasTrafficKey?.()?'yes':'no';
 $('tomRemember').checked=!!phone?.trafficKey;
 $('tomRememberRow').hidden=!phone?.trafficKey;
 field.oninput=()=>{
   stopTrafficTask();trafficMessage();$('tomForget').textContent='Remove saved key';trafficForm();
 };
 $('tomRemember').onchange=trafficForm;
 $('tomTest').onclick=()=>startTrafficTask('test');
 $('tomForget').onclick=()=>{
   if($('tomForget').textContent!=='Confirm removal'){
     $('tomForget').textContent='Confirm removal';return;
   }
   startTrafficTask('remove');
 };
 trafficForm();
}
function startTrafficTask(action){
 if(trafficTask)return;
 if(!phone?.trafficKey){trafficMessage('Open Wayline on Android to test a key.','error');return}
 const id=Date.now()+'-'+(++trafficSequence);
 trafficTask={id,action,timer:setTimeout(()=>{
   if(trafficTask?.id!==id||!$('tom'))return;
   stopTrafficTask();trafficForm();trafficMessage('No response. Try again.','error');
 },22000)};
 $('tomForget').textContent='Remove saved key';
 trafficMessage(action==='test'?'Checking traffic access…':action==='save'?'Saving securely…':'Removing key…');
 trafficForm();
 phone.trafficKey(action,action==='remove'?'':$('tom').value.trim(),id);
}
function trafficResult(result){
 updateUsage();
 if(!trafficTask||trafficTask.id!==result.id||!$('tom'))return;
 const action=trafficTask.action;stopTrafficTask();
 if(result.ok&&action!=='test'){
   $('tom').dataset.modified='yes';
   $('tom').dataset.saved=action==='save'?'yes':'no';
   $('tom').value='';$('tomRemember').checked=true;
 }
 trafficForm();
 trafficMessage(result.message,result.ok?'good':'error');
 if(result.ok&&action==='save')leavePreferences(true);
}
function trafficTrip(){
 const key=$('tom').value.trim();
 return {key,useSavedKey:!key&&$('tom').dataset.saved==='yes'};
}

function trimPercent(factor){
 const pct=Math.round((factor-1)*1000)/10;
 return (pct>0?'+':'')+pct+'%';
}
function carEfficiency(){
 const profile=$('profile').value.trim()||'My i3';
 if(isTrip&&state.baseline&&state.profile?.toLowerCase()===profile.toLowerCase()){
   return {...state,active:true};
 }
 const [saved,miles,speedBands,learnedAt,partialCoverage,airModel]=JSON.parse(phone?.learnedEfficiency?.(profile)||'[0,0]');
 const baseline=saved>0?saved:3.7/(+$('efficiency').value||3.7);
 if(!saved&&speedBands)for(const row of speedBands)row[1]=row[2]=row[3]=baseline;
 return {profile,speedBands,learnedAt,partialCoverage,airModel,baseline,effective:baseline,learnedMiles:saved>0?miles:0,shortMiles:0};
}
function efficiencySummary(){
 const s=carEfficiency();
 if(!s.learnedMiles)return 'Waiting for driving data';
 return (s.shortMiles?'Trip '+trimPercent(s.recent)+' · ':'')+'Long term '+trimPercent(s.baseline);
}
// The same distance gives the same colour in either unit system. Expand
// the first few miles of learning so early changes are visible on the line.
function coverageColour(miles){
 if(!(miles>0))return night?'#8496ac':'#74849b';
 const colours=night?[[255,188,85],[118,217,255],[68,142,255],[66,233,168]]:
                     [[191,105,0],[3,127,178],[37,102,211],[0,130,86]];
 const stops=[0,25,100,200].map(Math.sqrt),value=Math.sqrt(Math.min(200,miles));
 const i=value<stops[1]?0:value<stops[2]?1:2;
 const t=(value-stops[i])/(stops[i+1]-stops[i]);
 return 'rgb('+colours[i].map((v,j)=>Math.round(v+(colours[i+1][j]-v)*t)).join(',')+')';
}
function sampleDistance(miles,metric,partial){
 if(!miles)return partial?'—':'0';
 const d=miles*(metric?1.609344:1);
 return d<1?'&lt;1':Math.floor(d).toLocaleString('en-GB');
}
function efficiencyGraph(bands,metric,unit,partial){
 const convert=kwh=>unit==='mi/kWh'?100/(1.609344*kwh):unit==='Wh/km'?kwh*10:kwh*16.09344;
 const current=bands.map(b=>convert(b[4]*b[3])),stock=bands.map(b=>convert(b[4]));
 const step=unit==='mi/kWh'?.5:25;
 const low=Math.floor(Math.min(...current,...stock)/step)*step;
 const high=Math.max(low+step,Math.ceil(Math.max(...current,...stock)/step)*step);
 const end=bands.length-1,x=i=>34+255*i/end,y=v=>12+112*(high-v)/(high-low);
 const points=values=>values.map((v,i)=>x(i).toFixed(1)+','+y(v).toFixed(1)).join(' ');
 const speed=i=>Math.round(bands[i][0]/(metric?1:1.609344));
 const width=Math.min(21,255/end-2);
 const colours=bands.map(b=>coverageColour(b[5]));
 const scale=[.001,25,100,200],ramp=scale.map(m=>coverageColour(m)+' '+Math.sqrt(m/200)*100+'%').join(',');
 return `<div class="effGraph" style="--ramp:linear-gradient(90deg,${ramp})"><div><b>${unit}</b><span>Applied</span><span>i3 reference</span></div>
 <svg viewBox="0 0 306 168" aria-label="Efficiency by speed in ${unit}. The solid line shows driving data coverage by colour. Distances in the table below." role="img">
 <defs><linearGradient id="effCoverage" gradientUnits="userSpaceOnUse" x1="34" y1="0" x2="289" y2="0">
 ${colours.map((c,i)=>`<stop offset="${i/end}" stop-color="${c}"/>`).join('')}
 </linearGradient></defs>
 ${[low,(low+high)/2,high].map(v=>`<path d="M34 ${y(v)}H289" stroke="var(--edge)"/><text x="28" text-anchor="end" y="${y(v)+4}">${unit==='mi/kWh'?+v.toFixed(2):Math.round(v)}</text>`).join('')}
 ${[0,Math.round(end/3),Math.round(2*end/3),end].map(i=>`<text x="${x(i)}" y="160" text-anchor="middle">${speed(i)}</text>`).join('')}
 <polyline points="${points(stock)}" fill="none" stroke="var(--sub)" stroke-width="2" stroke-dasharray="5 4"/>
 <polyline points="${points(current)}" fill="none" stroke="url(#effCoverage)" stroke-width="3.6" stroke-linejoin="round" stroke-linecap="round"/>
 ${current.map((v,i)=>`<circle cx="${x(i)}" cy="${y(v)}" fill="${colours[i]}" stroke="var(--sky)" stroke-width="1" r="3.9"/>`).join('')}
 ${colours.map((c,i)=>`<rect class="sampleMark" fill="${c}" x="${x(i)-width/2}" y="134" width="${width}" height="6" rx="3"/>`).join('')}
 </svg><small>Speed (${metric?'km/h':'mph'})</small>
 <div class="sampleKey"><b>Weighted distance (${metric?'km':'mi'})</b>
 <i><em class="sampleMark" style="--sample:${coverageColour(0)}"></em>${partial?'Unknown':'No data'}</i>
 <div class="sampleRamp" aria-hidden="true"></div>
 <div class="sampleTicks"><i>&lt;1</i><i>${metric?40:25}</i><i>${metric?161:100}</i><i>${metric?322:200}+</i></div>
 </div></div>`;
}
function speedLearning(s,metric){
 if(!s.speedBands?.length)return '';
 const unit=$('efficiencyUnit').value==='auto'?(metric?'Wh/km':'mi/kWh'):$('efficiencyUnit').value;
 const partial=s.partialCoverage??(s.learnedMiles>0&&s.speedBands.some(row=>row.length<6));
 const rows=s.speedBands.map(([speed,car,recent,applied,reference,sampled])=>{
   const value=efficiencyText(100/(1.609344*reference*applied),unit).split(' ')[0];
   return `<tr><th scope="row">${metric?speed:Math.round(speed/1.609344)}</th><td>${trimPercent(car)}</td><td>${trimPercent(applied)}</td><td class="sampleCount"><em class="sampleMark" style="--sample:${coverageColour(sampled)}"></em>${sampleDistance(sampled,metric,partial)}</td><td>${value}</td></tr>`;
 }).join('');
 return `<h3>Efficiency by speed</h3>
 ${s.speedBands.length>1?efficiencyGraph(s.speedBands,metric,unit,partial):''}
 <p>Greener sections have more driving data. Nearby speeds share samples, so distances overlap.</p>
 ${partial?'<p class="sampleHistory">Your saved curve includes older trips. Distance by speed counts only new samples since this update.</p>':''}
 <table class="speedLearning" aria-label="Learned consumption on level roads">
 <thead><tr><th>${metric?'km/h':'mph'}</th><th>Car</th><th>Applied</th><th>Data<br>(${metric?'km':'mi'})</th><th>${unit}</th></tr></thead>
 <tbody>${rows}</tbody></table>
 <p>Car shows the saved adjustment. Applied includes recent driving. Estimates assume a level road in mild weather. Route energy also accounts for hills and weather when available.</p>`;
}
let selectedAirGroup=-1;
function airLearning(s,metric){
 const a=s.airModel;
 if(!a?.groups||a.groups.length!==4)return '';
 const group=selectedAirGroup>=0?selectedAirGroup:a.group>=0&&a.group<4?a.group:2;
 const labels=['<0','0–4','5–9','10–14','15–19','20–24','25–29','30+'];
 const speeds=metric?['8–48','48–80','80–105','105+']:['5–29','30–49','50–64','65+'];
 const unit=$('efficiencyUnit').value==='auto'?(metric?'Wh/km':'mi/kWh'):$('efficiencyUnit').value;
 const item=a.groups[group], data=item?.cells;
 if(data?.length!==8)return '';
 const now=Number.isFinite(s.outsideTemp)&&a.current>=0&&a.current<8?a.current:-1;
 const distName=metric?'km':'mi';
 const distance=m=>sampleDistance(m,metric,false)+' '+distName;
 const rates=data.map(([,v])=>v?Number.parseFloat(efficiencyText(v,unit)):0);
 const max=Math.max(1,...rates);
 const cssOpen=night?'#a8c7fa':'#205ba8';
 const status=now<0?'BMW outside sensor unavailable':s.outsideTemp.toFixed(1)+' °C outside';
 const hint=now<0?'Saved data only':now===4?'Mild reference band':
   Number.isFinite(item.delta)?((item.delta>0?'+':'')+(item.delta*100).toFixed(1)+'% efficiency vs 15–19 °C'):
   distance(20)+' needed in both bands';
 const overlay=s.active&&s.live&&s.positionFresh&&s.valid&&now>=0&&Number.isFinite(item.shift)?
   (item.shift>0?'+':'')+(item.shift*100).toFixed(1)+'% to local energy use at this speed':'No local temperature adjustment';
 return '<section class="airStudy"><h3>Outside temperature</h3><p>'+status+' · '+distance(a.total)+' sampled</p>'+
   '<div class="airPace" role="group" aria-label="Speed in '+(metric?'km/h':'mph')+'">'+
   speeds.map((v,n)=>'<button type="button" data-air="'+n+'" aria-pressed="'+(n===group)+'">'+v+'</button>').join('')+'</div>'+
   '<small>Speed ('+(metric?'km/h':'mph')+')</small>'+
   '<div class="airPlot"><strong>'+hint+'</strong><small>'+overlay+'</small>'+
   '<svg viewBox="0 0 320 151" role="img" aria-label="Net battery efficiency by outside temperature. Details in the table.">'+
   [0,1,2].map(i=>'<path d="M5 '+(30+44*i)+' H315" stroke="var(--edge)"/>').join('')+
   rates.map((v,i)=>{
     const x=23+39*i,h=88*v/max;
     const colour=i===4?'var(--accent)':i===now?cssOpen:night?'#628ec0':'#6c93bd';
     return '<rect x="'+(x-12)+'" y="'+(118-Math.max(h,2))+'" width="24" height="'+Math.max(h,2)+'" rx="4" fill="'+colour+'"/>'+
       '<text x="'+x+'" y="'+(110-h)+'">'+(v||'—')+'</text><text x="'+x+'" y="136">'+escapeText(labels[i])+'</text>'+
       (now===i?'<rect x="'+(x-12)+'" y="142" width="24" height="3" rx="1" fill="'+cssOpen+'"/>':'');
   }).join('')+'</svg><small>'+unit+' by outside temperature (°C)</small></div>'+
   '<table class="speedLearning"><thead><tr><th>Outside</th><th>Sampled</th><th>'+unit+'</th></tr></thead><tbody>'+
   data.map(([m],i)=>'<tr'+(i===now?' class="airNow"':'')+'><th>'+escapeText(labels[i])+' °C</th><td>'+distance(m)+'</td><td>'+(rates[i]||'—')+'</td></tr>').join('')+
   '</tbody></table><p>Readings use BMW outside air, GPS speed and net pack power, including regeneration. Each bar needs '+distance(5)+
   '. The comparison accounts for speed mix. Hills, wind and cabin heating also affect it.</p>'+
   '<p>Once both bands reach '+distance(20)+', the route model can use the measured efficiency near the car. The forecast takes over farther ahead when available.</p></section>';
}
function showEfficiency(){
 const s=carEfficiency(),metric=$('unit').value==='km'||($('unit').value==='auto'&&s.active&&s.metric);
 const distance=miles=>Math.round(miles*(metric?1.609344:1))+(metric?' km':' mi');
 const equivalent=f=>$('efficiencyUnit').value!=='auto'?efficiencyText(3.7/f,$('efficiencyUnit').value):metric?(100*f/(3.7*1.609344)).toFixed(1)+' kWh/100 km':(3.7/f).toFixed(2)+' mi/kWh';
 const factor=s.effective||s.baseline;
 const row=(label,miles,value,empty)=>`<div class="trimRow">
   <div><b>${label}</b><small>${miles?distance(miles)+' sampled':empty}</small></div>
   <div><strong>${miles?trimPercent(value):'—'}</strong>${miles?`<small>${equivalent(value)}</small>`:''}</div>
 </div>`;
 const info=s.active?(s.live?'Wayline learns from steady battery drops as you drive.':'Learning is paused until live battery readings resume.'):
   'New trips start with the saved car curve. Resuming a journey keeps its recent adjustments.';
 const html=`<div class="trimForecast">
   <div>${escapeText(s.profile)}</div>
   <small>${s.active?'Overall adjustment':s.learnedMiles?'Long-term average':'Starting estimate'}</small>
   <strong>${trimPercent(factor)}</strong>
   <span>${equivalent(factor)} equivalent</span>
 </div>
 <h3>Energy use vs the i3 model</h3>
 <p>Positive trims mean more energy used. Negative trims mean less.</p>
 ${row('This trip',s.shortMiles,s.recent,s.active?'Waiting for a sample':'No active trip')}
 ${row('Long term',s.learnedMiles,s.baseline,'No samples yet')}
 ${s.learnedAt?`<p class="trimSaved">${icon('car',17)}<span>Saved on this phone · ${new Date(s.learnedAt).toLocaleString('en-GB',{day:'numeric',month:'short',hour:'2-digit',minute:'2-digit'})}${s.trimResumed?'<br>Trip learning restored':''}</span></p>`:''}
 ${airLearning(s,metric)}
 ${speedLearning(s,metric)}
 <p>${s.shortMiles?'The forecast blends recent driving with this car’s long-term trim. ':s.learnedMiles?'The forecast uses the long-term trim until there’s enough trip data. ':'The forecast uses your starting efficiency until Wayline learns from driving. '}${info}</p>`;
 const panel=$('trimPrefs');
 if(panel.lastHtml!==html){
   panel.innerHTML=html;panel.lastHtml=html;
   panel.querySelectorAll('[data-air]').forEach(el=>el.onclick=()=>{
     selectedAirGroup=+el.dataset.air;showEfficiency();
   });
 }
}
// The planner stays mounted while editing, preserving search, SOC and car link state.
function tripSettingsButton(){
 if(!isTrip)return;
 $('close').insertAdjacentHTML('beforebegin',`<button id="settingsButton" aria-label="Settings">${icon('settings',20)}<span>Settings</span></button>`);
 $('settingsButton').onclick=()=>plan('settings');
}
function preferenceSections(){
 const v=extraOptions(),n=v.networks.split(',').filter(Boolean);
 const health=$('soh').value;
 const reserve=$('reserve').value+($('reserveUnit').value==='pct'?'%':' '+$('reserveUnit').value);
 return [
   ['carOptions','car','Car & battery',`${$('profile').value} · ${health}% battery health · ${reserve} reserve`],
   ...(typeof Phone!=='undefined' && typeof Phone.nbtLink==='function'?[['nbtLink','monitor','BMW iDrive',Phone.carPaired?.()?'Paired · readings, trips and music':'Pair Wayline separately from NBT Manager']]:[]),
   ...(phone?.nbtMaps?[['nbtMaps','atlas','Offline maps','Download to this phone or send to iDrive']]:[]),
   ['phoneNavPrefs','device','Phone navigation',(mapsMode?'Google Maps':'Wayline')+' for new trips'],
   ['trimPrefs','live','Learned efficiency',efficiencySummary()],
   ['drivePrefs','plug','Preferred networks',n.length?n.slice(0,2).join(' · ')+(n.length>2?' +'+(n.length-2):''):'All charging networks'],
   ['savedPrefs','star','Favourite chargers',Object.keys(prefs.starred||{}).length+' saved on this phone'],
   ['tariffPrefs','bolt','Charging prices',v.refreshRates?'Published rates & estimates':'Manual rates & estimates'],
   ['navPrefs','nav','Map & display','3D tilt, units & phone overlay'],
   ['journeyPrefs','live','Driving & history','Spoken alerts, weather & trip log'],
   ['moreSettings','settings','Traffic & data',$('tom').dataset.saved==='yes'?'TomTom key saved':$('tom').value.trim()?'TomTom for this trip':'Set up TomTom traffic']
 ];
}
function preferenceIndex(){
 const sections=preferenceSections();
 $('prefIndex').innerHTML=($('preferences').dataset.trip?'<p>Settings for this trip. Recalculate the route to change planned stops.</p>':'<p>These settings apply to your phone. Adjust the dashboard in Wayline on iDrive.</p>')+sections.map(([id,glyph,title,description])=>`<button type="button" data-pref="${id}"><i>${icon(glyph,22)}</i><span class="grow"><b>${title}</b><small>${escapeText(description)}</small></span>${icon('next',19)}</button>`).join('');
 $('carSummary').textContent=`${$('profile').value} · ${$('targetMph').value} mph · ${$('soh').value}% health`;
}
function preferencePage(page=''){
 const dialog=$('preferences');
 dialog.dataset.page=page;
 dialog.discard=page?captureSettings(page):null;
 if(page&&dialog.dataset.trip)dialog.initialValues=tripPageValues(page);
 for(const panel of dialog.querySelectorAll('.prefPage'))panel.hidden=panel.id!==page;
 $('prefIndex').hidden=!!page;
 $('prefTitle').textContent=preferenceSections().find(row=>row[0]===page)?.[2]||'Settings';
 $('prefSave').textContent=page&&page!=='trimPrefs'?'Save':'Done';
 if(page==='trimPrefs'){selectedAirGroup=-1;showEfficiency();}
 $('prefBack').ariaLabel=page?'Back to settings':'Close settings';
 if(!page)preferenceIndex();
 if(page==='savedPrefs')savedChargers();
 if(page==='moreSettings')updateUsage();
 if(!dialog.open)dialog.showModal();
 dialog.scrollTop=0;
 $('prefBack').focus({preventScroll:true});
}
// These controls stay mounted while the driver moves between pages. Back
// must discard edits even if a field is invalid, or the next Save (or trip)
// quietly picks up the cancelled change.
function captureSettings(page){
 const controls=[...$(page).querySelectorAll('input,select')].map(el=>
   [el,el.type==='checkbox'?'checked':'value',el.type==='checkbox'?el.checked:el.value]);
 const card=wantCard;
 return ()=>{
   for(const [el,key,value] of controls)el[key]=value;
   if(page==='navPrefs'){
     wantCard=card;overlayStatus();$('cameraTilt').oninput();
   }else if(page==='carOptions')$('profile').resetDrafts();
   else if(page==='journeyPrefs')$('fasterRoutes').onchange();
   else if(page==='moreSettings'){
     // Removing a stored key already had its own confirmation. Never restore
     // an old draft over a completed removal.
     if($('tom').dataset.modified&&$('tom').dataset.saved==='no'){
       $('tom').value='';
       const trip=$('preferences').dataset.trip;
       if(trip)phone.editPlan('preferences',JSON.stringify({trip,page,key:'',useSavedKey:false}));
       delete $('tom').dataset.modified;
     }
     $('tomForget').textContent='Remove saved key';trafficMessage();trafficForm();
   }
 };
}
function tripPageValues(page){
 return JSON.stringify([...$(page).querySelectorAll('input,select')].map(el=>el.type==='checkbox'?el.checked:el.value).concat(wantCard));
}
function leavePreferences(done=false){
 const dialog=$('preferences');
 if(dialog.dataset.page==='phoneNavPrefs'){
   // Save only this choice. It belongs to future phone trips, never a running guide.
   if(done)save({maps:$('mapsChoice').getAttribute('aria-pressed')==='true'});
   applyPhoneNavigator(prefs.maps===true);
   if(done){preferenceIndex();dialog.close()}else preferencePage();
   return;
 }
 if(dialog.dataset.page==='trimPrefs'){
   if(done)dialog.close();else preferencePage();
   return;
 }
 if(dialog.dataset.page){
   if(!done){
     if(trafficTask){
       if(trafficTask.action!=='test')return;
       stopTrafficTask();
     }
     dialog.discard?.();preferencePage();return;
   }
   const bad=$(dialog.dataset.page).querySelector('input:invalid,select:invalid');
   if(bad){
     const details=bad.closest('details');if(details)details.open=true;
     bad.focus();bad.reportValidity();return;
   }
   if(dialog.dataset.page==='moreSettings'){
     if(trafficTask)return;
     $('tomForget').textContent='Remove saved key';
     if($('tom').value.trim()&&$('tomRemember').checked){
       startTrafficTask('save');return;
     }
   }
   if(dialog.dataset.page==='navPrefs'&&dialog.initialCard!==wantCard)prefs.cardDisabled=!wantCard;
   const profile=$('profile').value.trim()||'My i3';
   $('profile').value=profile;
   const values={...formValues(),...extraOptions(),profile,unit:$('unit').value,efficiencyUnit:$('efficiencyUnit').value,card:wantCard,limits:$('limits').checked,maps:mapsMode};
   if(dialog.dataset.trip){
     const page=dialog.dataset.page;
     if(dialog.initialValues===tripPageValues(page)&&!(page==='moreSettings'&&$('tom').dataset.modified)){
       dialog.close();
       return;
     }
     if(page==='carOptions')save({...formValues(),profile});
     if(['drivePrefs','tariffPrefs','journeyPrefs'].includes(page))save(extraOptions());
     if(page==='navPrefs'){
       save({unit:values.unit,efficiencyUnit:values.efficiencyUnit,card:wantCard,limits:values.limits});
       if(wantCard!==dialog.initialCard)phone.floating?.(wantCard);
     }
     if(page==='moreSettings')Object.assign(values,trafficTrip());
     if(page!=='savedPrefs'&&(page!=='moreSettings'||values.key||$('tom').dataset.modified)){
       phone.editPlan('preferences',JSON.stringify({...values,trip:dialog.dataset.trip,page}));
     }
   }else save(values);
   if(dialog.dataset.page==='navPrefs'){
     dialog.initialCard=wantCard;
     cameraTilt=readTilt($('cameraTilt').value);
     localStorage.setItem('cameraTilt',String(cameraTilt));
     refreshMap();
   }
   lighting();
   preferenceIndex();
 }
 dialog.close();
}
// Draw the same stretch of road at the chosen maximum angle.
function previewTilt(degrees){
 $('tiltValue').value=degrees+'°';
 $('cameraTilt').setAttribute('aria-valuetext',degrees+' degrees');
 const c=$('tiltPreview').getContext('2d');
 const lens=mapLens(368,248,184,178,0,degrees*Math.PI/180);
 c.fillStyle=night?'#173b39':'#cfe8d7';c.fillRect(0,0,368,248);
 const strip=(left,right,near,far,color)=>{
   c.fillStyle=color;c.beginPath();
   for(const [x,y] of [[left,near],[left,far],[right,far],[right,near]])c.lineTo(...lens.project(184+x,178-y));
   c.closePath();c.fill();
 };
 strip(-99,99,-170,1200,'#fff');
 strip(-90,90,-170,1200,night?'#435974':'#8b9fb0');
 for(let y=20;y<950;y+=90){
   strip(-56,-49,y,y+44,'#fff');strip(49,56,y,y+44,'#fff');
 }
 strip(-11,11,0,1200,'#76c9ff');
 c.lineJoin='round';c.lineWidth=10;c.strokeStyle='white';c.fillStyle='#2053ee';
 const car=new Path2D('M184 131 L219 209 L184 196 L149 209 Z');
 c.stroke(car);c.fill(car);
}
function setupPreferences(){
 $('preferences').initialCard=wantCard;
 setupTrafficKey();
 const voiceOptions=()=>{$('spokenFaster').disabled=!$('fasterRoutes').checked};
 $('fasterRoutes').onchange=voiceOptions;
 voiceOptions();
 $('close').insertAdjacentHTML('beforebegin',`<button id="settingsButton" aria-label="Settings">${icon('settings',20)}<span>Settings</span></button>`);

 const tilt=$('cameraTilt');
 tilt.oninput=()=>previewTilt(readTilt(tilt.value));
 $('tiltReset').onclick=()=>{tilt.value=defaultTilt;tilt.oninput()};
 tilt.oninput();
 preferenceIndex();
 $('settingsButton').onclick=()=>preferencePage();
 $('navSettings').onclick=()=>preferencePage('phoneNavPrefs');
 $('carSettings').onclick=()=>preferencePage('carOptions');
 $('prefIndex').onclick=e=>{
   const b=e.target.closest('[data-pref]');
   if(b?.dataset.pref==='diagnostics')return openDiagnostics();
   if(b?.dataset.pref==='nbtLink')return Phone.nbtLink();
   if(b?.dataset.pref==='nbtMaps')return Phone.nbtMaps();
   if(b)preferencePage(b.dataset.pref);
 };
 $('prefBack').onclick=()=>leavePreferences();
 $('prefSave').onclick=()=>leavePreferences(true);
 $('prefForm').onsubmit=e=>{e.preventDefault();leavePreferences(true)};
 $('preferences').oncancel=e=>{e.preventDefault();leavePreferences()};
 $('preferences').onclose=()=>{
   const dialog=$('preferences');
   if(!dialog.open){dialog.discard=null;delete dialog.initialValues;}
 };
}
