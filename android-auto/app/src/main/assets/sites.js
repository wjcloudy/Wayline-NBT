// The directory counts CCS connectors. Occupancy is a separate, expiring measure.
const LARGE_SITE=8;
let siteOrder='distance',favouritesOnly=false;
const marks=new Map();
function chargerPlace(s){
 const brand=s.teslaSite||/^tesla$/i.test(s.brand)?'Tesla Supercharger':s.brand;
 const parts=[brand,s.name,s.service].map(x=>(x||'').trim()).filter(Boolean);
 return parts.filter((x,i)=>!parts.slice(0,i).some(y=>y.toLowerCase()===x.toLowerCase()))
   .join(' ').slice(0,230)||'CCS charger';
}
function detourText(s){
 if(s.atStart)return '';
 if(!Number.isFinite(s.extra))return '';
 const extra=s.extra*multiplier()<.05?'<0.1 '+unit():dist(s.extra);
 const time=Number.isFinite(s.detourMinutes)&&s.detourMinutes>0?' · +'+duration(s.detourMinutes):'';
 return (s.extra*multiplier()<.05?extra:'+'+extra)+' detour in total'+time;
}
function portReport(s){
 if(!s.report||!(s.age>=0))return '';
 const age=s.age?s.age+' min ago':'just now';
 const source=s.report==='TomTom'?'TomTom · checked ':escapeText(s.report)+' · oldest report ';
 const statuses=[];
 if(s.free>=0)statuses.push(s.free+' free');
 else if(s.partial)statuses.push('None confirmed free');
 for(const [key,label] of [['occupied','occupied'],['reserved','reserved'],['outOfService','out of service'],['unknownPorts','unknown']]){
   if(s[key]>0)statuses.push(s[key]+' '+label);
 }
 const tone=s.free>0?'ok':s.free===0?'busy':'amber';
 return `<span class="portReport"><span>${statuses.map((v,i)=>`<span class="${i?'':tone}">${escapeText(v)}</span>`).join(' · ')}</span><small>${source}${age}</small></span>`;
}
function chargerInfo(s){
 if(!phone||!Number.isFinite(s.lat)||!Number.isFinite(s.lon))return '';
 const place=escapeText(chargerPlace(s));
 const detour=detourText(s);
 const offset=Number.isFinite(s.offset)?(s.offset*multiplier()<.05?'Beside route':dist(s.offset)+' off route in a straight line'):'';
 return `<div class="chargerInfo">${detour?`<div><b>${escapeText(detour)}</b>${offset?`<span>${offset}</span>`:''}</div>`:''}
   <button type="button" data-charger-place="${place}" data-lat="${s.lat}" data-lon="${s.lon}" aria-label="Google Maps and photos for ${place}">${icon('pin',17)} Maps &amp; photos</button></div>`;
}
document.addEventListener('click',e=>{
 const b=e.target.closest('[data-charger-place]');
 if(!b)return;
 const {chargerPlace:name,lat,lon}=b.dataset;
 if(phone?.viewCharger)phone.viewCharger(name,Number(lat),Number(lon));
 else phone?.viewSite?.(Number(lat),Number(lon));
});
const markURL=s=>/^[a-z]+\.(png|jpeg|webp|svg|ico)$/.test(s.logo||'')?'marks/'+s.logo:'';
function networkTile(s,number){
 const url=markURL(s);
 const initials=(s.brand||'').trim().split(/\s+/).slice(0,2).map(w=>w[0]).join('').toUpperCase();
 return `<span class="networkTile${url?'':' initials'}">${url?`<img src="${url}" alt="">`:initials?escapeText(initials):icon('plug',21)}${number?`<span class="sequence">${number}</span>`:''}</span>`;
}
function siteTitle(s,showStar=true){
 const big=s.count>=LARGE_SITE;
 return `<span class="siteTitle"><strong class="trim">${showStar&&starred(s.id)?favGlyph(15):''}${escapeText(s.brand||s.name||'CCS site')}</strong><span class="ports${big?' hub':''}" aria-label="${big?'Large site, ':''}${s.count||'unknown'} CCS connectors">${s.count||'?'} CCS</span></span>`;
}
function availability(s){
 if(s.free==null||s.free<0)return 'Free unknown';
 return s.partial&&!s.unknownPorts?'At least '+s.free+' free':s.free+' free'+(s.unknownPorts?' · '+s.unknownPorts+' unknown':'');
}
function availabilityBadge(s){
 const status=s.free>0?'open':s.free===0?'busy':'unknown';
 const text=s.free===0?(s.reserved||s.outOfService?'0 free':'Full · 0 free'):s.free>0?availability(s):'Availability unknown';
 return `<span class="portStatus ${status}">${text}</span>`;
}
function siteLine(s,expanded=false){
 if(expanded&&s.report&&s.age>=0)return (s.power?`<small>${escapeText(s.power)}</small>`:'')+portReport(s);
 return `<small class="trim"><span class="${s.free>0?'ok':s.free===0?'amber':''}">${availability(s)}</span>${s.power?' · '+escapeText(s.power):''}</small>`;
}
function teslaAccessNote(s){
 if(!s.teslaSite)return '';
 const date=state.teslaChecked>0?new Date(state.teslaChecked).toLocaleDateString('en-GB',{day:'numeric',month:'short',year:'numeric'}):'';
 return `<div class="note"><strong>Open to other CCS cars</strong>${date?' · '+date:''}<br>Confirm non-Tesla prices, access and free stalls in the Tesla app.${phone?.teslaDetails?`<button class="link" data-tesla="${escapeText(s.teslaSite)}">Check site on Tesla ↗</button>`:''}</div>`;
}
document.addEventListener('click',e=>{
 const site=e.target.closest('[data-tesla]')?.dataset.tesla;
 if(site)phone?.teslaDetails?.(site);
});
function siteAddress(s){
 return serviceLine(s)+(s.brand&&s.name&&s.name.toLowerCase()!==s.brand.toLowerCase()?`<span class="siteName">${escapeText(s.name)}${s.teslaSite?' · Open to other EVs':''}</span>`:'');
}
function sortSites(choices){
 const score=s=>siteOrder==='distance'?0:siteOrder==='count'?(s.count||0):s.free??-1;
 choices.sort((a,b)=>score(b.site)-score(a.site)||a.site.distance-b.site.distance);
}
function routeLimit(n){
 return Number((n*multiplier()).toFixed(2))+' '+unit();
}
function favouriteGaps(query=''){
 if(!isTrip||!state.valid)return '';
 const listed=new Set(routeSites().map(s=>s.id));
 const outside=Object.entries(state.outsideRoute||{}).filter(([id,miles])=>
   starred(id)&&!listed.has(id)&&Number.isFinite(miles)&&matchesCharger(prefs.starred[id],query)
 ).sort((a,b)=>a[1]-b[1]);
 if(!outside.length)return '';
 return `<div class="outsideRoute"><b>Outside the route search</b>
 <p>The main search covers ${routeLimit(state.siteRadius??.65)} either side. Longer detours are sampled separately.</p>
 ${outside.slice(0,3).map(([id,away])=>{
   const s=prefs.starred[id];
   return `<button type="button" data-atlas="${escapeText(id)}">${networkTile(s)}
    <span class="grow"><b>${escapeText(s.name||s.brand)}</b><small>About ${dist(away)} from the route</small></span>${icon('atlas',18)}</button>`;
 }).join('')}
 ${outside.length>3?`<small>Showing the 3 closest of ${outside.length}. Search Route chargers → Favourites for another site.</small>`:''}</div>`;
}
function refreshSites(){
 const stops=[...visibleStops(),...(activePlan()?.rows||[])];
 const saved=stops.filter(s=>starred(s.id));
 const big=(favouritesOnly?saved:stops).filter(s=>s.count>=LARGE_SITE);
 const live=big.filter(s=>s.free>0&&reachesNow(s));
 $('aheadSaved').setAttribute('aria-pressed',String(favouritesOnly));
 $('aheadCount').textContent=String(saved.length);
 $('siteSummary').textContent=!state.valid?'Waiting for current route':favouritesOnly?
   saved.length?saved.length+' favourite'+(saved.length===1?'':'s')+' ahead':state.searching?'Checking favourites…':'No favourites ahead':
   `${big.length} large ${big.length===1?'site':'sites'} · ${live.length} in reach reporting free`;
 $('list').innerHTML=charging(true);
 $('siteGuide').textContent=favouritesOnly?(saved.length?'Starred locations only, including planned stops.':
   Object.keys(prefs.starred||{}).length?'Tap Favourites again to show all chargers.':'Tap a charger and add a favourite.'):
   'Blue badges mark 8+ CCS connectors. Free counts can change.'+(isTrip?'':' Simulated sites.');
 if(!favouritesOnly&&state.valid&&state.fallbacks&&onwardSite()){
   const {before,after,free,unknown}=fallbackCounts(state.fallbacks);
   $('siteSummary').textContent=`${before} before · ${after} after next stop`;
   $('siteGuide').textContent=`In reach with reserve · ${free} reporting free · ${unknown} unknown availability. Blue badges mark 8+ CCS.`;
 }
 $('siteGuide').hidden=!state.valid||!!(favouritesOnly&&state.searching&&!saved.length);
 $('aheadOutside').innerHTML=favouritesOnly?favouriteGaps():'';
 $('teslaStatus').hidden=!(isTrip&&state.teslaChecked===0);
 $('fallbackSummary').innerHTML=favouritesOnly?'':backupPanel();
 for(const b of document.querySelectorAll('[data-order]'))b.setAttribute('aria-pressed',String(siteOrder===b.dataset.order));
}
function siteMapImage(s){
 const url=markURL(s);
 if(!url)return null;
 if(!marks.has(url)){
   const img=new Image();
   img.onload=refreshMap;img.src=url;marks.set(url,img);
 }
 const img=marks.get(url);
 return img.complete&&img.naturalWidth?img:null;
}
