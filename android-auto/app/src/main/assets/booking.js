// The booked wall clock belongs to the departure terminal. Never convert
// it using the phone time zone or save it as a default for another journey.
function initBooking(){
 const button=$('planBooking'),shuttle=$('shuttle');
 button.booking=isTrip?state.booking:null;
 const refresh=()=>{
   button.hidden=!shuttle.checked;
   const time=button.booking?.local;
   button.querySelector('span').textContent=time?'LeShuttle · '+time.replace('T',' ')+(button.booking.target?' · '+button.booking.target+'%':''):'Add booked crossing time';
 };
 shuttle.onchange=button.refresh=refresh;
 refresh();
}
function crossingCard(s,compact=false,disabled=false){
 const c=s.crossing;
 if(!c)return '';
 if(!s.booking)return compact?'':`<button class="quickPrefs" type="button" data-crossing>Add ${c.terminal} crossing time ${icon('next',18)}</button>`;
 const heading=c.terminal+(c.eta?' ETA '+c.eta:' · LeShuttle');
 const below=c.arrivalPct<s.booking.target;
 const level=c.eta&&Number.isFinite(c.arrivalPct)?`<span class="portLevel${below?' belowTarget':''}"  aria-label="${c.arrivalPct}% battery at check-in${below?', below target':''}">${battery(c.arrivalPct,18)}${c.arrivalPct}%</span>`:'';
 const detail=c.error||(!c.booked?'Check booking':!c.eta?(s.plan?.possible===false&&!s.searching?'Check charge plan':'ETA pending'):(c.late&&!c.missed?'Late · ':'')+c.status);
 const times=c.booked?`Booked ${c.booked} · ${c.local}${c.check?'<br>Check in by '+c.check+(c.check===c.cutoff?' · No late window':' · Cutoff '+c.cutoff):''}`:'';
 return `<button type="button" ${disabled?'disabled':'data-crossing'} class="crossInfo${c.late||c.early||c.error?' caution':''}">
 <span><strong>${escapeText(heading)}${level}</strong><b>${escapeText(detail)}</b></span>
 ${compact?'':'<small>'+times+'</small>'}</button>`;
}
let crossingRequest=0;
function bookingDialog(button){
 if($('bookingDialog'))return;
 const setup=button?.id==='planBooking',trip=state.tripId;
 const current=setup?button.booking:state.booking,c=setup?null:state.crossing;
 const dialog=document.createElement('dialog');
 dialog.id='bookingDialog';
 dialog.setAttribute('aria-labelledby','bookingHeading');
 dialog.innerHTML=`<form><div class="row"><h2 id="bookingHeading">LeShuttle</h2>
 <button type="button" class="round" aria-label="Close">${icon('close')}</button></div>
 <div id="portForecast" aria-live="polite">${c&&current?crossingCard(state,false,true):''}</div>
 <div class="portTitle"><label for="portTarget">Battery at check-in</label>
 <button type="button" class="link" id="portAuto">Automatic</button></div>
 <div class="portControls"><button type="button" aria-label="Reduce target by 5 percent" id="portLess">−</button>
 <div><input id="portTarget" type="number" min="1" max="100" step="1" inputmode="numeric" placeholder="Auto"><b>%</b></div>
 <button type="button" aria-label="Raise target by 5 percent" id="portMore">+</button></div>
 <small id="portHint" role="status"></small>
 <p>Use ${c?c.terminal+' local time ('+c.local+')':'local time at the departure terminal'}.</p>
 <label>Booked departure<input id="bookedLocal" required type="datetime-local" step="60"></label>
 <label>Ticket type<select id="bookedFare">
 <option value="standard">Standard / Short Stay Saver</option>
 <option value="plus">Standard Plus</option>
 <option value="day">Day Trip / Overnight</option>
 <option value="other">Other / Flexiplus · ETA only</option>
 </select></label>
 <p class="fareHint"></p>
 <button class="primary" type="submit">Save crossing</button>
 <button class="secondary" type="submit" id="portReplan" hidden>Save &amp; replan stops</button>
 <button class="link" type="button" id="removeBooking" ${current?'':'hidden'}>Remove crossing time</button>
 <small>Estimate includes charging and known delays before check-in. Allow for queues. Other departures depend on availability. Check your ticket terms. Journey totals exclude any extra wait at the terminal.</small>
 </form>`;
 document.body.append(dialog);
 const field=$('bookedLocal'),fare=$('bookedFare');
 const target=$('portTarget'),hint=$('portHint'),replan=$('portReplan'),view=$('portForecast');
 target.value=current?.target||'';
 field.value=current?.local||'';
 fare.value=current?.fare||'standard';
 fare.onchange=()=>{
   dialog.querySelector('.fareHint').textContent=fare.value==='other'?'Check your booking for your check-in window.':
     'Check in at least 1 hour before departure. '+(fare.value==='day'?'No late arrival window.':
       'Ticket expires '+(fare.value==='plus'?'4 hours':'1 hour')+' after booked departure.');
 };
 fare.onchange();
 const proposal=()=>({local:field.value,fare:fare.value,...(target.value?{target:Number(target.value)}:{})});
 const canReplan=!setup&&!state.routeReview&&state.plan?.active&&state.valid&&!state.editing;
 const advice=result=>{
   const wanted=Number(target.value);
   const extra=wanted&&result?.arrivalPct>wanted;
   const below=wanted&&result?.arrivalPct<wanted;
   replan.hidden=!(canReplan&&(extra||below||result?.possible===false));
   hint.textContent=result?.possible===false?'Current stops cannot meet this target and your reserve. Change the target or replan.':
     below?'No charge stop remains before check-in. Replan to look for an earlier charger.':
     extra?'You’ll arrive above target. The onward leg, reserve or charge already in the car can set a higher minimum.':
     wanted?'Charging times adjust to meet the target while keeping your onward reserve.':'Automatic uses the charge plan for the next stop.';
   if(!replan.hidden)hint.textContent+=' Replanning can replace automatic stops. Chosen stops stay.';
 };
 advice(c&&!c.eta&&state.plan?.possible===false?{possible:false}:c);
 let timer,request=0;
 dialog.preview=result=>{
   if(request!==result.request||!dialog.open||state.tripId!==trip)return;
   view.innerHTML=result.terminal?crossingCard({...state,booking:proposal(),crossing:result},false,true):'';
   advice(result);
   if(result.possible===false)view.replaceChildren();
   if(!result.terminal)hint.textContent='Preview pending. Check the route and battery reading.';
 };
 const preview=()=>{
   clearTimeout(timer);request=++crossingRequest;
   advice(null);
   if(setup)return;
   view.replaceChildren();
   if(!target.validity.valid||!field.validity.valid){hint.textContent='Enter a departure time and a target from 1 to 100%, or choose Automatic.';return}
   if(!phone?.previewCrossing){hint.textContent='Save to update your check-in estimate.';return}
   hint.textContent='Updating check-in ETA…';
   const id=request;
   timer=setTimeout(()=>phone.previewCrossing(trip,id,JSON.stringify(proposal())),180);
 };
 target.oninput=field.oninput=preview;
 fare.addEventListener('change',preview);
 $('portAuto').onclick=()=>{target.value='';preview()};
 const step=delta=>{
   const base=target.value?Number(target.value):c?.arrivalPct??state.reserve??20;
   target.value=Math.max(1,Math.min(100,Math.round(base)+delta));preview();
 };
 $('portMore').onclick=()=>step(5);
 $('portLess').onclick=()=>step(-5);
 const saveTime=(booking,replace=false)=>{
   dialog.close();
   if(setup){button.booking=booking;button.refresh()}
   else if(isTrip&&state.tripId===trip){
     phone.editPlan('booking',JSON.stringify({trip,booking}));
     if(replace){
       phone.recalculate(trip,state.routeVersion,'recalc-'+Date.now());
       if(!state.review&&modal!=='itinerary')showPlan();
     }
   }
 };
 dialog.onclose=()=>{clearTimeout(timer);dialog.remove()};
 dialog.querySelector('.round').onclick=()=>dialog.close();
 $('removeBooking').onclick=()=>saveTime(null);
 dialog.querySelector('form').onsubmit=e=>{
   e.preventDefault();
   saveTime(proposal(),e.submitter===replan);
 };
 dialog.showModal();
}
document.addEventListener('click',e=>{
 const b=e.target.closest('[data-crossing]');
 if(b)bookingDialog(b);
});
