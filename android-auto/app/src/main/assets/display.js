// Settings can be previewed without granting overlay access or starting a trip.
const cardSizes={
 compact:{name:'Compact',width:237,headline:17,caption:12},
 large:{name:'Large',width:308,headline:24,caption:16},
 xl:{name:'XL',width:356,headline:29,caption:18}
};
const cardHeadline={
 auto:'Automatic',destination:'Range + battery at destination',range:'Range at destination',
 arrival:'Battery at destination',stop:'Battery at next charger',battery:'Current battery'
};
const cardFields={
 '':'Off',destination:'Destination range + %',range:'Destination range',arrival:'Destination battery',
 trip:'Distance + time left',reserve:'Reserve target',eta:'Next charger ETA',
 stop:'Battery at next charger',charger:'Network + availability',network:'Charger network',
 ports:'Free / total connectors',backups:'Distance + fallbacks',distance:'Distance to charger',
 fallbacks:'Fallback count',target:'Charge target at stop',power:'Live battery power',usage:'Instant consumption'
};
function cardOptions(s=prefs.appearance||{}){
 const source=Array.isArray(s.rows)?s.rows:s.details===false?[]:['charger','backups'];
 const rows=Array.from({length:4},(_,i)=>source[i]==='ceiling'?'eta':Object.hasOwn(cardFields,source[i])?source[i]:'');
 return {size:['compact','large','xl'].includes(s.size)?s.size:'large',light:false,
   primary:Object.hasOwn(cardHeadline,s.primary)?s.primary:'auto',battery:s.battery!==false,
   rows,opacity:Math.min(100,Math.max(80,Number(s.opacity)||100))};
}
function cardExample(opt,metric,planned){
 const main=opt.primary==='auto'?(planned?'stop':'destination'):opt.primary;
 const distance=metric?'30 km':'19 mi';
 const range=planned?(metric?'41 km':'25 mi'):(metric?'35 km':'22 mi');
 const arrival=planned?'18% planned':'16% arrival';
 const fields={
   battery:'55% now',range:range+' at dest.',arrival,destination:range+' · '+arrival,
   stop:planned?'24% at stop':'24% at charger',charger:'IONITY · 4/12 free',network:'IONITY',
   ports:'4/12 free',backups:distance+' · 2 fallbacks',distance:distance+' to charger',fallbacks:'2 fallbacks',
   trip:(planned?(metric?'186 km':'116 mi'):(metric?'87 km':'54 mi'))+' left · '+(planned?'2h 15 min':'1h 14 min'),
   reserve:(planned?'Stop':'Dest.')+' reserve 12%',eta:planned?'Next stop ETA 20:39':'',
   power:'18.2 kW out',usage:instantEfficiency(-18.2,91,metric,$('efficiencyUnit')?.value||efficiencyChoice()),target:planned?'Charge to 64%':''
 };
 const rows=opt.rows.filter(k=>fields[k]&&k!==main&&!(main==='destination'&&['range','arrival'].includes(k)));
 return {top:opt.battery&&main!=='battery'?'Wayline · 55.0%':'Wayline',main:fields[main],
   lines:[...new Set(rows.map(k=>fields[k]))]};
}
function cardSummary(){
 const s=cardOptions();
 return cardSizes[s.size].name+' · '+(s.light?'Light':'Dark');
}
function displayLink(withIcon=false){
 return `<button type="button" class="cardSettings row">${withIcon?icon('settings',20):''}<span>Overlay settings</span><small>${cardSummary()}</small>${icon('next',16)}</button>`;
}
function editDisplay(){
 if($('cardEditor'))return;
 let opt=cardOptions(),planned=!!(isTrip&&state.plan?.active);
 const options=items=>Object.entries(items).map(([key,label])=>`<option value="${key}">${label}</option>`).join('');
 const dialog=document.createElement('dialog');
 dialog.id='cardEditor';dialog.setAttribute('aria-labelledby','displayTitle');
 dialog.innerHTML=`<div class="row editorTitle"><h2 id="displayTitle">Floating range card</h2><button class="round" aria-label="Cancel" id="cancelDisplay">${icon('close',20)}</button></div>
 <div id="cardSample">
 <svg viewBox="0 0 400 200" preserveAspectRatio="xMidYMid slice" aria-hidden="true">
 <rect width="400" height="200" fill="#e6ece9"/><path d="M0 0H96L68 54 12 79H0ZM400 102L351 126 320 200H400" fill="#bedcc3"/>
 <path d="M100 -10Q160 78 305 92T415 184" stroke="#b0d8f9" stroke-width="29" fill="none"/>
 <path d="M0 48L74 68 180 0 M0 142L122 88 350 161 395 52 M4 200L176 90 326 39 368 -10 M245 222L291 71 401 25 M50 219L45 120 175 18" stroke="white" stroke-width="7" fill="none"/>
 <path d="M-5 192L95 132 214 138Q232 139 243 108L268 35 390 -9" stroke="#437cff" stroke-width="9" stroke-linejoin="round" fill="none"/></svg>
 <div id="sampleFace"><div><b id="sampleTop"></b><strong id="sampleRange"></strong><span id="sampleDetail"></span></div><aside><i>×</i><div id="sampleCap"><small>MAX</small><span></span><small></small></div></aside></div>
 </div>
 <div class="previewMode row"><span>Sample trip</span>
 <div class="siteTabs" role="group" aria-label="Preview route"><button id="directSample">Direct</button><button id="stopSample">With stop</button></div></div>
 <div class="siteTabs cardTabs" role="group" aria-label="Overlay settings">
 <button id="infoTab" aria-controls="cardInfo">Information</button><button id="styleTab" aria-controls="cardLook">Appearance</button></div>
 <div id="cardInfo">
 <label class="infoLine" for="primaryField"><b>Main reading</b><select id="primaryField">${options(cardHeadline)}</select></label>
 <p id="mainHint"></p>
 <button id="showBattery" class="row" role="switch"><span>Battery % in header</span><i></i></button>
 <h3>Extra lines</h3>
 ${opt.rows.map((_,i)=>`<label class="infoLine" for="cardLine${i}"><span>Line ${i+1}</span><select id="cardLine${i}" data-line="${i}">${options(cardFields)}</select></label>`).join('')}
 <p>Choose up to four lines in order. Repeated or unavailable readings drop out. Destination estimates include planned charges.</p>
 <p>Green MAX uses the lower of your reserve estimate and Wayline’s mapped limit. A dash means the estimate or road limit is unavailable. Always follow road signs.</p></div>
 <div id="cardLook" hidden>
 <h3>Size</h3><div class="siteTabs" role="group" aria-label="Size">
 ${Object.entries(cardSizes).map(([key,v])=>`<button data-size="${key}">${v.name}</button>`).join('')}</div>

 <div class="row"><h3><label for="cardOpacity">Background opacity</label></h3><output for="cardOpacity" id="opacityText"></output></div>
 <input type="range" min="80" max="100" step="5" id="cardOpacity">
 </div>
 <div class="sub alwaysShow">Warnings, charging targets and connection messages take priority.</div>
 <div class="editorFoot"><button class="link" id="resetDisplay">Reset</button><button class="primary" id="saveDisplay">Save display</button></div>`;
 document.body.append(dialog);
 const metric=isTrip?state.metric:$('unit')?.value==='km';
 function tab(appearance){
   $('cardInfo').hidden=appearance;$('cardLook').hidden=!appearance;
   $('styleTab').setAttribute('aria-pressed',String(appearance));
   $('infoTab').setAttribute('aria-pressed',String(!appearance));
   dialog.scrollTop=0;
 }
 $('styleTab').onclick=()=>tab(true);$('infoTab').onclick=()=>tab(false);
 $('stopSample').onclick=()=>{planned=true;drawSample()};
 $('directSample').onclick=()=>{planned=false;drawSample()};
 $('primaryField').onchange=e=>{opt.primary=e.target.value;drawSample()};
 $('showBattery').onclick=()=>{opt.battery=!opt.battery;drawSample()};
 for(const select of dialog.querySelectorAll('[data-line]'))select.onchange=()=>{
   const i=+select.dataset.line,prior=opt.rows.indexOf(select.value);
   if(select.value&&prior>=0)opt.rows[prior]=opt.rows[i];
   opt.rows[i]=select.value;
   drawSample();
 };
 function drawSample(){
   const cfg=cardSizes[opt.size],face=$('sampleFace');
   face.style.width=cfg.width+'px';
   face.style.fontSize=cfg.caption+'px';
   $('sampleRange').style.fontSize=cfg.headline+'px';
   face.style.backgroundColor=`rgba(${opt.light?'255,255,255':'16,38,58'},${opt.opacity/100})`;
   face.classList.toggle('pale',opt.light);
   face.classList.toggle('compact',opt.size==='compact');
   const sample=cardExample(opt,metric,planned);
   const badge=document.createElement('span');badge.textContent='● live';
   $('sampleTop').replaceChildren(sample.top,badge);
   $('sampleRange').textContent=sample.main;
   const limits=$('limits')?.checked??(prefs.limits!==false);
   $('sampleCap').querySelector('span').textContent=limits?(metric?'105':'65'):'—';
   $('sampleCap').lastElementChild.textContent=limits?(metric?'km/h':'mph'):'';
   $('sampleDetail').replaceChildren(...sample.lines.map(text=>{
     const row=document.createElement('span');row.textContent=text;return row;
   }));
   $('sampleDetail').hidden=!sample.lines.length;
   $('directSample').setAttribute('aria-pressed',String(!planned));
   $('stopSample').setAttribute('aria-pressed',String(planned));
   $('primaryField').value=opt.primary;
   $('mainHint').textContent=opt.primary==='auto'?'Shows arrival at the next planned stop or the destination.':
     opt.primary==='stop'?'Shows expected charge at the next site. Falls back to destination if no site is known.':'';
   $('showBattery').hidden=opt.primary==='battery';
   $('showBattery').setAttribute('aria-checked',String(opt.battery));
   for(const select of dialog.querySelectorAll('[data-line]'))select.value=opt.rows[+select.dataset.line];
   $('opacityText').textContent=opt.opacity+'%';
   $('cardOpacity').value=opt.opacity;
   for(const b of dialog.querySelectorAll('[data-size]'))b.setAttribute('aria-pressed',String(opt.size===b.dataset.size));

 }
 for(const b of dialog.querySelectorAll('[data-size]'))b.onclick=()=>{opt.size=b.dataset.size;drawSample()};

 $('cardOpacity').oninput=e=>{opt.opacity=+e.target.value;drawSample()};
 $('resetDisplay').onclick=()=>{opt=cardOptions({});drawSample();dialog.scrollTop=0};
 $('cancelDisplay').onclick=()=>dialog.close();
 $('saveDisplay').onclick=()=>{
   save({appearance:opt});
   if(isTrip)phone?.cardDisplay?.(JSON.stringify(opt));
   for(const el of document.querySelectorAll('.cardSettings small'))el.textContent=cardSummary();
   dialog.close();
 };
 dialog.onclose=()=>dialog.remove();
 tab(false);drawSample();dialog.showModal();
}
document.addEventListener('click',e=>{if(e.target.closest('.cardSettings'))editDisplay()});
